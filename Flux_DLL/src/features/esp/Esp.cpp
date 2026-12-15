#include "Esp.h"
#include "Flux_DLL/src/features/esp/EspPlayerFilter.h"
#include "Flux_DLL/src/features/esp/EspControlledPawn.h"
#include "Flux_DLL/src/features/esp/EspVisuals.h"
#include "src/game/WindowsGameContext.h"
#include "src/game/EntityProjection.h"
#include "src/game/Offsets.h"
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
#include <string_view>
#include <utility>

namespace flux {
namespace {
using namespace game::research;
constexpr Color kBoxRed{238,71,78,255};
constexpr Color kBoxBlue{82,178,248,255};
constexpr Color kPanel{0,0,0,175};
constexpr Color kStatus{255,255,255,255};
constexpr unsigned kScanSlots=64;
constexpr auto kReadBudget=std::chrono::microseconds{1800};
constexpr auto kNameRefresh=std::chrono::milliseconds{250};
constexpr auto kWeaponRefresh=std::chrono::milliseconds{125};
constexpr unsigned kSlowMetadataRefreshesPerFrame=4;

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
bool readValue(const LiveReader& reader,std::uint64_t base,std::uint64_t offset,T& value) noexcept {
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
    constexpr float scale=0.68f;
    const float available=(std::max)(120.0f,static_cast<float>(width)-40.0f);
    const std::size_t maxChars=(std::max)(std::size_t{12},
        static_cast<std::size_t>(available/(kGlyphWidth*scale)));
    auto text="ESP / "+status;
    if(text.size()>maxChars)text.resize(maxChars);
    const float panelWidth=(std::min)(static_cast<float>(text.size())*kGlyphWidth*scale+16.0f,
                                      (std::max)(120.0f,static_cast<float>(width)-24.0f));
    const float x=(std::max)(12.0f,static_cast<float>(width)-panelWidth-12.0f);
    rect(draw,x,42.0f,panelWidth,22.0f,kPanel);
    draw.push_back({DrawCommand::Kind::Text,x+8.0f,43.0f,0,0,kStatus,text,0,0,scale});
}
bool readInlineName(const LiveReader& mem,std::uint64_t controller,std::uint64_t offset,std::string& out) {
    std::uint64_t address=0;
    if(!game::checkedAdd(controller,offset,address))return false;
    std::array<char,128> raw{};
    if(!mem.read(address,std::as_writable_bytes(std::span<char>(raw))))return false;
    std::size_t length=0;
    while(length<raw.size()&&raw[length]!='\0')++length;
    if(length==0||length==raw.size())return false;
    std::string clean;
    clean.reserve((std::min)(length,std::size_t{24}));
    for(std::size_t i=0;i<length&&clean.size()<24;++i){
        const auto c=static_cast<unsigned char>(raw[i]);
        if(c>=32&&c<=126)clean.push_back(static_cast<char>(c));
        else if(c>=128)clean.push_back('?');
        else return false;
    }
    while(!clean.empty()&&clean.back()==' ')clean.pop_back();
    if(clean.empty())return false;
    out=std::move(clean);
    return true;
}
std::uint64_t micros(std::chrono::steady_clock::duration duration) noexcept {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(duration).count());
}
struct RawPlayerSnapshot {
    std::uint8_t team=0;
    std::int32_t health=0,armor=-1;
    std::uint16_t weaponDefinition=0;
    std::array<float,3> feet{};
    std::string_view name;
    std::string_view weapon;
};
struct ScreenPlayerSnapshot {
    std::uint8_t team=0;
    std::int32_t health=0,armor=-1;
    std::uint16_t weaponDefinition=0;
    float x=0,y=0,w=0,h=0;
    std::string_view name;
    std::string_view weapon;
};
}

