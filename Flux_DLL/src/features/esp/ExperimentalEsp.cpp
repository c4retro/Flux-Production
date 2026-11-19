#include "ExperimentalEsp.h"
#include "src/game/WindowsGameContext.h"
#include "src/game/EntityProjection.h"
#include "src/game/Offsets.h"
#include "src/game/ProbeBuildGate.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

namespace flux {
namespace {
using namespace game::research;
constexpr Color kBoxRed{238,71,78,255};
constexpr Color kPanel{0,0,0,175};
constexpr Color kStatus{255,255,255,255};
constexpr std::uint64_t kPeriodMs=100;
constexpr unsigned kScanSlots=64;

template<typename T>
bool readValue(const game::WindowsReadOnlyMemory& memory,std::uint64_t base,std::uint64_t offset,T& value) noexcept {
    std::uint64_t address=0;
    return game::checkedAdd(base,offset,address) &&
        memory.read(address,std::as_writable_bytes(std::span<T>(&value,1)));
}
bool pointerOkay(const game::WindowsReadOnlyMemory& memory,std::uint64_t value) noexcept {
    return game::userAddress(value,sizeof(std::uint64_t)) && memory.readable(value,sizeof(std::uint64_t));
}
bool plausibleOrigin(const std::array<float,3>& pos) noexcept {
    return std::all_of(pos.begin(),pos.end(),[](float x){return std::isfinite(x)&&std::abs(x)<100000.0f;});
}
void rect(std::vector<DrawCommand>& out,float x,float y,float w,float h,Color color) {
    if(w>0&&h>0)out.push_back({DrawCommand::Kind::Rectangle,x,y,w,h,color,{}});
}
void outline(std::vector<DrawCommand>& out,float x,float y,float w,float h,Color color) {
    constexpr float thick=2.0f;
    rect(out,x,y,w,thick,color);rect(out,x,y+h-thick,w,thick,color);
    rect(out,x,y,thick,h,color);rect(out,x+w-thick,y,thick,h,color);
}
std::string shortStatus(const std::string& status) {
    // UI atlas holds ASCII 33..126; keep the status short enough for 1080p.
    return status.substr(0,74);
}
}
ExperimentalEsp::ExperimentalEsp(const std::filesystem::path& path) noexcept {
    try {
        game::OffsetProfile profile;
        std::string error;
        if(!game::loadOffsets(path,profile,error)){status_="offset profile unavailable";return;}
        auto get=[&](const char* name,game::OffsetKind kind)->std::uint64_t {
            for(const auto& o:profile.offsets)if(o.name==name && o.kind==kind && o.value)return *o.value;
            return 0;
        };
        const auto module=game::OffsetKind::ModuleRva,field=game::OffsetKind::FieldOffset;
        o_.localPawn=get("dwLocalPlayerPawn",module);
        o_.localController=get("dwLocalPlayerController",module);
        o_.list=get("dwEntityList",module);
        o_.matrix=get("dwViewMatrix",module);
        o_.health=get("C_BaseEntity.m_iHealth",field);
        o_.team=get("C_BaseEntity.m_iTeamNum",field);
        o_.pawnHandle=get("CCSPlayerController.m_hPlayerPawn",field);
        o_.scene=get("C_BaseEntity.m_pGameSceneNode",field);
        o_.origin=get("CGameSceneNode.m_vecAbsOrigin",field);
        if(!o_.localPawn||!o_.localController||!o_.list||!o_.matrix||!o_.health||!o_.team||
           !o_.pawnHandle||!o_.scene||!o_.origin){status_="missing offset definitions";return;}
        // The bundled offset profile intentionally has unbound module hashes.
        // Compare the *installed* CS2 executable and DLL fingerprints against
        // the independently observed read-only research checkpoint instead.
        // Never try unverified entity reads on a different game build.
        const auto installed=game::inspectInstalledGame(GetCurrentProcessId());
        const auto* client=installed.version.module("client.dll");
        const auto* engine=installed.version.module("engine2.dll");
        if(!client||!engine||
           !game::research::probeFingerprintMatches(installed.version.steamBuildId,
                                                     client->sha256,engine->sha256)){
            status_="CS2 build/fingerprint mismatch - ESP disabled";return;
        }
        memory_=std::make_unique<game::WindowsReadOnlyMemory>(GetCurrentProcessId());
        status_="waiting for live local pawn";
    }catch(...){status_="ESP initialization failed";memory_.reset();}
}
ExperimentalEsp::~ExperimentalEsp()=default;
void ExperimentalEsp::sample(std::uint32_t width,std::uint32_t height) {
    cached_.clear();
    if(!memory_)return;
    const auto* memory=memory_.get();
    const auto module=reinterpret_cast<std::uint64_t>(GetModuleHandleW(L"client.dll"));
    if(!module){status_="client.dll not loaded";return;}
    std::uint64_t pawn=0,controller=0,list=0;
    if(!readValue(*memory,module,o_.localPawn,pawn)||!pointerOkay(*memory,pawn)){
        status_="local pawn not ready";return;
    }
    if(!readValue(*memory,module,o_.localController,controller)||!pointerOkay(*memory,controller)){
        status_="local controller not ready";return;
    }
    if(!readValue(*memory,module,o_.list,list)||!pointerOkay(*memory,list)){
        status_="entity list unavailable";return;
    }
    std::uint32_t localHandle=0;
    if(!readValue(*memory,controller,o_.pawnHandle,localHandle)||!validHandleIndex(handleToIndex(localHandle))){
        status_="local pawn handle invalid";return;
    }
    const auto resolve=[&](std::uint32_t idx)->std::uint64_t {
        if(!validHandleIndex(idx))return 0;
        std::uint64_t chunk=0,result=0;
        if(!readValue(*memory,list,chunkPointerOffset(idx),chunk)||!pointerOkay(*memory,chunk))return 0;
        // v0.2.46 probe observed 0x10/0x70 entity linkage; keep the local
        // direct-vs-indexed pawn check below as the fail-closed guard.
        if(!readValue(*memory,chunk,espEntryPointerOffset(idx),result)||!pointerOkay(*memory,result))return 0;
        return result;
    };
    if(resolve(handleToIndex(localHandle))!=pawn){
        status_="local pawn not linked in entity list";return;
    }
    std::int32_t localHp=0;
    std::uint8_t localTeam=0;
    if(!readValue(*memory,pawn,o_.health,localHp)||!readValue(*memory,pawn,o_.team,localTeam)||
        localHp<=0||localHp>100||(localTeam!=2&&localTeam!=3)){
        status_="local player in transition/dead";return;
    }
    std::array<float,16> matrix{};
    if(!readValue(*memory,module,o_.matrix,matrix)||
        !std::all_of(matrix.begin(),matrix.end(),[](float v){return std::isfinite(v)&&std::abs(v)<1e6f;})){
        status_="view matrix unavailable";return;
    }
    unsigned controllers=0, validPawns=0, enemies=0, origins=0, projected=0;
    for(std::uint32_t slot=1;slot<=kScanSlots;++slot){
        const auto otherController=resolve(slot);
        if(!otherController||otherController==controller)continue;
        ++controllers;
        std::uint32_t handle=0;
        if(!readValue(*memory,otherController,o_.pawnHandle,handle))continue;
        const auto otherPawn=resolve(handleToIndex(handle));
        if(!otherPawn||otherPawn==pawn)continue;
        std::int32_t hp=0;
        std::uint8_t team=0;
        if(!readValue(*memory,otherPawn,o_.health,hp)||hp<=0||hp>100||
           !readValue(*memory,otherPawn,o_.team,team)||(team!=2&&team!=3))continue;
        ++validPawns;
        if(team==localTeam)continue;
        ++enemies;
        std::uint64_t scene=0;
        std::array<float,3> feet{};
        if(!readValue(*memory,otherPawn,o_.scene,scene)||!pointerOkay(*memory,scene)||
           !readValue(*memory,scene,o_.origin,feet)||!plausibleOrigin(feet))continue;
        ++origins;
        auto head=feet;
        head[2]+=72.0f; // Approximate standing head height; no bone array required.
        const auto bottom=projectWorld(matrix,feet,static_cast<int>(width),static_cast<int>(height));
        const auto top=projectWorld(matrix,head,static_cast<int>(width),static_cast<int>(height));
        if(!bottom||!top||!bottom->onScreen||!top->onScreen)continue;
        const float bh=static_cast<float>(bottom->y-top->y);
        if(!std::isfinite(bh)||bh<8||bh>height*0.9f)continue;
        const float bw=bh*0.45f;
        const float bx=static_cast<float>((bottom->x+top->x)/2.0)-bw*0.5f;
        const float by=static_cast<float>(top->y);
        if(bw<5||bx<0||by<0||bx+bw>width||by+bh>height)continue;
        outline(cached_,bx,by,bw,bh,kBoxRed);
        ++projected;
    }
    // On-screen counters distinguish player-link failures from projection
    // failures without changing any approved menu or launcher appearance.
    status_="boxes="+std::to_string(projected)+" pawns="+std::to_string(validPawns)+
        " enemy="+std::to_string(enemies)+" origins="+std::to_string(origins)+
        " controllers="+std::to_string(controllers);
}
std::vector<DrawCommand> ExperimentalEsp::draw(std::uint32_t width,std::uint32_t height) noexcept {
    try{
        if(width<320||height<240||width>16384||height>16384)return {};
        const auto now=GetTickCount64();
        if(!lastSample_||now-lastSample_>=kPeriodMs||lastWidth_!=width||lastHeight_!=height){
            lastSample_=now;lastWidth_=width;lastHeight_=height;sample(width,height);
        }
        auto draw=cached_;
        const float x=(std::max)(375.0f,static_cast<float>(width)-760.0f);
        const auto label="ESP TEST / "+shortStatus(status_);
        rect(draw,x,12.0f,static_cast<float>(label.size()*10+16),25.0f,kPanel);
        draw.push_back({DrawCommand::Kind::Text,x+8,14,0,0,kStatus,label});
        return draw;
    }catch(...){return {};}
}
} // namespace flux
