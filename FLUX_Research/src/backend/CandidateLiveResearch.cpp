#include "CandidateLiveResearch.h"
#include "src/game/ProbeAimDiagnostics.h"
#include "src/game/ResearchFieldCatalog.h"
#include "src/game/BoneResearchMath.h"
#include "src/game/GameContext.h"
#include "process/ProcessObserver.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace launcher {
namespace {
using json=nlohmann::json;
json readJson(const std::filesystem::path& p) {
    std::ifstream in(p,std::ios::binary);
    if(!in)return json::object();
    try {json j;in>>j;return j;} catch(...){return json::object();}
}
std::optional<std::uint64_t> findField(const json& schema,std::string_view scope,
                                        std::string_view key) {
    if(!schema.is_object()||!schema.contains("client.dll"))return {};
    const auto& root=schema["client.dll"];
    if(!root.is_object()||!root.contains("classes"))return {};
    const auto& classes=root["classes"];
    if(!classes.is_object()||!classes.contains(std::string(scope)))return {};
    const auto& klass=classes[std::string(scope)];
    if(!klass.is_object()||!klass.contains("fields"))return {};
    const auto& fields=klass["fields"];
    if(!fields.is_object()||!fields.contains(std::string(key)))return {};
    const auto& raw=fields[std::string(key)];
    if(!raw.is_number_integer())return {};
    auto off=raw.get<std::int64_t>();
    if(off<0||off>0x20000)return {};
    return static_cast<std::uint64_t>(off);
}
std::optional<std::uint64_t> findGlobal(const json& offsets,std::string_view name,
                                         std::uint64_t imageSize,std::size_t bytes) {
    if(!offsets.is_object()||!offsets.contains("client.dll"))return {};
    const auto& client=offsets["client.dll"];
    if(!client.is_object()||!client.contains(std::string(name)))return {};
    const auto& value=client[std::string(name)];
    if(!value.is_number_integer())return {};
    auto off=value.get<std::int64_t>();
    if(off<0||static_cast<std::uint64_t>(off)>=imageSize||
       imageSize-static_cast<std::uint64_t>(off)<bytes)return {};
    return static_cast<std::uint64_t>(off);
}
template<class T> bool boundedRead(flux::game::WindowsReadOnlyMemory& memory,
                                   std::uint64_t base,std::uint64_t off,T& value) {
    std::uint64_t addr=0;
    if(!flux::game::checkedAdd(base,off,addr)||
       !flux::game::userAddress(addr,sizeof(T))||!memory.readable(addr,sizeof(T)))return false;
    return memory.read(addr,std::as_writable_bytes(std::span(&value,1)));
}
bool plausible(const std::array<float,3>& xyz,float maxAbs) {
    return std::all_of(xyz.begin(),xyz.end(),[maxAbs](float v){return std::isfinite(v)&&std::abs(v)<maxAbs;});
}
// Hypothesis search is bounded to 49 pointer-sized slots in the embedded
// model state. We do NOT scan arbitrary process ranges or guess bone names.
json findBonePointerHypotheses(flux::game::WindowsReadOnlyMemory& memory,
                              std::uint64_t modelState,
                              const std::array<float,3>& pawnOrigin) {
    using namespace flux::game::research;
    json candidates=json::array();
    std::size_t tested=0,pointerReadable=0;
    for(std::uint64_t slot=0;slot<=kBonePointerScanMaxOffset;
        slot+=kBonePointerScanStep){
        ++tested;
        std::uint64_t pointer=0;
        if(!boundedRead(memory,modelState,slot,pointer)||
           !flux::game::userAddress(pointer,8*32)||!memory.readable(pointer,8*32))continue;
        ++pointerReadable;
        for(const auto stride:kBoneTransformStrideHypotheses){
            std::array<std::array<float,3>,8> positions{};
            bool allRead=true;
            for(std::uint64_t index=0;index<positions.size();++index){
                if(!boundedRead(memory,pointer,index*stride+
                   kBoneTransformTranslationOffsetHypothesis,positions[index])){
                    allRead=false;break;
                }
            }
            if(!allRead)continue;
            const auto score=scoreBoneTranslations(positions,pawnOrigin);
            if(!score.plausible)continue;
            json preview=json::array();
            // Capture up to 16 transforms for later visualization, not an aim target.
            for(std::uint64_t index=0;index<kBoneTransformPreviewLimit;++index){
                std::array<float,3> point{};
                if(!boundedRead(memory,pointer,index*stride+
                    kBoneTransformTranslationOffsetHypothesis,point) || !plausible(point,100000.f))break;
                preview.push_back({{"index_candidate",index},{"translation",point}});
            }
            candidates.push_back({{"pointer_field_offset_candidate",slot},
                {"transform_stride_candidate",stride},
                {"translation_offset_candidate",kBoneTransformTranslationOffsetHypothesis},
                {"plausible_transform_count",score.finite},
                {"distinct_transform_count",score.distinct},
                {"near_world_origin_count",score.nearWorldOrigin},
                {"near_local_origin_count",score.nearLocalOrigin},
                {"translations",preview},{"verified",false},
                {"coordinate_space","unknown"},{"bone_names","unknown"}});
            if(candidates.size()>=3)break; // Strict result budget.
        }
        if(candidates.size()>=3)break;
    }
    return json{{"status",candidates.empty()?"no_plausible_pointer_found":"unverified_pointer_hypotheses"},
        {"search_type","bounded_model_state_pointer_slots"},
        {"pointer_slots_tested",tested},{"readable_pointer_slots",pointerReadable},
        {"schema_bone_array_field_required",false},
        {"automatic_offset_promotion",false},
        {"candidates",std::move(candidates)}};
}
}
CandidateLiveSummary captureCandidateResearch(DWORD pid,
    const flux::game::InstalledGame& installed,const std::filesystem::path& directory,
    Cancellation& cancel,flux::win::Logger& log,bool interactiveProbe) {
    CandidateLiveSummary summary;
    const auto* module=installed.version.module("client.dll");
    if(!module||!module->base||!module->imageSize){summary.status="module_not_available";return summary;}
    const auto offsets=readJson(directory/L"offsets.json");
    const auto schema=readJson(directory/L"client_dll.json");
    summary.jsonl=directory/(L"candidate-live-"+std::to_wstring(pid)+L"-"+
                             std::to_wstring(GetTickCount64())+L".jsonl");
    std::ofstream output(summary.jsonl,std::ios::binary|std::ios::trunc);
    if(!output){summary.status="report_open_failed";return summary;}
    flux::game::WindowsReadOnlyMemory memory(pid);
    const auto pawnGlobal=findGlobal(offsets,"dwLocalPlayerPawn",module->imageSize,8);
    const auto controllerGlobal=findGlobal(offsets,"dwLocalPlayerController",module->imageSize,8);
    const auto entityGlobal=findGlobal(offsets,"dwEntityList",module->imageSize,8);
    const auto anglesGlobal=findGlobal(offsets,"dwViewAngles",module->imageSize,12);
    const auto matrixGlobal=findGlobal(offsets,"dwViewMatrix",module->imageSize,64);
    const auto health=findField(schema,"C_BaseEntity","m_iHealth");
    const auto teamField=findField(schema,"C_BaseEntity","m_iTeamNum");
    const auto sceneField=findField(schema,"C_BaseEntity","m_pGameSceneNode");
    const auto originField=findField(schema,"CGameSceneNode","m_vecAbsOrigin");
    const auto flagsField=findField(schema,"C_BaseEntity","m_fFlags");
    const auto moveServices=findField(schema,"C_BasePlayerPawn","m_pMovementServices");
    const auto forwardField=findField(schema,"CPlayer_MovementServices","m_flForwardMove");
    const auto boneModelState=findField(schema,"CSkeletonInstance","m_modelState");
    const auto boneArrayField=findField(schema,"CModelState","bone_array");
    const auto pawnHandleField=findField(schema,"CCSPlayerController","m_hPlayerPawn");
    const auto velocityField=findField(schema,"C_BaseEntity","m_vecVelocity");
    const auto lifeField=findField(schema,"C_BaseEntity","m_lifeState");
    const auto groundLastField=findField(schema,"C_CSPlayerPawn","m_bOnGroundLastTick");
    const auto duckField=findField(schema,"CCSPlayer_MovementServices","m_flDuckAmount");
    const auto duckedField=findField(schema,"CCSPlayer_MovementServices","m_bDucked");
    const auto observerServicesField=findField(schema,"C_BasePlayerPawn","m_pObserverServices");
    const auto observerModeField=findField(schema,"CPlayer_ObserverServices","m_iObserverMode");
    const auto originalControllerField=findField(schema,"C_CSPlayerPawnBase","m_hOriginalController");
    const auto eyeAnglesField=findField(schema,"C_CSPlayerPawn","m_angEyeAngles");
    const auto isScopedField=findField(schema,"C_CSPlayerPawn","m_bIsScoped");
    const auto weaponServicesField=findField(schema,"C_BasePlayerPawn","m_pWeaponServices");
    const auto activeWeaponField=findField(schema,"CPlayer_WeaponServices","m_hActiveWeapon");
    output<<json{{"type","session"},{"flux_version","0.2.59.2"},
        {"steam_build_id",installed.version.steamBuildId},
        {"client_sha256",module->sha256},{"read_only",true},
        {"offsets_auto_enabled",false},{"evidence","UNVERIFIED unique signature and schema candidates"},
        {"bone_array_field",boneArrayField?json(*boneArrayField):json(nullptr)},
        {"sample_count_limit",interactiveProbe?json(nullptr):json(6)},
        {"mode",interactiveProbe?"interactive_until_stopped":"quick_diagnosis"},
        {"sample_interval_ms",500},
        {"target_coordinates","pawn origin plus 72 units, NOT a bone"},
        {"research_catalog_version","v1-99-targets"},
        {"bone_pointer_search","model-state bounded pointer hypotheses every ten seconds"}}.dump()<<'\n';
    auto readGlobal=[&](std::optional<std::uint64_t> rva,auto& value)->bool {
        return rva && boundedRead(memory,module->base,*rva,value);
    };
    auto readField=[&](std::uint64_t instance,std::optional<std::uint64_t> field,
                        auto& value)->bool {
        return instance && field && boundedRead(memory,instance,*field,value);
    };
    if(!pawnGlobal){
        summary.status="local_pawn_signature_missing";
        output<<json{{"type","summary"},{"samples",0},
            {"status",summary.status},{"no_gameplay_writes",true}}.dump()<<'\n';
        return summary;
    }
    if(interactiveProbe) {
        status(log,"[+] Scan ready. Join a private game; sampling continues until you click Stop.",Tone::Success);
        status(log,"[i] Move, jump, crouch and test bot takeover. Stop from FLUX Research when finished.",Tone::Muted);
    } else status(log,"[i] Capturing six quick read-only candidate snapshots...",Tone::Muted);
    bool sawPawn=false,gameExited=false,waitFailed=false;
    for(std::uint64_t tick=0;!cancel.requested() && (interactiveProbe || tick<6);++tick) {
        // Probe has no sample-count or time cutoff. Check CS2 every ten
        // seconds so a closed game releases the scanner without user input.
        if(interactiveProbe && tick>0 && tick%20==0) {
            const auto processes=observeCs2();
            if(std::none_of(processes.begin(),processes.end(),
                [pid](const auto& process){return process.pid==pid;})) {
                gameExited=true;
                status(log,"[i] CS2 exited; finalizing capture.",Tone::Warning);
                break;
            }
            status(log,"[i] Scan & Probe active: "+std::to_string(summary.samples)+
                " samples, "+std::to_string(summary.pawnSamples)+
                " pawn reads, "+std::to_string(summary.groundSamples)+
                " ground reads. Click Stop when finished.",Tone::Muted);
        }
        json sample={{"type","candidate_sample"},{"sample",tick+1},
            {"pawn",nullptr},{"health",nullptr},{"team",nullptr},
            {"origin",nullptr},{"flags",nullptr},{"on_ground_bit0",nullptr},
            {"velocity",nullptr},{"movement_services",nullptr},
            {"forward_move",nullptr},{"view_angles",nullptr},
            {"matrix_candidate_finite",false},{"local_controller",nullptr},
            {"controller_pawn_handle",nullptr},{"skeleton_model_state_readable",false},
            {"skeleton_bone_array","schema_field_missing_bounded_hypothesis_search_available"},
            {"bone_pointer_search",nullptr},{"life_state",nullptr},
            {"on_ground_last_tick",nullptr},{"duck_amount",nullptr},{"ducked",nullptr},
            {"observer_mode",nullptr},{"original_controller_handle",nullptr},
            {"eye_angles",nullptr},{"is_scoped",nullptr},{"active_weapon_handle",nullptr},
            {"target_geometry",nullptr},{"evidence","UNVERIFIED candidate, read-only"}};
        std::uint64_t pawn=0,controller=0,list=0;
        const bool gotPawn=readGlobal(pawnGlobal,pawn)&&flux::game::userAddress(pawn,8)&&memory.readable(pawn,8);
        if(gotPawn){
            ++summary.pawnSamples;
            if(interactiveProbe && !sawPawn){
                sawPawn=true;
                status(log,"[+] Live pawn detected. Keep playing; click Stop when you have enough evidence.",Tone::Success);
            }
            sample["pawn"]=hexValue(pawn);
            std::uint8_t life=0;
            if(readField(pawn,lifeField,life) && life<=3)sample["life_state"]=life;
            std::uint8_t lastGround=0;
            if(readField(pawn,groundLastField,lastGround) && lastGround<=1)
                sample["on_ground_last_tick"]=(lastGround!=0);
            std::uint8_t scoped=0;
            if(readField(pawn,isScopedField,scoped) && scoped<=1)
                sample["is_scoped"]=(scoped!=0);
            std::uint32_t originalController=0;
            if(readField(pawn,originalControllerField,originalController))
                sample["original_controller_handle"]=hexValue(originalController);
            std::array<float,3> eyeAngles{};
            if(readField(pawn,eyeAnglesField,eyeAngles)&&plausible(eyeAngles,1000.f))
                sample["eye_angles"]=eyeAngles;
            std::uint64_t observer=0;
            if(readField(pawn,observerServicesField,observer) &&
               flux::game::userAddress(observer,8)){
                std::int32_t mode=0;
                if(readField(observer,observerModeField,mode)&&mode>=0&&mode<=16)
                    sample["observer_mode"]=mode;
            }
            std::uint64_t weaponServices=0;
            if(readField(pawn,weaponServicesField,weaponServices) &&
               flux::game::userAddress(weaponServices,8)){
                std::uint32_t weaponHandle=0;
                if(readField(weaponServices,activeWeaponField,weaponHandle))
                    sample["active_weapon_handle"]=hexValue(weaponHandle);
            }
            std::int32_t hp=0;
            if(readField(pawn,health,hp)&&hp>=0&&hp<=1000)sample["health"]=hp;
            std::uint8_t team=0;
            if(readField(pawn,teamField,team)&&team>=2&&team<=3)sample["team"]=team;
            std::uint32_t flags=0;
            if(readField(pawn,flagsField,flags)){
                sample["flags"]=hexValue(flags);
                sample["on_ground_bit0"]=(flags&1u)!=0;
                ++summary.groundSamples;
            }
            std::array<float,3> velocity{};
            if(readField(pawn,velocityField,velocity)&&plausible(velocity,10000))sample["velocity"]=velocity;
            std::uint64_t services=0;
            if(readField(pawn,moveServices,services)&&flux::game::userAddress(services,8)){
                sample["movement_services"]=hexValue(services);
                float forward=0;
                if(readField(services,forwardField,forward)&&std::isfinite(forward)&&
                    std::abs(forward)<10000.f)sample["forward_move"]=forward;
                float duckAmount=0;
                if(readField(services,duckField,duckAmount)&&
                   std::isfinite(duckAmount)&&duckAmount>=0.f&&duckAmount<=1.f)
                    sample["duck_amount"]=duckAmount;
                std::uint8_t ducked=0;
                if(readField(services,duckedField,ducked) && ducked<=1)
                    sample["ducked"]=(ducked!=0);
            }
            std::uint64_t scene=0;
            std::array<float,3> xyz{};
            if(readField(pawn,sceneField,scene)&&flux::game::userAddress(scene,8)) {
                if(readField(scene,originField,xyz)&&plausible(xyz,100000.f))sample["origin"]=xyz;
                if(boneModelState) {
                    std::uint64_t modelState=0;
                    if(flux::game::checkedAdd(scene,*boneModelState,modelState)&&
                        flux::game::userAddress(modelState,32)&&memory.readable(modelState,32)) {
                        sample["skeleton_model_state_readable"]=true;
                        // This search is deliberately sparse: 0.5s sampling,
                        // but a maximum of one bounded skeleton search every 10s.
                        if((tick % flux::game::research::kBonePointerScanPeriodSamples)==0 &&
                           sample["origin"].is_array()) {
                            auto hypotheses=findBonePointerHypotheses(memory,modelState,xyz);
                            ++summary.boneSearchSnapshots;
                            summary.bonePointerCandidates+=hypotheses["candidates"].size();
                            sample["bone_pointer_search"]=std::move(hypotheses);
                        }
                        if(boneArrayField){
                            std::uint64_t ptr=0;
                            if(readField(modelState,boneArrayField,ptr)&&
                                flux::game::userAddress(ptr,32)&&memory.readable(ptr,32)){
                                json probes=json::array();
                                for(std::uint64_t i=0;i<24;++i){
                                    std::array<float,3> position{};
                                    if(boundedRead(memory,ptr,i*32+16,position)&&plausible(position,100000.f))
                                        probes.push_back({{"index_candidate",i},{"position",position}});
                                }
                                sample["skeleton_bone_array"]={{"status","unverified_transform_hypotheses"},
                                    {"stride_candidate",32},{"translation_offset_candidate",16},
                                    {"transforms",probes},{"bone_names_verified",false}};
                                summary.skeletonCandidates+=probes.size();
                            } else sample["skeleton_bone_array"]="candidate_pointer_unreadable";
                        }
                    }
                }
            }
        }
        if(readGlobal(controllerGlobal,controller)&&flux::game::userAddress(controller,8)) {
            sample["local_controller"]=hexValue(controller);
            std::uint32_t handle=0;
            if(readField(controller,pawnHandleField,handle))sample["controller_pawn_handle"]=hexValue(handle);
        }
        std::array<float,3> angles{};
        if(readGlobal(anglesGlobal,angles)&&plausible(angles,10000.f))sample["view_angles"]=angles;
        std::array<float,16> matrix{};
        if(readGlobal(matrixGlobal,matrix)&&
           std::all_of(matrix.begin(),matrix.end(),[](float x){return std::isfinite(x)&&std::abs(x)<1e6f;}))
            sample["matrix_candidate_finite"]=true;
        // At most 64 controller slots; all layout assumptions are explicitly
        // marked as hypotheses. Never drive the mouse or game view from this.
        const bool hasLocal=sample["origin"].is_array()&&sample["team"].is_number_unsigned()&&
            sample["view_angles"].is_array();
        if(hasLocal && pawnHandleField && sceneField && originField && health && teamField &&
           readGlobal(entityGlobal,list) && flux::game::userAddress(list,8)) {
            const auto ourTeam=sample["team"].get<unsigned>();
            const auto ourOrigin=sample["origin"].get<std::array<float,3>>();
            const auto view=sample["view_angles"].get<std::array<float,3>>();
            json best=nullptr;double bestAngle=360.0;
            auto resolve=[&](std::uint32_t idx)->std::uint64_t {
                if(!idx||idx>32767)return 0;
                std::uint64_t chunk=0,entry=0;
                if(!boundedRead(memory,list,0x10+8ull*(idx>>9),chunk)||
                   !flux::game::userAddress(chunk,8)||
                   !boundedRead(memory,chunk,0x70ull*(idx&511u),entry)||
                   !flux::game::userAddress(entry,8))return 0;
                return entry;
            };
            for(std::uint32_t slot=1;slot<=64;++slot) {
                const auto candidateController=resolve(slot);
                if(!candidateController)continue;
                std::uint32_t handle=0;
                if(!readField(candidateController,pawnHandleField,handle))continue;
                const auto other=resolve(handle&0x7fffu);
                if(!other||other==pawn)continue;
                std::int32_t hp=0;std::uint8_t team=0;
                if(!readField(other,health,hp)||hp<=0||hp>100||
                   !readField(other,teamField,team)||team<2||team>3||team==ourTeam)continue;
                std::uint64_t scene=0;std::array<float,3> origin{};
                if(!readField(other,sceneField,scene)||!flux::game::userAddress(scene,8)||
                   !readField(scene,originField,origin)||!plausible(origin,100000.f))continue;
                origin[2]+=72.0f; // intentionally NOT a bone
                const auto geometry=flux::game::research::probeAimGeometry(ourOrigin,origin,view);
                if(!geometry||geometry->angularErrorDegrees>=bestAngle)continue;
                bestAngle=geometry->angularErrorDegrees;
                best={{"controller_slot",slot},{"angular_error_deg",bestAngle},
                    {"fov_5deg_candidate",geometry->withinDiagnosticFov},
                    {"target_is_estimated_not_bone",true}};
            }
            if(!best.is_null()){sample["target_geometry"]=best;++summary.geometrySamples;}
        }
        output<<sample.dump()<<'\n';
        ++summary.samples;
        // Flush throughout long interactive play, not only on Stop.
        if(interactiveProbe && tick%4==0)output.flush();
        if((interactiveProbe || tick<5) && WaitForSingleObject(cancel.handle(),500)==WAIT_FAILED) {
            waitFailed=true;
            status(log,"[!] Cancellation wait failed; retaining the report.",Tone::Warning);
            break;
        }
    }
    summary.status=waitFailed?"wait_failed":gameExited?"game_exited":
        cancel.requested()?"stopped_by_user":"quick_candidate_samples_captured";
    output<<json{{"type","summary"},{"status",summary.status},
        {"samples",summary.samples},{"pawn_samples",summary.pawnSamples},
        {"ground_samples",summary.groundSamples},{"target_geometry_samples",summary.geometrySamples},
        {"skeleton_transform_hypotheses",summary.skeletonCandidates},
        {"bone_pointer_hypotheses",summary.bonePointerCandidates},
        {"bone_search_snapshots",summary.boneSearchSnapshots},
        {"gameplay_changes",false},{"verified_offsets",0}}.dump()<<'\n';
    output.flush();
    if(!output)summary.status="report_write_failed";
    if(interactiveProbe) status(log,"[i] Probe finalized: "+std::to_string(summary.samples)+
        " samples, "+std::to_string(summary.pawnSamples)+
        " pawn reads, "+std::to_string(summary.groundSamples)+
        " ground reads; status="+summary.status,Tone::Muted);
    return summary;
}
} // namespace launcher
