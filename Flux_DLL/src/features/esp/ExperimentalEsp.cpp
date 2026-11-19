#include "ExperimentalEsp.h"
#include "Flux_DLL/src/features/esp/EspPlayerFilter.h"
#include "src/game/WindowsGameContext.h"
#include "src/game/EntityProjection.h"
#include "src/game/Offsets.h"
#include "src/game/ProbeBuildGate.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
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
constexpr Color kBoxBlue{82,178,248,255};
constexpr Color kPanel{0,0,0,175};
constexpr Color kStatus{255,255,255,255};
constexpr unsigned kScanSlots=64;
constexpr std::uint64_t kMaxSnapshotAgeMs=250;
constexpr auto kScanPeriod=std::chrono::milliseconds{50};

template<typename T>
bool readValue(const game::WindowsReadOnlyMemory& memory,std::uint64_t base,
               std::uint64_t offset,T& value) noexcept {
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
std::string shortStatus(const std::string& status){return status.substr(0,74);}
}

ExperimentalEsp::ExperimentalEsp(const std::filesystem::path& path) noexcept {
    try {
        game::OffsetProfile profile;
        std::string error;
        if(!game::loadOffsets(path,profile,error)){latest_.status="offset profile unavailable";return;}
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
        offsetReady_=o_.localPawn&&o_.localController&&o_.list&&o_.matrix&&o_.health&&
                     o_.team&&o_.pawnHandle&&o_.scene&&o_.origin;
        latest_.status=offsetReady_?"ESP worker not yet started":"missing offset definitions";
    } catch(...) {latest_.status="ESP initialization failed";}
}
ExperimentalEsp::~ExperimentalEsp() {
    enabled_=false;
    worker_.request_stop(); // jthread destructor joins before members are destroyed
}
void ExperimentalEsp::setEnabled(bool value) noexcept {enabled_.store(value);}

void ExperimentalEsp::publish(Snapshot next) noexcept {
    try {
        std::lock_guard lock(snapshotMutex_);
        latest_=std::move(next);
    } catch (...) {} // never propagate an exception from the detached sampler
}

