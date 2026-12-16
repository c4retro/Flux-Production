#include "AimVisibilityProbe.h"
#include "src/game/EntityProjection.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <limits>
#include <span>
#include <string>
#include <utility>

namespace flux::features::aim {
namespace {
std::atomic<bool> gVisibilityProbeEnabled{false};
std::atomic<std::uint64_t> gVisibilityProbeToggleGeneration{0};
constexpr auto kRefresh = std::chrono::milliseconds{125};
constexpr Color kPanel{0,0,0,205};
constexpr Color kText{255,255,255,255};

void appendStatus(std::vector<DrawCommand>& out,std::uint32_t width,std::string text) {
    constexpr float x=18.0f,y=100.0f,h=22.0f,scale=0.62f;
    if(text.size()>150) text.resize(150);
    const float maxWidth=(std::max)(120.0f,static_cast<float>(width)-36.0f);
    const float w=(std::min)(maxWidth,static_cast<float>(text.size())*kGlyphWidth*scale+16.0f);
    out.push_back({DrawCommand::Kind::Rectangle,x,y,w,h,kPanel,{}});
    out.push_back({DrawCommand::Kind::Text,x+8.0f,y+3.0f,0,0,kText,std::move(text),0,0,scale});
}

std::string hexMask(const std::array<std::uint32_t,2>& mask) {
    char buffer[32]{};
    std::snprintf(buffer,sizeof(buffer),"%08X:%08X",mask[1],mask[0]);
    return buffer;
}
} // namespace

bool aimVisibilityProbeEnabled() noexcept {
    return gVisibilityProbeEnabled.load(std::memory_order_acquire);
}

void setAimVisibilityProbeEnabled(bool enabled) noexcept {
    const bool previous=gVisibilityProbeEnabled.exchange(enabled,std::memory_order_acq_rel);
    if(previous!=enabled)
        gVisibilityProbeToggleGeneration.fetch_add(1,std::memory_order_acq_rel);
}

AimVisibilityProbe::AimVisibilityProbe(const std::filesystem::path& offsetPath) noexcept {
    try {
        std::string error;
        if(!game::loadOffsets(offsetPath,profile_,error) ||
           !extractAimRuntimeOffsets(profile_,offsets_,error) ||
           !extractAimVisibilityOffsets(profile_,visibility_,error)) {
            status_="VIS PROBE / requires generated 83-entry visibility profile";
            state_=State::Rejected;
            return;
        }
        const auto* matrix=aimOffset(profile_,"dwViewMatrix",game::OffsetKind::ModuleRva);
        if(!matrix || !matrix->value || !*matrix->value) {
            status_="VIS PROBE / view matrix unavailable";
            state_=State::Rejected;
            return;
        }
        viewMatrixOffset_=*matrix->value;
        expectedVersion_=profile_.expectedVersion;
        status_="VIS PROBE / initializing";
        state_=State::Idle;
    } catch (...) {
        status_="VIS PROBE / initialization rejected";
        state_=State::Rejected;
    }
}

void AimVisibilityProbe::resetForToggle() noexcept {
    lockedPawn_=0;
    lockedControllerSlot_=0;
    lastRefresh_={};
    status_="VIS PROBE / aim near one living player; compare open vs wall";
}

void AimVisibilityProbe::initialize() noexcept {
    if(state_!=State::Idle) return;
    try {
        const auto installed=game::inspectInstalledGame(GetCurrentProcessId());
        std::string reason;
        const auto* client=installed.version.module("client.dll");
        if(!client || game::compareVersions(expectedVersion_,installed.version,reason)!=game::Compatibility::Exact ||
           !game::userAddress(client->base,static_cast<std::size_t>(client->imageSize))) {
            status_="VIS PROBE / exact build mismatch";
            state_=State::Rejected;
            return;
        }
        moduleBase_=client->base;
        memory_=std::make_unique<game::WindowsReadOnlyMemory>(GetCurrentProcessId());
        status_="VIS PROBE / ready";
        state_=State::Ready;
    } catch (...) {
        memory_.reset();
        status_="VIS PROBE / initialization failed";
        state_=State::Rejected;
    }
}

bool AimVisibilityProbe::refresh(
    const std::array<float,16>& matrix,
    std::uint32_t width,
    std::uint32_t height) noexcept {
    using namespace game::research;
    if(!memory_) return false;
    const auto& memory=*memory_;

    std::uint64_t controller=0,list=0;
    if(!aimRead(memory,moduleBase_,offsets_.localController,controller) ||
       !aimPointerOkay(memory,controller) ||
       !aimRead(memory,moduleBase_,offsets_.entityList,list) ||
       !aimPointerOkay(memory,list)) {
        status_="VIS PROBE / waiting for local game state";
        return false;
    }

    const auto resolve=[&](std::uint32_t index) noexcept -> std::uint64_t {
        if(!validHandleIndex(index)) return 0;
        std::uint64_t chunk=0,entity=0;
        if(!aimRead(memory,list,chunkPointerOffset(index),chunk) || !aimPointerOkay(memory,chunk) ||
           !aimRead(memory,chunk,espEntryPointerOffset(index),entity) || !aimPointerOkay(memory,entity))
            return 0;
        return entity;
    };

    std::uint32_t localSlot=0;
    for(std::uint32_t slot=1;slot<=kAimRuntimePlayerCap;++slot) {
        if(resolve(slot)==controller) { localSlot=slot; break; }
    }
    if(!localSlot) {
        status_="VIS PROBE / local controller slot unresolved";
        return false;
    }

    std::uint32_t localHandle=0;
    if(!aimRead(memory,controller,offsets_.pawnHandle,localHandle)) {
        status_="VIS PROBE / local pawn handle unavailable";
        return false;
    }
    const auto localPawn=resolve(handleToIndex(localHandle));
    if(!localPawn) {
        status_="VIS PROBE / local pawn unresolved";
        return false;
    }

    struct Target { std::uint64_t pawn=0,scene=0; std::uint32_t slot=0; SemanticVec3 origin{}; } target;
    const auto validate=[&](std::uint64_t pawn,std::uint32_t slot,Target& out) noexcept -> bool {
        if(!pawn || pawn==localPawn || !aimPointerOkay(memory,pawn)) return false;
        std::int32_t health=0;
        if(!aimRead(memory,pawn,offsets_.health,health) || health<=0 || health>100) return false;
        std::uint64_t scene=0; SemanticVec3 origin{};
        if(!aimRead(memory,pawn,offsets_.sceneNode,scene) || !aimPointerOkay(memory,scene) ||
           !aimRead(memory,scene,offsets_.absOrigin,origin) || !plausibleAimPosition(origin)) return false;
        out={pawn,scene,slot,origin}; return true;
    };

    if(lockedPawn_ && lockedControllerSlot_ && validate(lockedPawn_,lockedControllerSlot_,target)) {
        // keep exact target through occlusion; the point is to observe visibility
    } else {
        lockedPawn_=0; lockedControllerSlot_=0;
        float best=(std::numeric_limits<float>::max)();
        for(std::uint32_t slot=1;slot<=kAimRuntimePlayerCap;++slot) {
            const auto otherController=resolve(slot);
            if(!otherController || otherController==controller) continue;
            std::uint32_t handle=0;
            if(!aimRead(memory,otherController,offsets_.pawnHandle,handle)) continue;
            Target candidate;
            if(!validate(resolve(handleToIndex(handle)),slot,candidate)) continue;
            const std::array<float,3> center{candidate.origin.x,candidate.origin.y,candidate.origin.z+40.0f};
            const auto screen=projectWorld(matrix,center,static_cast<int>(width),static_cast<int>(height));
            if(!screen || !screen->onScreen) continue;
            const float dx=static_cast<float>(screen->x)-static_cast<float>(width)*0.5f;
            const float dy=static_cast<float>(screen->y)-static_cast<float>(height)*0.5f;
            const float d2=dx*dx+dy*dy;
            if(!std::isfinite(d2) || d2>=best) continue;
            best=d2; target=candidate;
        }
        if(target.pawn) { lockedPawn_=target.pawn; lockedControllerSlot_=target.slot; }
    }

    if(!target.pawn) {
        status_="VIS PROBE / aim near one living player; no target locked";
        return false;
    }

    std::uint64_t stateAddress=0;
    if(!game::checkedAdd(target.pawn,visibility_.spottedState,stateAddress)) {
        status_="VIS PROBE / spotted-state address overflow";
        return false;
    }
    std::uint8_t spotted=0;
    std::array<std::uint32_t,2> mask{};
    if(!aimRead(memory,stateAddress,visibility_.spotted,spotted) || spotted>1 ||
       !aimRead(memory,stateAddress,visibility_.spottedByMask,mask)) {
        status_="VIS PROBE / spotted-state read rejected";
        return false;
    }

    const bool bitSlot=spottedMaskBit(mask,localSlot);
    const bool bitPrev=localSlot>0 ? spottedMaskBit(mask,localSlot-1) : false;
    status_="VIS PROBE / T="+std::to_string(target.slot)+
        " L="+std::to_string(localSlot)+
        " SPOTTED="+std::to_string(static_cast<unsigned>(spotted))+
        " MASK="+hexMask(mask)+
        " BIT[L]="+(bitSlot?"1":"0")+
        " BIT[L-1]="+(bitPrev?"1":"0");
    return true;
}

std::vector<DrawCommand> AimVisibilityProbe::draw(
    std::uint32_t width,
    std::uint32_t height) noexcept {
    try {
        if(!width || !height) return {};
        const auto generation=gVisibilityProbeToggleGeneration.load(std::memory_order_acquire);
        if(observedToggleGeneration_!=generation) {
            observedToggleGeneration_=generation;
            resetForToggle();
        }
        if(state_==State::Idle) initialize();

        std::vector<DrawCommand> out;
        out.reserve(2);
        if(state_!=State::Ready || !memory_) {
            if(!status_.empty()) appendStatus(out,width,status_);
            return out;
        }

        std::array<float,16> matrix{};
        if(!aimRead(*memory_,moduleBase_,viewMatrixOffset_,matrix)) {
            appendStatus(out,width,"VIS PROBE / view matrix unavailable");
            return out;
        }

        const auto now=std::chrono::steady_clock::now();
        if(lastRefresh_.time_since_epoch().count()==0 || now-lastRefresh_>=kRefresh) {
            (void)refresh(matrix,width,height);
            lastRefresh_=now;
        }

        appendStatus(out,width,status_.empty()?"VIS PROBE / waiting":status_);
        return out;
    } catch (...) {
        lockedPawn_=0;
        lockedControllerSlot_=0;
        status_="VIS PROBE / runtime rejected";
        state_=State::Rejected;
        return {};
    }
}

} // namespace flux::features::aim