Esp::Esp(const std::filesystem::path& path) noexcept {
    try {
        game::OffsetProfile profile;
        std::string error;
        if(!game::loadOffsets(path,profile,error)){
            init_.store(Init::InvalidProfile);
            return;
        }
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
        o_.controllingBot=get("CCSPlayerController.m_bControllingBot",field);
        o_.controllerAlive=get("CCSPlayerController.m_bPawnIsAlive",field);
        o_.originalController=get("CCSPlayerController.m_hOriginalControllerOfCurrentPawn",field);
        o_.scene=get("C_BaseEntity.m_pGameSceneNode",field);
        o_.origin=get("CGameSceneNode.m_vecAbsOrigin",field);
        o_.armor=get("C_CSPlayerPawn.m_ArmorValue",field);
        o_.playerName=get("CBasePlayerController.m_iszPlayerName",field);
        o_.weaponServices=get("C_BasePlayerPawn.m_pWeaponServices",field);
        o_.activeWeapon=get("CPlayer_WeaponServices.m_hActiveWeapon",field);
        o_.attributeManager=get("C_EconEntity.m_AttributeManager",field);
        o_.item=get("C_AttributeContainer.m_Item",field);
        o_.itemDefinition=get("C_EconItemView.m_iItemDefinitionIndex",field);
        if(o_.localPawn&&o_.localController&&o_.list&&o_.matrix&&o_.health&&
           o_.team&&o_.pawnHandle&&o_.controllingBot&&o_.controllerAlive&&
           o_.originalController&&o_.scene&&o_.origin)
            init_.store(Init::Idle);
    } catch (...) {}
}
Esp::~Esp() {initWorker_.request_stop();}
void Esp::initialize() noexcept {
    try {
        const auto installed=game::inspectInstalledGame(GetCurrentProcessId());
        const auto* client=installed.version.module("client.dll");
        const auto* engine=installed.version.module("engine2.dll");
        std::string compatibilityReason;
        if(!client||!engine||
           game::compareVersions(expectedVersion_,installed.version,compatibilityReason)!=game::Compatibility::Exact||
           !game::userAddress(client->base,static_cast<std::size_t>(client->imageSize))) {
            init_.store(Init::Rejected,std::memory_order_release);
            return;
        }
        moduleBase_=client->base;
        init_.store(Init::Ready,std::memory_order_release);
    } catch (...) {init_.store(Init::Rejected,std::memory_order_release);}
}