ExperimentalEsp::Snapshot ExperimentalEsp::sample(const game::WindowsReadOnlyMemory& memory) const {
    Snapshot next;
    const auto module=reinterpret_cast<std::uint64_t>(GetModuleHandleW(L"client.dll"));
    if(!module){next.status="client.dll not loaded";return next;}
    std::uint64_t pawn=0,controller=0,list=0;
    if(!readValue(memory,module,o_.localPawn,pawn)||!pointerOkay(memory,pawn)){
        next.status="local pawn not ready";return next;
    }
    if(!readValue(memory,module,o_.localController,controller)||!pointerOkay(memory,controller)){
        next.status="local controller not ready";return next;
    }
    if(!readValue(memory,module,o_.list,list)||!pointerOkay(memory,list)){
        next.status="entity list unavailable";return next;
    }
    std::uint32_t localHandle=0;
    if(!readValue(memory,controller,o_.pawnHandle,localHandle)||
       !validHandleIndex(handleToIndex(localHandle))){
        next.status="local pawn handle invalid";return next;
    }
    const auto resolve=[&](std::uint32_t idx)->std::uint64_t {
        if(!validHandleIndex(idx))return 0;
        std::uint64_t chunk=0,result=0;
        if(!readValue(memory,list,chunkPointerOffset(idx),chunk)||!pointerOkay(memory,chunk))return 0;
        if(!readValue(memory,chunk,espEntryPointerOffset(idx),result)||!pointerOkay(memory,result))return 0;
        return result;
    };
    if(resolve(handleToIndex(localHandle))!=pawn){
        next.status="local pawn not linked in entity list";return next;
    }
    std::int32_t hp=0;
    if(!readValue(memory,pawn,o_.health,hp)||hp<=0||hp>100||
       !readValue(memory,pawn,o_.team,next.localTeam)||
       (next.localTeam!=2&&next.localTeam!=3)){
        next.status="local player in transition/dead";return next;
    }
    if(!readValue(memory,module,o_.matrix,next.matrix)||
       !std::all_of(next.matrix.begin(),next.matrix.end(),
                    [](float v){return std::isfinite(v)&&std::abs(v)<1e6f;})){
        next.status="view matrix unavailable";return next;
    }
    for(std::uint32_t slot=1;slot<=kScanSlots;++slot){
        const auto otherController=resolve(slot);
        if(!otherController||otherController==controller)continue;
        ++next.controllers;
        std::uint32_t handle=0;
        if(!readValue(memory,otherController,o_.pawnHandle,handle))continue;
        const auto otherPawn=resolve(handleToIndex(handle));
        if(!otherPawn||otherPawn==pawn)continue;
        std::int32_t otherHp=0;
        std::uint8_t team=0;
        if(!readValue(memory,otherPawn,o_.health,otherHp)||otherHp<=0||otherHp>100||
           !readValue(memory,otherPawn,o_.team,team)||(team!=2&&team!=3))continue;
        ++next.pawns;
        if(team!=next.localTeam)++next.enemies;
        std::uint64_t scene=0;
        std::array<float,3> feet{};
        if(!readValue(memory,otherPawn,o_.scene,scene)||!pointerOkay(memory,scene)||
           !readValue(memory,scene,o_.origin,feet)||!plausibleOrigin(feet))continue;
        ++next.origins;
        next.players.push_back(Player{otherPawn,team,feet});
    }
    next.whenMs=GetTickCount64();
    next.status="ready";
    return next;
}
void ExperimentalEsp::run(std::stop_token stop) noexcept {
    try {
        // Module enumeration and on-disk SHA-256 are expensive. Never do this
        // on the present callback, even during the first enabled ESP frame.
        const auto installed=game::inspectInstalledGame(GetCurrentProcessId());
        const auto* client=installed.version.module("client.dll");
        const auto* engine=installed.version.module("engine2.dll");
        if(!client||!engine||
           !game::research::probeFingerprintMatches(installed.version.steamBuildId,
                                                     client->sha256,engine->sha256)){
            Snapshot failed;failed.status="CS2 build/fingerprint mismatch - ESP disabled";
            publish(std::move(failed));return;
        }
        game::WindowsReadOnlyMemory memory(GetCurrentProcessId());
        while(!stop.stop_requested()){
            if(enabled_.load()){
                auto next=sample(memory);
                publish(std::move(next));
            }
            // Short sleeps allow shutdown without a 50ms render-thread stall.
            for(unsigned i=0;i<5&&!stop.stop_requested();++i)
                std::this_thread::sleep_for(std::chrono::milliseconds{10});
        }
    } catch (const std::exception& e) {
        Snapshot failed;failed.status=std::string("ESP worker error: ")+e.what();publish(std::move(failed));
    } catch (...) {
        Snapshot failed;failed.status="ESP worker error";publish(std::move(failed));
    }
}
std::vector<DrawCommand> ExperimentalEsp::draw(std::uint32_t width,
                                              std::uint32_t height,int playerFilter) noexcept {
    try {
        if(width<320||height<240||width>16384||height>16384)return {};
        setEnabled(true);
        if(offsetReady_&&!worker_.joinable())
            worker_=std::jthread([this](std::stop_token stop){run(stop);});
        Snapshot snapshot;
        {
            std::lock_guard lock(snapshotMutex_);
            snapshot=latest_;
        }
        auto now=GetTickCount64();
        std::vector<DrawCommand> draw;
        if(lastFilter_!=playerFilter){smooth_.clear();lastFilter_=playerFilter;}
        unsigned projected=0;
        if(snapshot.status=="ready"&&now>=snapshot.whenMs&&
           now-snapshot.whenMs<=kMaxSnapshotAgeMs){
            for(const auto& player:snapshot.players){
                if(!features::espPlayerIncluded(playerFilter,snapshot.localTeam,player.team))continue;
                auto head=player.feet;
                head[2]+=72.0f; // Candidate approximation; not a real skeleton/bone anchor.
                const auto bottom=projectWorld(snapshot.matrix,player.feet,
                                               static_cast<int>(width),static_cast<int>(height));
                const auto top=projectWorld(snapshot.matrix,head,
                                            static_cast<int>(width),static_cast<int>(height));
                if(!bottom||!top||!bottom->onScreen||!top->onScreen)continue;
                const float bh=static_cast<float>(bottom->y-top->y);
                if(!std::isfinite(bh)||bh<8||bh>height*0.9f)continue;
                const float bw=bh*0.45f;
                const float bx=static_cast<float>((bottom->x+top->x)/2.0)-bw*0.5f;
                const float by=static_cast<float>(top->y);
                if(bw<5||bx<0||by<0||bx+bw>width||by+bh>height)continue;
                // Mild temporal interpolation to limit the 50ms snapshot jumps.
                // Reset on teleport/large camera motion; never draw stale boxes.
                auto& box=smooth_[player.pawn];
                if(box.whenMs&&now>=box.whenMs&&now-box.whenMs<=200&&
                   std::abs(box.x-bx)<110&&std::abs(box.y-by)<110){
                    const auto dt=static_cast<float>(now-box.whenMs);
                    const float alpha=(std::clamp)(dt/(dt+55.0f),0.25f,1.0f);
                    box.x+=alpha*(bx-box.x);box.y+=alpha*(by-box.y);
                    box.w+=alpha*(bw-box.w);box.h+=alpha*(bh-box.h);
                } else box={bx,by,bw,bh,now};
                box.whenMs=now;
                outline(draw,box.x,box.y,box.w,box.h,
                        player.team==snapshot.localTeam?kBoxBlue:kBoxRed);
                ++projected;
            }
        }
        for(auto it=smooth_.begin();it!=smooth_.end();){
            if(now<it->second.whenMs||now-it->second.whenMs>250)it=smooth_.erase(it);
            else ++it;
        }
        std::string status=snapshot.status;
        if(status=="ready"){
            if(now<snapshot.whenMs||now-snapshot.whenMs>kMaxSnapshotAgeMs)
                status="ESP snapshot stale (worker slow)";
            else status="boxes="+std::to_string(projected)+" pawns="+std::to_string(snapshot.pawns)+
                        " enemy="+std::to_string(snapshot.enemies)+" origins="+
                        std::to_string(snapshot.origins)+" controllers="+
                        std::to_string(snapshot.controllers);
        }
        const float x=(std::max)(375.0f,static_cast<float>(width)-760.0f);
        const auto label="ESP TEST / "+shortStatus(status);
        rect(draw,x,12.0f,static_cast<float>(label.size()*10+16),25.0f,kPanel);
        draw.push_back({DrawCommand::Kind::Text,x+8,14,0,0,kStatus,label});
        return draw;
    } catch (...) {return {};}
}
} // namespace flux
