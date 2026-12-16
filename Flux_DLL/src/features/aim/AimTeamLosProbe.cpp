#include "AimTeamLosProbe.h"
#include "src/game/EntityProjection.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <utility>

namespace flux::features::aim {
namespace {

std::atomic<bool> gTeamLosProbeEnabled{false};
std::atomic<std::uint64_t> gTeamLosProbeToggleGeneration{0};

constexpr auto kRefresh=std::chrono::milliseconds{125};
constexpr Color kPanel{0,0,0,205};
constexpr Color kText{255,255,255,255};

// Source 2 visibility mask candidate:
// SOLID | HITBOX | BLOCK_LOS | WINDOW | PLAYER | NPC | DEBRIS.
// This is diagnostic-only until owner runtime proof establishes semantics.
// Current maintained Source 2 trace callers use this mask for ordinary
// player/world visibility traces. It is a diagnostic semantic candidate, not
// a live address or a production AimAssist dependency.
constexpr std::uint64_t kPlayerVisibleMask=0x1C3003ULL;

struct TraceVec3 {
    float x=0.0f,y=0.0f,z=0.0f;
};

struct TraceObservation {
    std::uint64_t hitEntity=0;
    float fraction=0.0f;
    bool engineHit=false;
    bool startSolid=false;
    bool visible=false;
};

// ABI shape cross-checked against maintained Source 2 trace callers. The
// initializer mutates the caller-owned filter and does not return a filter
// object. Keep this diagnostic-only until owner runtime proof.
using InitTraceFilterFn=void(__fastcall*)(
    void*,
    void*,
    std::uint64_t,
    std::uint8_t,
    std::uint16_t);

using TraceShapeFn=bool(__fastcall*)(
    void*,
    void*,
    const TraceVec3*,
    const TraceVec3*,
    void*,
    void*);

static_assert(sizeof(TraceVec3)==12);

void appendStatus(std::vector<DrawCommand>& out,std::uint32_t width,std::string text) {
    constexpr float x=18.0f,y=152.0f,h=22.0f,scale=0.62f;
    if(text.size()>170) text.resize(170);
    const float maxWidth=(std::max)(120.0f,static_cast<float>(width)-36.0f);
    const float w=(std::min)(maxWidth,static_cast<float>(text.size())*kGlyphWidth*scale+16.0f);
    out.push_back({DrawCommand::Kind::Rectangle,x,y,w,h,kPanel,{}});
    out.push_back({DrawCommand::Kind::Text,x+8.0f,y+3.0f,0,0,kText,std::move(text),0,0,scale});
}

bool withinModule(std::uint64_t rva,std::uint64_t size) noexcept {
    return rva!=0 && rva<size;
}

bool executableAddress(std::uint64_t address) noexcept {
    MEMORY_BASIC_INFORMATION info{};
    if(!address ||
       VirtualQuery(reinterpret_cast<const void*>(address),&info,sizeof(info))!=sizeof(info) ||
       info.State!=MEM_COMMIT ||
       (info.Protect&PAGE_GUARD)!=0 ||
       (info.Protect&PAGE_NOACCESS)!=0)
        return false;
    const DWORD protection=info.Protect&0xff;
    return protection==PAGE_EXECUTE ||
           protection==PAGE_EXECUTE_READ ||
           protection==PAGE_EXECUTE_READWRITE ||
           protection==PAGE_EXECUTE_WRITECOPY;
}

// Keep SEH in a POD-only helper so a bad ABI candidate rejects the diagnostic
// instead of unwinding through the rest of the overlay/runtime.
bool guardedTrace(
    std::uint64_t traceShapeAddress,
    std::uint64_t initTraceFilterAddress,
    std::uint64_t traceManager,
    std::uint64_t localPawn,
    std::uint64_t targetPawn,
    TraceVec3 start,
    TraceVec3 end,
    TraceObservation& output) noexcept {
    if(!traceShapeAddress || !initTraceFilterAddress || !traceManager ||
       !localPawn || !targetPawn)
        return false;

    __try {
        // Oversize caller-owned buffers deliberately. Current public layouts
        // place CTraceFilter within 0x40 bytes and CGameTrace around 0x108;
        // extra space protects this diagnostic from minor layout growth.
        alignas(16) std::array<std::byte,0x100> filter{};
        alignas(16) std::array<std::byte,0x40> ray{};
        alignas(16) std::array<std::byte,0x200> trace{};

        const auto initFilter=
            reinterpret_cast<InitTraceFilterFn>(initTraceFilterAddress);
        const auto traceShape=
            reinterpret_cast<TraceShapeFn>(traceShapeAddress);

        initFilter(
            filter.data(),
            reinterpret_cast<void*>(localPawn),
            kPlayerVisibleMask,
            static_cast<std::uint8_t>(4),
            static_cast<std::uint16_t>(7));

        const bool engineHit=traceShape(
            reinterpret_cast<void*>(traceManager),
            ray.data(),
            &start,
            &end,
            filter.data(),
            trace.data());

        std::uint64_t hitEntity=0;
        float fraction=0.0f;
        bool startSolid=false;
        std::memcpy(&hitEntity,trace.data()+0x08,sizeof(hitEntity));
        std::memcpy(&fraction,trace.data()+0xAC,sizeof(fraction));
        std::memcpy(&startSolid,trace.data()+0xB6,sizeof(startSolid));

        if(!std::isfinite(fraction) || fraction<0.0f || fraction>1.01f)
            return false;

        output.hitEntity=hitEntity;
        output.fraction=fraction;
        output.engineHit=engineHit;
        output.startSolid=startSolid;
        output.visible=
            !startSolid &&
            (hitEntity==targetPawn || fraction>=0.999f);
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        output={};
        return false;
    }
}

} // namespace

bool aimTeamLosProbeEnabled() noexcept {
    return gTeamLosProbeEnabled.load(std::memory_order_acquire);
}

void setAimTeamLosProbeEnabled(bool enabled) noexcept {
    const bool previous=gTeamLosProbeEnabled.exchange(enabled,std::memory_order_acq_rel);
    if(previous!=enabled)
        gTeamLosProbeToggleGeneration.fetch_add(1,std::memory_order_acq_rel);
}

AimTeamLosProbe::AimTeamLosProbe(const std::filesystem::path& offsetPath) noexcept {
    try {
        std::string error;
        if(!game::loadOffsets(offsetPath,profile_,error) ||
           !extractAimRuntimeOffsets(profile_,offsets_,error)) {
            status_="TEAM LOS / requires generated 87-entry LOS profile";
            state_=State::Rejected;
            return;
        }

        const auto* matrix=aimOffset(
            profile_,
            "dwViewMatrix",
            game::OffsetKind::ModuleRva);
        const auto* traceShape=aimOffset(
            profile_,
            "Research.TraceShape",
            game::OffsetKind::ModuleRva);
        const auto* initFilter=aimOffset(
            profile_,
            "Research.InitTraceEntitiesOnly",
            game::OffsetKind::ModuleRva);
        const auto* manager=aimOffset(
            profile_,
            "Research.pGameTraceManager",
            game::OffsetKind::ModuleRva);

        if(!matrix || !matrix->value || !*matrix->value ||
           !traceShape || !traceShape->value || !*traceShape->value ||
           !initFilter || !initFilter->value || !*initFilter->value ||
           !manager || !manager->value || !*manager->value) {
            status_="TEAM LOS / profile="+std::to_string(profile_.offsets.size())+" missing";
            if(!matrix || !matrix->value || !*matrix->value)
                status_+=" ViewMatrix";
            if(!traceShape || !traceShape->value || !*traceShape->value)
                status_+=" TraceShape";
            if(!initFilter || !initFilter->value || !*initFilter->value)
                status_+=" InitTrace";
            if(!manager || !manager->value || !*manager->value)
                status_+=" TraceManager";
            state_=State::Rejected;
            return;
        }

        viewMatrixOffset_=*matrix->value;
        traceShapeRva_=*traceShape->value;
        initTraceFilterRva_=*initFilter->value;
        traceManagerRva_=*manager->value;
        expectedVersion_=profile_.expectedVersion;
        status_="TEAM LOS / initializing";
        state_=State::Idle;
    } catch (...) {
        status_="TEAM LOS / initialization rejected";
        state_=State::Rejected;
    }
}

void AimTeamLosProbe::resetForToggle() noexcept {
    lockedPawn_=0;
    lockedControllerSlot_=0;
    lastRefresh_={};
    // Never hide the reason a strict diagnostic rejected initialization.
    // F9 may reset the observation state, but a rejected probe must continue
    // to report the exact failure until the process is restarted with a
    // matching generated profile/build.
    if(state_!=State::Rejected)
        status_="TEAM LOS / aim near one living teammate; compare open vs wall";
}

void AimTeamLosProbe::initialize() noexcept {
    if(state_!=State::Idle)
        return;
    try {
        const auto installed=game::inspectInstalledGame(GetCurrentProcessId());
        std::string reason;
        const auto* client=installed.version.module("client.dll");
        if(!client ||
           game::compareVersions(
               expectedVersion_,
               installed.version,
               reason)!=game::Compatibility::Exact ||
           !game::userAddress(
               client->base,
               static_cast<std::size_t>(client->imageSize))) {
            status_="TEAM LOS / exact build mismatch";
            state_=State::Rejected;
            return;
        }

        moduleBase_=client->base;
        moduleSize_=client->imageSize;
        if(!withinModule(viewMatrixOffset_,moduleSize_) ||
           !withinModule(traceShapeRva_,moduleSize_) ||
           !withinModule(initTraceFilterRva_,moduleSize_) ||
           !withinModule(traceManagerRva_,moduleSize_)) {
            status_="TEAM LOS / generated trace RVA outside client.dll";
            state_=State::Rejected;
            return;
        }

        if(!executableAddress(moduleBase_+traceShapeRva_) ||
           !executableAddress(moduleBase_+initTraceFilterRva_)) {
            status_="TEAM LOS / generated trace code is not executable";
            state_=State::Rejected;
            return;
        }

        memory_=std::make_unique<game::WindowsReadOnlyMemory>(GetCurrentProcessId());
        status_="TEAM LOS / ready";
        state_=State::Ready;
    } catch (...) {
        memory_.reset();
        status_="TEAM LOS / initialization failed";
        state_=State::Rejected;
    }
}

bool AimTeamLosProbe::refresh(
    const std::array<float,16>& matrix,
    std::uint32_t width,
    std::uint32_t height) noexcept {
    using namespace game::research;
    if(!memory_)
        return false;
    const auto& memory=*memory_;

    std::uint64_t controller=0,list=0;
    if(!aimRead(memory,moduleBase_,offsets_.localController,controller) ||
       !aimPointerOkay(memory,controller) ||
       !aimRead(memory,moduleBase_,offsets_.entityList,list) ||
       !aimPointerOkay(memory,list)) {
        status_="TEAM LOS / waiting for local game state";
        return false;
    }

    const auto resolve=[&](std::uint32_t index) noexcept -> std::uint64_t {
        if(!validHandleIndex(index))
            return 0;
        std::uint64_t chunk=0,entity=0;
        if(!aimRead(memory,list,chunkPointerOffset(index),chunk) ||
           !aimPointerOkay(memory,chunk) ||
           !aimRead(memory,chunk,espEntryPointerOffset(index),entity) ||
           !aimPointerOkay(memory,entity))
            return 0;
        return entity;
    };

    std::uint32_t localHandle=0;
    if(!aimRead(memory,controller,offsets_.pawnHandle,localHandle)) {
        status_="TEAM LOS / local pawn handle unavailable";
        return false;
    }
    const auto localPawn=resolve(handleToIndex(localHandle));
    if(!localPawn) {
        status_="TEAM LOS / local pawn unresolved";
        return false;
    }

    std::uint8_t localTeam=0;
    if(!aimRead(memory,localPawn,offsets_.team,localTeam) ||
       (localTeam!=2 && localTeam!=3)) {
        status_="TEAM LOS / local team unavailable";
        return false;
    }

    std::uint64_t localScene=0;
    SemanticVec3 localOrigin{},viewOffset{};
    if(!aimRead(memory,localPawn,offsets_.sceneNode,localScene) ||
       !aimPointerOkay(memory,localScene) ||
       !aimRead(memory,localScene,offsets_.absOrigin,localOrigin) ||
       !aimRead(memory,localPawn,offsets_.viewOffset,viewOffset) ||
       !plausibleAimPosition(localOrigin) ||
       !viewOffset.finite()) {
        status_="TEAM LOS / local eye unavailable";
        return false;
    }

    const TraceVec3 eye{
        localOrigin.x+viewOffset.x,
        localOrigin.y+viewOffset.y,
        localOrigin.z+viewOffset.z};

    struct Target {
        std::uint64_t pawn=0;
        std::uint64_t scene=0;
        std::uint32_t slot=0;
        SemanticVec3 origin{};
    } target;

    const auto validate=[&](
        std::uint64_t pawn,
        std::uint32_t slot,
        Target& out) noexcept -> bool {
        if(!pawn || pawn==localPawn || !aimPointerOkay(memory,pawn))
            return false;
        std::int32_t health=0;
        std::uint8_t team=0;
        if(!aimRead(memory,pawn,offsets_.health,health) ||
           health<=0 || health>100 ||
           !aimRead(memory,pawn,offsets_.team,team) ||
           team!=localTeam)
            return false;

        std::uint64_t scene=0;
        SemanticVec3 origin{};
        if(!aimRead(memory,pawn,offsets_.sceneNode,scene) ||
           !aimPointerOkay(memory,scene) ||
           !aimRead(memory,scene,offsets_.absOrigin,origin) ||
           !plausibleAimPosition(origin))
            return false;

        out={pawn,scene,slot,origin};
        return true;
    };

    if(lockedPawn_ && lockedControllerSlot_ &&
       validate(lockedPawn_,lockedControllerSlot_,target)) {
        // Keep the same teammate through occlusion for direct open-vs-wall proof.
    } else {
        lockedPawn_=0;
        lockedControllerSlot_=0;
        float best=(std::numeric_limits<float>::max)();
        for(std::uint32_t slot=1;
            slot<=kAimRuntimePlayerCap;
            ++slot) {
            const auto otherController=resolve(slot);
            if(!otherController || otherController==controller)
                continue;

            std::uint32_t handle=0;
            if(!aimRead(memory,otherController,offsets_.pawnHandle,handle))
                continue;

            Target candidate;
            if(!validate(
                    resolve(handleToIndex(handle)),
                    slot,
                    candidate))
                continue;

            const std::array<float,3> center{
                candidate.origin.x,
                candidate.origin.y,
                candidate.origin.z+40.0f};
            const auto screen=projectWorld(
                matrix,
                center,
                static_cast<int>(width),
                static_cast<int>(height));
            if(!screen || !screen->onScreen)
                continue;

            const float dx=
                static_cast<float>(screen->x)-
                static_cast<float>(width)*0.5f;
            const float dy=
                static_cast<float>(screen->y)-
                static_cast<float>(height)*0.5f;
            const float d2=dx*dx+dy*dy;
            if(!std::isfinite(d2) || d2>=best)
                continue;

            best=d2;
            target=candidate;
        }

        if(target.pawn) {
            lockedPawn_=target.pawn;
            lockedControllerSlot_=target.slot;
        }
    }

    if(!target.pawn) {
        status_="TEAM LOS / aim near one living teammate; no teammate locked";
        return false;
    }

    std::uint64_t traceManager=0;
    if(!aimRead(
            memory,
            moduleBase_,
            traceManagerRva_,
            traceManager) ||
       !aimPointerOkay(memory,traceManager)) {
        status_="TEAM LOS / trace manager unavailable";
        return false;
    }

    TraceObservation observation{};
    const TraceVec3 targetPoint{
        target.origin.x,
        target.origin.y,
        target.origin.z+40.0f};
    if(!guardedTrace(
            moduleBase_+traceShapeRva_,
            moduleBase_+initTraceFilterRva_,
            traceManager,
            localPawn,
            target.pawn,
            eye,
            targetPoint,
            observation)) {
        status_="TEAM LOS / trace ABI rejected";
        return false;
    }

    char fraction[24]{};
    std::snprintf(
        fraction,
        sizeof(fraction),
        "%.3f",
        static_cast<double>(observation.fraction));

    const char* hitLabel=
        observation.hitEntity==target.pawn
            ? "TARGET"
            : (observation.hitEntity ? "OTHER" : "NONE");

    status_=
        "TEAM LOS / T="+std::to_string(target.slot)+
        " HIT="+hitLabel+
        " FRAC="+fraction+
        " SOLID="+(observation.startSolid?"1":"0")+
        " LOS="+(observation.visible?"1":"0");
    return true;
}

std::vector<DrawCommand> AimTeamLosProbe::draw(
    std::uint32_t width,
    std::uint32_t height) noexcept {
    try {
        if(!width || !height)
            return {};

        const auto generation=
            gTeamLosProbeToggleGeneration.load(std::memory_order_acquire);
        if(observedToggleGeneration_!=generation) {
            observedToggleGeneration_=generation;
            resetForToggle();
        }

        if(state_==State::Idle)
            initialize();

        std::vector<DrawCommand> out;
        out.reserve(2);
        if(state_!=State::Ready || !memory_) {
            if(!status_.empty())
                appendStatus(out,width,status_);
            return out;
        }

        std::array<float,16> matrix{};
        if(!aimRead(
                *memory_,
                moduleBase_,
                viewMatrixOffset_,
                matrix)) {
            appendStatus(out,width,"TEAM LOS / view matrix unavailable");
            return out;
        }

        const auto now=std::chrono::steady_clock::now();
        if(lastRefresh_.time_since_epoch().count()==0 ||
           now-lastRefresh_>=kRefresh) {
            (void)refresh(matrix,width,height);
            lastRefresh_=now;
        }

        appendStatus(
            out,
            width,
            status_.empty() ? "TEAM LOS / waiting" : status_);
        return out;
    } catch (...) {
        lockedPawn_=0;
        lockedControllerSlot_=0;
        status_="TEAM LOS / runtime rejected";
        state_=State::Rejected;
        return {};
    }
}

} // namespace flux::features::aim