std::vector<DrawCommand> Esp::drawLive(std::uint32_t width,std::uint32_t height,
                                       const EspDisplayOptions& options) {
    LiveReader mem;
    std::vector<DrawCommand> draw;
    draw.reserve(160);
    const auto totalStart=std::chrono::steady_clock::now();

    if((options.armor&&!o_.armor)||(options.playerName&&!o_.playerName)||
       (options.weapon&&(!o_.weaponServices||!o_.activeWeapon||!o_.attributeManager||
                         !o_.item||!o_.itemDefinition))) {
        statusLabel(draw,width,"requested visual dependency missing from generated profile");
        return draw;
    }

    std::uint64_t directPawn=0,controller=0,list=0;
    const bool directReady=readValue(mem,moduleBase_,o_.localPawn,directPawn)&&pointerOkay(mem,directPawn);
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

    std::uint8_t controllingBot=0,controllerAlive=0;
    if(!readValue(mem,controller,o_.controllingBot,controllingBot)||
       !readValue(mem,controller,o_.controllerAlive,controllerAlive)||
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
        if(readValue(mem,controller,o_.originalController,originalHandle)&&
           validHandleIndex(handleToIndex(originalHandle))){
            const auto originalController=resolve(handleToIndex(originalHandle));
            if(originalController&&originalController!=controller){
                std::uint32_t originalBotHandle=0;
                if(readValue(mem,originalController,o_.pawnHandle,originalBotHandle)&&
                   validHandleIndex(handleToIndex(originalBotHandle))){
                    originalBotPawn=resolve(handleToIndex(originalBotHandle));
                    originalBotLinked=originalBotPawn!=0;
                }
            }
        }
    }
    const auto active=features::chooseControlledPawn(
        directReady?directPawn:0,controllerPawn,originalBotPawn,
        controllingBot,controllerAlive,originalBotLinked);
    if(!active.pawn){
        const char* reason=controllingBot==1 ?
            (originalBotLinked&&directReady?"bot pawn ownership mismatch":"bot takeover ownership unresolved") :
            controllerAlive==0?"dead / spectating (no controlled pawn)":
            !directReady?"local pawn not ready":"local pawn not linked in entity list";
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
       !std::all_of(matrix.begin(),matrix.end(),[](float v){return std::isfinite(v)&&std::abs(v)<1e6f;})){
        statusLabel(draw,width,"view matrix unavailable");return draw;
    }

    std::array<RawPlayerSnapshot,kScanSlots> raw{};
    std::size_t rawCount=0;
    unsigned controllers=0,pawns=0,enemies=0,origins=0,entitiesScanned=0,slowRefreshes=0;
    bool budgetHit=false;
    const auto scanStart=std::chrono::steady_clock::now();
    const auto now=scanStart;

    for(std::uint32_t slot=1;slot<=kScanSlots;++slot){
        ++entitiesScanned;
        // The budget is advisory for slow metadata only. Core player discovery
        // must still visit every bounded player slot or a valid later-slot
        // player can flicker/disappear from Box/Health/Armor.
        if(!budgetHit&&std::chrono::steady_clock::now()-scanStart>kReadBudget)
            budgetHit=true;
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
        if(!features::espPlayerIncluded(options.playerFilter,localTeam,team))continue;

        std::uint64_t scene=0;
        std::array<float,3> feet{};
        if(!readValue(mem,otherPawn,o_.scene,scene)||!pointerOkay(mem,scene)||
           !readValue(mem,scene,o_.origin,feet)||!plausibleOrigin(feet))continue;
        ++origins;

        auto& cached=cache_[slot];
        if(cached.controller!=otherController){
            cached.controller=otherController;
            cached.name.clear();
            cached.nameAt={};
        }
        if(cached.pawn!=otherPawn){
            cached.pawn=otherPawn;
            cached.weapon="UNKNOWN";
            cached.weaponDefinition=0;
            cached.weaponAt={};
        }

        std::int32_t armor=-1;
        if(options.armor){
            if(!readValue(mem,otherPawn,o_.armor,armor)||armor<0||armor>100)armor=-1;
        }

        const bool nameDue=options.playerName&&(cached.name.empty()||now-cached.nameAt>=kNameRefresh);
        if(nameDue&&!budgetHit&&slowRefreshes<kSlowMetadataRefreshesPerFrame){
            std::string candidate;
            if(readInlineName(mem,otherController,o_.playerName,candidate))cached.name=std::move(candidate);
            else if(cached.name.empty())cached.name="PLAYER";
            cached.nameAt=now;
            ++slowRefreshes;
        }

        const bool weaponDue=options.weapon&&
            (cached.weaponAt.time_since_epoch().count()==0||now-cached.weaponAt>=kWeaponRefresh);
        if(weaponDue&&!budgetHit&&slowRefreshes<kSlowMetadataRefreshesPerFrame){
            cached.weapon="UNKNOWN";
            cached.weaponDefinition=0;
            std::uint64_t services=0;
            if(readValue(mem,otherPawn,o_.weaponServices,services)&&pointerOkay(mem,services)){
                std::uint32_t weaponHandle=0;
                if(readValue(mem,services,o_.activeWeapon,weaponHandle)&&validHandleIndex(handleToIndex(weaponHandle))){
                    const auto weapon=resolve(handleToIndex(weaponHandle));
                    std::uint64_t attribute=0,item=0;
                    std::uint16_t definition=0;
                    if(weapon&&game::checkedAdd(weapon,o_.attributeManager,attribute)&&
                       game::checkedAdd(attribute,o_.item,item)&&
                       readValue(mem,item,o_.itemDefinition,definition)){
                        cached.weaponDefinition=definition;
                        cached.weapon=features::weaponName(definition);
                    }
                }
            }
            cached.weaponAt=now;
            ++slowRefreshes;
        }

        if(rawCount<raw.size()){
            auto& snap=raw[rawCount++];
            snap.team=team;snap.health=otherHp;snap.armor=armor;snap.feet=feet;
            if(options.playerName)snap.name=cached.name;
            if(options.weapon){
                snap.weaponDefinition=cached.weaponDefinition;
                snap.weapon=cached.weapon;
            }
        }
    }
    const auto scanEnd=std::chrono::steady_clock::now();

    std::array<ScreenPlayerSnapshot,kScanSlots> screen{};
    std::size_t screenCount=0;
    const auto projectStart=std::chrono::steady_clock::now();
    for(std::size_t i=0;i<rawCount;++i){
        const auto& source=raw[i];
        auto head=source.feet;
        head[2]+=72.0f;
        const auto bottom=projectWorld(matrix,source.feet,static_cast<int>(width),static_cast<int>(height));
        const auto top=projectWorld(matrix,head,static_cast<int>(width),static_cast<int>(height));
        if(!bottom||!top)continue;
        float h=static_cast<float>(bottom->y-top->y);
        if(!std::isfinite(h)||h<8||h>static_cast<float>(height)*2.5f)continue;
        float w=h*0.45f;
        float x=static_cast<float>((bottom->x+top->x)/2.0)-w*0.5f;
        float y=static_cast<float>(top->y);
        if(!features::clipEspBoxToViewport(x,y,w,h,width,height))continue;
        auto& target=screen[screenCount++];
        target.team=source.team;target.health=source.health;target.armor=source.armor;
        target.weaponDefinition=source.weaponDefinition;
        target.x=x;target.y=y;target.w=w;target.h=h;
        target.name=source.name;target.weapon=source.weapon;
    }
    const auto projectEnd=std::chrono::steady_clock::now();

    for(std::size_t i=0;i<screenCount;++i){
        const auto& p=screen[i];
        if(options.box)outline(draw,p.x,p.y,p.w,p.h,p.team==localTeam?kBoxBlue:kBoxRed);
        if(options.health)features::appendBarShape(draw,p.x,p.y,p.w,p.h,p.health,true);
        if(options.armor&&p.armor>=0)features::appendBarShape(draw,p.x,p.y,p.w,p.h,p.armor,false);
    }

    const auto textStart=std::chrono::steady_clock::now();
    for(std::size_t i=0;i<screenCount;++i){
        const auto& p=screen[i];
        if(options.playerName){
            const float nameScale=features::espNameScale(p.h);
            const float nameY=p.y-kGlyphHeight*nameScale-features::espLabelGap(p.h);
            features::appendCenteredLabel(
                draw,p.x+p.w*0.5f,nameY,p.name,width,height,nameScale);
        }
        if(options.weapon){
            features::appendWeaponPresentation(
                draw,p.x+p.w*0.5f,p.y+p.h,p.h,p.weaponDefinition,p.weapon,width,height);
        }
    }
    const auto textEnd=std::chrono::steady_clock::now();
    const auto totalEnd=std::chrono::steady_clock::now();

    const char* filterName=options.playerFilter==0?"ALL":
                           options.playerFilter==1?"ENEMY":
                           options.playerFilter==2?"TEAM":"INVALID";
    std::string status="ESP_SCAN_US="+std::to_string(micros(scanEnd-scanStart))+
        " ESP_PROJECT_US="+std::to_string(micros(projectEnd-projectStart))+
        " ESP_TEXT_US="+std::to_string(micros(textEnd-textStart))+
        " ESP_TOTAL_US="+std::to_string(micros(totalEnd-totalStart))+
        " ENTITIES_SCANNED="+std::to_string(entitiesScanned)+
        " CTRL="+std::to_string(controllers)+
        " PAWNS="+std::to_string(pawns)+
        " ENEMIES="+std::to_string(enemies)+
        " ORIGINS="+std::to_string(origins)+
        " RAW="+std::to_string(rawCount)+
        " VISIBLE="+std::to_string(screenCount)+
        " FILTER="+filterName+
        " SLOW_REFRESHES="+std::to_string(slowRefreshes)+
        " BUDGET_HIT="+std::string(budgetHit?"1":"0");
    if(active.mode==features::ControlledPawnMode::BotTakeover)status+=" MODE=BOT";
    statusLabel(draw,width,status);
    return draw;
}

std::vector<DrawCommand> Esp::draw(std::uint32_t width,std::uint32_t height,
                                   const EspDisplayOptions& options) noexcept {
    try {
        if(!options.any())return {};
        if(width<320||height<240||width>16384||height>16384)return {};
        auto state=init_.load(std::memory_order_acquire);
        if(state==Init::Idle){
            init_.store(Init::Starting,std::memory_order_release);
            try {initWorker_=std::jthread([this](std::stop_token){initialize();});}
            catch (...) {init_.store(Init::Rejected,std::memory_order_release);}
            state=init_.load(std::memory_order_acquire);
        }
        if(state==Init::Ready)return drawLive(width,height,options);
        std::vector<DrawCommand> out;
        statusLabel(out,width,
                    state==Init::InvalidProfile?"offset profile rejected":
                    state==Init::NoOffsets?"missing core offset definitions":
                    state==Init::Rejected?"generated profile does not match installed CS2 - ESP disabled":
                    "verifying CS2 build (no entity reads yet)");
        return out;
    } catch (...) {return {};}
}

} // namespace flux
