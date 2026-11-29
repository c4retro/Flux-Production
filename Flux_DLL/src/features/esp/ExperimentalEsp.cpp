#include "ExperimentalEsp.h"
#include "Flux_DLL/src/features/esp/EspPlayerFilter.h"
#include "Flux_DLL/src/features/esp/EspControlledPawn.h"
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
#include <cstring>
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
// Hard time budget: a bad entity graph cannot monopolize the Present callback.
constexpr auto kReadBudget=std::chrono::microseconds{1800};

// Only used after fingerprint approval and only on the injected process itself.
// The small MSVC SEH boundary prevents transient unmapped game pointers from
// crashing the process. No Windows process-memory syscalls in the hot path.
__declspec(noinline) bool guardedCopy(void* dest,const void* source,std::size_t size) noexcept {
    __try {
        std::memcpy(dest,source,size);
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct LiveReader {
    bool read(std::uint64_t address,std::span<std::byte> out) const noexcept {
        return !out.empty()&&out.size()<=256&&game::userAddress(address,out.size())&&
               guardedCopy(out.data(),reinterpret_cast<const void*>(address),out.size());
    }
};
template<class T>
bool readValue(const LiveReader& reader,std::uint64_t base,
               std::uint64_t offset,T& value) noexcept {
    std::uint64_t address=0;
    return game::checkedAdd(base,offset,address)&&
           reader.read(address,std::as_writable_bytes(std::span<T>(&value,1)));
}
bool pointerOkay(const LiveReader& memory,std::uint64_t value) noexcept {
    std::uint64_t probe=0;
    return game::userAddress(value,sizeof(probe))&&readValue(memory,value,0,probe);
}
bool plausibleOrigin(const std::array<float,3>& pos) noexcept {
    return std::all_of(pos.begin(),pos.end(),[](float x){return std::isfinite(x)&&std::abs(x)<100000.0f;});
}
void rect(std::vector<DrawCommand>& out,float x,float y,float w,float h,Color color) {
    if(w>0&&h>0)out.push_back({DrawCommand::Kind::Rectangle,x,y,w,h,color,{}});
}
void outline(std::vector<DrawCommand>& out,float x,float y,float w,float h,Color color) {
    constexpr float t=2.0f;
    rect(out,x,y,w,t,color);rect(out,x,y+h-t,w,t,color);
    rect(out,x,y,t,h,color);rect(out,x+w-t,y,t,h,color);
}
void statusLabel(std::vector<DrawCommand>& draw,std::uint32_t width,const std::string& status) {
    const auto text="ESP TEST / "+status.substr(0,74);
    const float x=(std::max)(375.0f,static_cast<float>(width)-760.0f);
    rect(draw,x,12.0f,static_cast<float>(text.size()*10+16),25.0f,kPanel);
    draw.push_back({DrawCommand::Kind::Text,x+8,14,0,0,kStatus,text});
}
}

ExperimentalEsp::ExperimentalEsp(const std::filesystem::path& path) noexcept {
    try {
        game::OffsetProfile profile;
        std::string error;
        if(!game::loadOffsets(path,profile,error) ||
           profile.profileId!=game::research::kProbeProfileId)return;
        expectedVersion_=profile.expectedVersion;
        auto get=[&](const char* name,game::OffsetKind kind)->std::uint64_t {
            for(const auto& o:profile.offsets)
                if(o.name==name&&o.kind==kind&&o.value)return *o.value;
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
        if(o_.localPawn&&o_.localController&&o_.list&&o_.matrix&&o_.health&&
           o_.team&&o_.pawnHandle&&o_.scene&&o_.origin)
            init_.store(Init::Idle);
    } catch (...) {} // No offsets never allows live reads.
}
ExperimentalEsp::~ExperimentalEsp() {initWorker_.request_stop();}
void ExperimentalEsp::initialize() noexcept {
    try {
        const auto installed=game::inspectInstalledGame(GetCurrentProcessId());
        const auto* client=installed.version.module("client.dll");
        const auto* engine=installed.version.module("engine2.dll");
        std::string compatibilityReason;
        if(!client||!engine||
           game::compareVersions(expectedVersion_,installed.version,compatibilityReason)!=game::Compatibility::Exact||
           !game::research::probeFingerprintMatches(installed.version.steamBuildId,
                                                     client->sha256,engine->sha256)||
           !game::userAddress(client->base,static_cast<std::size_t>(client->imageSize))) {
            init_.store(Init::Rejected,std::memory_order_release);
            return;
        }
        moduleBase_=client->base;
        init_.store(Init::Ready,std::memory_order_release);
    } catch (...) {init_.store(Init::Rejected,std::memory_order_release);}
}
std::vector<DrawCommand> ExperimentalEsp::drawLive(std::uint32_t width,
                                                   std::uint32_t height,int filter) const {
    LiveReader mem;
    std::vector<DrawCommand> draw;
    draw.reserve(48);
    const auto start=std::chrono::steady_clock::now();
    // The direct local pawn may still name the dead original pawn after a
    // human takes over a bot. Never assume it is the actively controlled one.
    std::uint64_t directPawn=0,controller=0,list=0;
    const bool directReady=readValue(mem,moduleBase_,o_.localPawn,directPawn)&&
                           pointerOkay(mem,directPawn);
    if(!readValue(mem,moduleBase_,o_.localController,controller)||!pointerOkay(mem,controller)){
        statusLabel(draw,width,"local controller not ready");return draw;
    }
    if(!readValue(mem,moduleBase_,o_.list,list)||!pointerOkay(mem,list)){
        statusLabel(draw,width,"entity list unavailable");return draw;
    }
    const auto resolve=[&](std::uint32_t idx)->std::uint64_t {
        if(!validHandleIndex(idx))return 0;
        std::uint64_t chunk=0,result=0;
        if(!readValue(mem,list,chunkPointerOffset(idx),chunk)||!pointerOkay(mem,chunk))return 0;
        if(!readValue(mem,chunk,espEntryPointerOffset(idx),result)||!pointerOkay(mem,result))return 0;
        return result;
    };
    // Offsets below are build-specific client-schema candidates. The existing
    // SHA/build gate above is mandatory; never use them on a new game build.
    std::uint8_t controllingBot=0,controllerAlive=0;
    if(!readValue(mem,controller,features::kControllingBotFieldCandidate,controllingBot)||
       !readValue(mem,controller,features::kControllerPawnAliveFieldCandidate,controllerAlive)||
       controllingBot>1||controllerAlive>1){
        statusLabel(draw,width,"player control state unavailable");return draw;
    }
    std::uint32_t localHandle=0;
    if(!readValue(mem,controller,o_.pawnHandle,localHandle)||
       !validHandleIndex(handleToIndex(localHandle))){
        statusLabel(draw,width,"controlled pawn handle invalid");return draw;
    }
    const auto controllerPawn=resolve(handleToIndex(localHandle));
    if(!controllerPawn){
        statusLabel(draw,width,"controlled pawn not in entity list");return draw;
    }
    bool originalBotLinked=false;
    std::uint64_t originalBotPawn=0;
    if(controllingBot==1){
        std::uint32_t originalHandle=0;
        if(readValue(mem,controller,features::kOriginalBotControllerFieldCandidate,originalHandle)&&
           validHandleIndex(handleToIndex(originalHandle))){
            const auto originalController=resolve(handleToIndex(originalHandle));
            if(originalController && originalController!=controller){
                std::uint32_t originalBotHandle=0;
                if(readValue(mem,originalController,o_.pawnHandle,originalBotHandle)&&
                   validHandleIndex(handleToIndex(originalBotHandle))){
                    originalBotPawn=resolve(handleToIndex(originalBotHandle));
                    originalBotLinked=(originalBotPawn!=0);
                }
            }
        }
    }
    const auto active=features::chooseControlledPawn(
        directReady?directPawn:0,controllerPawn,originalBotPawn,
        controllingBot,controllerAlive,originalBotLinked);
    if(!active.pawn){
        const char* reason=controllingBot==1 ?
                             (originalBotLinked && directReady ?
                                 "bot pawn ownership mismatch" : "bot takeover ownership unresolved") :
                           controllerAlive==0 ? "dead / spectating (no controlled pawn)" :
                           !directReady ? "local pawn not ready" :
                           "local pawn not linked in entity list";
        statusLabel(draw,width,reason);return draw;
    }
    const auto pawn=active.pawn;
    std::int32_t hp=0;
    std::uint8_t localTeam=0,controllerTeam=0;
    if(!readValue(mem,pawn,o_.health,hp)||hp<=0||hp>100){
        statusLabel(draw,width,"selected pawn dead / health unavailable");return draw;
    }
    if(!readValue(mem,pawn,o_.team,localTeam)||(localTeam!=2&&localTeam!=3)||
       !readValue(mem,controller,o_.team,controllerTeam)||controllerTeam!=localTeam){
        statusLabel(draw,width,"selected pawn team mismatch");return draw;
    }
    std::array<float,16> matrix{};
    if(!readValue(mem,moduleBase_,o_.matrix,matrix)||
       !std::all_of(matrix.begin(),matrix.end(),
                    [](float v){return std::isfinite(v)&&std::abs(v)<1e6f;})){
        statusLabel(draw,width,"view matrix unavailable");return draw;
    }
    unsigned controllers=0,pawns=0,enemies=0,origins=0,projected=0;
    bool budgetHit=false;
    for(std::uint32_t slot=1;slot<=kScanSlots;++slot){
        if((slot&7U)==1U && std::chrono::steady_clock::now()-start>kReadBudget){
            budgetHit=true;break;
        }
        const auto otherController=resolve(slot);
        if(!otherController||otherController==controller)continue;
        ++controllers;
        std::uint32_t handle=0;
        if(!readValue(mem,otherController,o_.pawnHandle,handle))continue;
        const auto otherPawn=resolve(handleToIndex(handle));
        if(!otherPawn||otherPawn==pawn)continue;
        std::int32_t otherHp=0;
        std::uint8_t team=0;
        if(!readValue(mem,otherPawn,o_.health,otherHp)||otherHp<=0||otherHp>100||
           !readValue(mem,otherPawn,o_.team,team)||(team!=2&&team!=3))continue;
        ++pawns;
        if(team!=localTeam)++enemies;
        if(!features::espPlayerIncluded(filter,localTeam,team))continue;
        std::uint64_t scene=0;
        std::array<float,3> feet{};
        if(!readValue(mem,otherPawn,o_.scene,scene)||!pointerOkay(mem,scene)||
           !readValue(mem,scene,o_.origin,feet)||!plausibleOrigin(feet))continue;
        ++origins;
        auto head=feet;
        head[2]+=72.0f; // Still a candidate height, not a verified bone position.
        const auto bottom=projectWorld(matrix,feet,static_cast<int>(width),static_cast<int>(height));
        const auto top=projectWorld(matrix,head,static_cast<int>(width),static_cast<int>(height));
        if(!bottom||!top||!bottom->onScreen||!top->onScreen)continue;
        const float h=static_cast<float>(bottom->y-top->y);
        if(!std::isfinite(h)||h<8||h>height*0.9f)continue;
        const float w=h*0.45f;
        const float x=static_cast<float>((bottom->x+top->x)/2.0)-w*0.5f;
        const float y=static_cast<float>(top->y);
        if(w<5||x<0||y<0||x+w>width||y+h>height)continue;
        outline(draw,x,y,w,h,team==localTeam?kBoxBlue:kBoxRed);
        ++projected;
    }
    std::string status=std::string(active.mode==features::ControlledPawnMode::BotTakeover ?
                                   "mode=BOT " : "mode=SELF ")+
                       "boxes="+std::to_string(projected)+" pawns="+std::to_string(pawns)+
                       " enemy="+std::to_string(enemies)+" origins="+std::to_string(origins)+
                       " controllers="+std::to_string(controllers);
    if(budgetHit)status+=" budget-limited";
    statusLabel(draw,width,status);
    return draw;
}
std::vector<DrawCommand> ExperimentalEsp::draw(std::uint32_t width,
                                              std::uint32_t height,int filter) noexcept {
    try {
        if(width<320||height<240||width>16384||height>16384)return {};
        auto state=init_.load(std::memory_order_acquire);
        if(state==Init::Idle){
            init_.store(Init::Starting,std::memory_order_release);
            try {initWorker_=std::jthread([this](std::stop_token){initialize();});}
            catch (...) {init_.store(Init::Rejected,std::memory_order_release);}
            state=init_.load(std::memory_order_acquire);
        }
        if(state==Init::Ready)return drawLive(width,height,filter);
        std::vector<DrawCommand> out;
        statusLabel(out,width,state==Init::NoOffsets?"missing offset definitions":
                    state==Init::Rejected?"CS2 build/fingerprint mismatch - ESP disabled":
                    "verifying CS2 build (no entity reads yet)");
        return out;
    } catch (...) {return {};}
}
}
