// v0.2.16: retained read-only observations. This translation unit does not use the
// normal DLL loader and never writes to the observed process.
#include "Cs2Development.h"
#include "AutoDiscovery.h"
#include "ResearchCandidateReport.h"
#include "process/ProcessObserver.h"
#include "src/game/WindowsGameContext.h"
#include "src/game/OffsetManager.h"
#include "src/game/ProbeEvents.h"
#include "src/game/EntityProjection.h"
#include "src/game/EntityProbeDiagnostics.h"
#include "src/game/ProbeBuildGate.h"
#include "src/game/ProbeAimDiagnostics.h"
#include "Flux_DLL/src/features/esp/EspControlledPawn.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <optional>
#include <utility>
#include <span>
#include <sstream>
#include <string_view>

namespace launcher {
namespace {
using flux::win::UniqueHandle;
struct Vector3 { float x=0,y=0,z=0; };
std::string utcStamp() {
    SYSTEMTIME t{}; GetSystemTime(&t);
    std::ostringstream out;
    out<<std::setfill('0')<<std::setw(4)<<t.wYear<<'-'<<std::setw(2)<<t.wMonth<<'-'
       <<std::setw(2)<<t.wDay<<'T'<<std::setw(2)<<t.wHour<<':'<<std::setw(2)<<t.wMinute
       <<':'<<std::setw(2)<<t.wSecond<<'.'<<std::setw(3)<<t.wMilliseconds<<'Z';
    return out.str();
}
bool plausible(const Vector3& v,float maxAbs) {
    return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&
        std::abs(v.x)<maxAbs&&std::abs(v.y)<maxAbs&&std::abs(v.z)<maxAbs;
}
}
int probeCs2(flux::win::Logger& log,Cancellation& cancel,bool interactiveProbe) {
    using namespace flux::game;
    status(log,"[i] Read-only offset probe. Join a private -insecure practice session; Q/Esc exits.",Tone::Muted);
    DWORD pid=0;
    while (!cancel.requested()) {
        const auto processes=observeCs2();
        if (processes.size()>1) throw std::runtime_error("multiple cs2.exe processes; close extra game sessions");
        if (processes.size()==1 && processes.front().visibleWindow) {pid=processes.front().pid;break;}
        if (WaitForSingleObject(cancel.handle(),250)==WAIT_FAILED)
            throw std::runtime_error(flux::win::win32Error("probe wait for game",GetLastError()));
    }
    if (cancel.requested()) return 0;
    // The visible window may appear before client.dll and the Steam metadata
    // have settled. Wait for readiness rather than failing the first snapshot.
    InstalledGame installed{};
    bool ready=false;
    const std::uint64_t readyBegin=GetTickCount64();
    status(log,"[i] Waiting for client.dll, engine2.dll and build metadata to finish loading...",Tone::Muted);
    while (!cancel.requested() && GetTickCount64()-readyBegin<90000ULL) {
        const auto games=observeCs2();
        if (std::none_of(games.begin(),games.end(),[pid](const auto& item){return item.pid==pid;}))
            {status(log,"[i] CS2 exited before probe readiness.",Tone::Warning);return 0;}
        try {
            auto snapshot=inspectInstalledGame(pid);
            const auto* candidateModule=snapshot.version.module("client.dll");
            const auto* candidateEngine=snapshot.version.module("engine2.dll");
            if (!snapshot.version.steamBuildId.empty() && candidateModule &&
                candidateModule->base && candidateModule->imageSize && !candidateModule->sha256.empty() &&
                candidateEngine && candidateEngine->base && candidateEngine->imageSize &&
                !candidateEngine->sha256.empty()) {
                installed=std::move(snapshot);ready=true;break;
            }
        } catch (const std::exception&) {
            // Transient process/module snapshots may fail while CS2 loads.
            // A bounded retry never grants offset compatibility.
        }
        if (WaitForSingleObject(cancel.handle(),750)==WAIT_FAILED)
            throw std::runtime_error(flux::win::win32Error("probe readiness wait",GetLastError()));
    }
    if (cancel.requested()) return 0;
    if (!ready) {status(log,"[!] CS2 did not become probe-ready within 90 seconds.",Tone::Error);return 3;}
    status(log,"[i] Steam build: "+installed.version.steamBuildId,Tone::Muted);
    const auto* module=installed.version.module("client.dll");
    const auto* engineModule=installed.version.module("engine2.dll");
    // v0.2.55: A CS2 update MUST still produce a useful fingerprint report.
    // Create the JSONL before any build gate; the mismatch path performs ZERO
    // offset-based reads or target memory scans.
    const auto reportDir=flux::win::moduleDirectory()/L"reports";
    std::filesystem::create_directories(reportDir);
    const std::string fileName="probe-"+std::to_string(pid)+"-"+std::to_string(GetTickCount64())+".jsonl";
    const auto reportPath=reportDir/fileName;
    std::ofstream out(reportPath,std::ios::binary|std::ios::trunc);
    if (!out) throw std::runtime_error("unable to create read-only probe JSONL report");
    const auto profilePath=flux::win::moduleDirectory()/L"offsets.json";
    OffsetProfile profile;std::string why;
    const bool profileLoaded=loadOffsets(profilePath,profile,why);
    const bool fingerprintsMatch=module && engineModule &&
        research::probeFingerprintMatches(installed.version.steamBuildId,
            module->sha256,engineModule->sha256);
    std::string profileCompatibilityReason;
    const bool profileMatches=profileLoaded &&
        profile.profileId==research::kProbeProfileId &&
        compareVersions(profile.expectedVersion,installed.version,profileCompatibilityReason)==Compatibility::Exact;
    const bool offsetReadsAllowed=fingerprintsMatch && profileMatches;
    nlohmann::json moduleInventory=nlohmann::json::array();
    for(const auto& m:installed.version.modules)
        moduleInventory.push_back({{"name",m.name},{"sha256",m.sha256},
            {"image_size",m.imageSize},{"pe_timestamp",m.peTimestamp},
            {"module_base",m.base? nlohmann::json(hexValue(m.base)):nlohmann::json(nullptr)}});
    nlohmann::json featureOffsetInventory=nlohmann::json::array();
    constexpr std::array<const char*,11> researchFields{{
        "dwLocalPlayerPawn","dwLocalPlayerController","dwViewAngles","dwViewMatrix",
        "dwEntityList","C_BaseEntity.m_fFlags","C_BaseEntity.m_vecVelocity",
        "C_BaseEntity.m_pGameSceneNode","CSkeletonInstance.m_modelState",
        "CModelState.bone_array","C_BasePlayerPawn.m_pMovementServices"}};
    for(const char* key:researchFields) {
        const OffsetDefinition* found=nullptr;
        if(profileLoaded)for(const auto& definition:profile.offsets)
            if(definition.name==key){found=&definition;break;}
        featureOffsetInventory.push_back({{"name",key},
            {"value",found&&found->value?nlohmann::json(hexValue(*found->value)):nlohmann::json(nullptr)},
            {"profile_status",found?nlohmann::json(found->claimedStatus):nlohmann::json("not_in_profile")}});
    }
    nlohmann::json session={{"type","session"},{"flux_version","0.2.58"},
        {"schema","probe-v0.2.56"},{"utc",utcStamp()},
        {"steam_build_id",installed.version.steamBuildId},
        {"client_sha256",module?nlohmann::json(module->sha256):nlohmann::json(nullptr)},
        {"engine2_sha256",engineModule?nlohmann::json(engineModule->sha256):nlohmann::json(nullptr)},
        {"module_inventory",moduleInventory},
        {"offset_profile_id",profileLoaded?nlohmann::json(profile.profileId):nlohmann::json(nullptr)},
        {"offset_profile_error",profileLoaded?nlohmann::json(nullptr):nlohmann::json(why)},
        {"offset_profile_steam_build_id",profileLoaded?nlohmann::json(profile.expectedVersion.steamBuildId):nlohmann::json(nullptr)},
        {"research_offset_inventory",featureOffsetInventory},
        {"baseline_fingerprint",{{"steam_build_id",std::string(research::kProbeSteamBuild)},
            {"client_sha256",std::string(research::kProbeClientSha256)},
            {"engine2_sha256",std::string(research::kProbeEngineSha256)}}},
        {"read_only",true},{"offset_reads_allowed",offsetReadsAllowed},
        {"sample_period_ms",1000},{"local_link_diagnostics_schema","local-link-v1"},
        {"evidence_status","research_only_not_runtime_verified"}};
    session["research_candidate_profile"]=reportResearchCandidate(flux::win::moduleDirectory(),installed.version,log);
    out<<session.dump()<<'\n';
    if(!out)throw std::runtime_error("probe session JSONL write failed");
    // Scan & Probe remains a single continuous interactive workflow even
    // after the update profile is installed. Reuse the integrated candidate
    // scan and write the consolidated recovery.json while keeping reads
    // separate from in-game ESP/Bunny Hop behavior.
    if (offsetReadsAllowed && interactiveProbe) {
        status(log,"[i] Current CS2 fingerprint and local research profile match; collecting continuous read-only gameplay evidence.",Tone::Muted);
        const auto discovery=autoDiscoverCandidateData(pid,installed,&profile,log,cancel,true);
        out<<nlohmann::json{{"type","auto_discovery"},
            {"status",discovery.status},{"cached",discovery.reused},
            {"candidate_count",discovery.offsetCandidateCount},
            {"report",discovery.summaryPath.empty()?nlohmann::json(nullptr):
                nlohmann::json(flux::win::utf8(discovery.summaryPath.wstring()))},
            {"gameplay_offsets_updated",false}}.dump()<<'\n';
        out<<nlohmann::json{{"type","summary"},
            {"compatibility","fingerprints_match_research_profile"},
            {"candidate_research_status",discovery.status},
            {"note","Gameplay research is in recovery.json, not a runtime feature verification"}}.dump()<<'\n';
        out.flush();
        if(!out)throw std::runtime_error("continuous probe summary write failed");
        return cancel.requested()?0:discovery.candidatesWritten?0:4;
    }
    if(!offsetReadsAllowed) {
        const std::string reason=!module||!engineModule?"module_inventory_missing":
            !fingerprintsMatch?"cs2_build_or_dll_fingerprint_changed":
            !profileLoaded?"offset_profile_unavailable":"offset_profile_mismatch";
        status(log,"[!] Active legacy profile blocked: "+reason+"; installed="+
            installed.version.steamBuildId+" expected="+std::string(research::kProbeSteamBuild)+
            ". Separate candidate metadata does not authorize runtime reads.",Tone::Warning);
        const nlohmann::json incompatible={{"type","compatibility"},{"utc",utcStamp()},
            {"status","stale_profile_blocked_candidate_research_only"},{"reason",reason},
            {"new_fingerprint_captured",true},
            {"esp_probe","native_candidate_discovery_and_bounded_read_only_sampling"},
            {"bhop_probe","candidate_ground_flags_and_movement_services"},
            {"skeleton_probe","candidate_model_state_and_bounded_transform_hypotheses"},
            {"view_angle_probe","candidate_view_angles"},
            {"dry_run_target_geometry","candidate_enemy_origin_based_angular_diagnostics"},
            {"next_step","Integrated native candidate discovery runs automatically; review recovery.json, then validate offsets before gameplay"}};
        out<<incompatible.dump()<<'\n';
        // v0.2.56: the version mismatch is the *trigger* for a native scan.
        // Stale installed offsets stay blocked. Newly discovered candidates may
        // be sampled in isolated read-only research but never drive gameplay.
        const auto discovery=autoDiscoverCandidateData(pid,installed,profileLoaded?&profile:nullptr,log,cancel,interactiveProbe);
        out<<nlohmann::json{{"type","auto_discovery"},{"utc",utcStamp()},
            {"status",discovery.status},{"cached",discovery.reused},
            {"candidate_count",discovery.offsetCandidateCount},
            {"report",discovery.summaryPath.empty()?nlohmann::json(nullptr):
                nlohmann::json(flux::win::utf8(discovery.summaryPath.wstring()))},
            {"failure_reason",discovery.detail.empty()?nlohmann::json(nullptr):nlohmann::json(discovery.detail)},
            {"gameplay_offsets_updated",false}}.dump()<<'\n';
        out<<nlohmann::json{{"type","summary"},{"utc",utcStamp()},
            {"samples",0},{"reason","build_compatibility_guard_blocked"},
            {"offset_reads_attempted",0},{"new_fingerprint_captured",true},
            {"offset_reads_semantics","zero reads using stale installed profile; new candidates may be sampled in recovery.json"},
            {"auto_discovery_status",discovery.status},
            {"auto_discovery_candidates",discovery.offsetCandidateCount}}.dump()<<'\n';
        out.flush();
        if(!out)throw std::runtime_error("probe mismatch report write failed");
        status(log,"[!] Previous-build offsets remain blocked. New read-only candidates were researched separately.",Tone::Warning);
        status(log,"[i] Saved new module fingerprints and feature research inventory: "+
            flux::win::utf8(reportPath.wstring()),Tone::Muted);
        if(cancel.requested())return 0;
        if(discovery.candidatesWritten) {
            status(log,"[+] Updated-build research captured. Review recovery.json; gameplay remains blocked.",Tone::Success);
            return 0;
        }
        return 4;
    }
    status(log,"[i] Installed build and module hashes match the pinned RESEARCH baseline; offsets remain UNVERIFIED.",Tone::Warning);
    auto candidate=[&](std::string_view name,OffsetKind kind,DataType type)->std::optional<std::uint64_t> {
        for (const auto& d:profile.offsets)
            if (d.name==name && d.module=="client.dll" && d.kind==kind && d.type==type)
                return d.value;
        return std::nullopt;
    };
    struct Candidate {const char* name;OffsetKind kind;DataType type;bool moduleRva;std::uint64_t value=0;};
    std::array<Candidate,14> fields{{
        {"dwLocalPlayerPawn",OffsetKind::ModuleRva,DataType::Pointer64,true},
        {"C_BaseEntity.m_iHealth",OffsetKind::FieldOffset,DataType::Int32,false},
        {"C_BaseEntity.m_iTeamNum",OffsetKind::FieldOffset,DataType::UInt8,false},
        {"C_BaseEntity.m_pGameSceneNode",OffsetKind::FieldOffset,DataType::Pointer64,false},
        {"CGameSceneNode.m_vecAbsOrigin",OffsetKind::FieldOffset,DataType::Vec3,false},
        {"C_BaseEntity.m_lifeState",OffsetKind::FieldOffset,DataType::UInt8,false},
        {"C_BaseEntity.m_vecVelocity",OffsetKind::FieldOffset,DataType::Vec3,false},
        {"dwViewAngles",OffsetKind::ModuleRva,DataType::Vec3,true},
        {"dwLocalPlayerController",OffsetKind::ModuleRva,DataType::Pointer64,true},
        {"C_BaseEntity.m_iMaxHealth",OffsetKind::FieldOffset,DataType::Int32,false},
        {"dwViewMatrix",OffsetKind::ModuleRva,DataType::Matrix4x4,true},
        {"dwEntityList",OffsetKind::ModuleRva,DataType::Pointer64,true},
        {"CCSPlayerController.m_hPlayerPawn",OffsetKind::FieldOffset,DataType::Handle32,false},
        {"CBasePlayerController.m_bIsLocalPlayerController",OffsetKind::FieldOffset,DataType::UInt8,false}
    }};
    for (auto& c:fields) {
        const auto value=candidate(c.name,c.kind,c.type);
        if (!value) { status(log,"[!] Required candidate missing or has wrong type: "+std::string(c.name),Tone::Error);return 3; }
        c.value=*value;
        if (c.moduleRva) {
            const std::size_t size=typeSize(c.type);
            if (c.value>=module->imageSize || module->imageSize-c.value<size) {
                status(log,"[!] Candidate outside module image: "+std::string(c.name),Tone::Error);return 3;
            }
            std::uint64_t address=0;
            if (!checkedAdd(module->base,c.value,address)||!userAddress(address,size)) {
                status(log,"[!] Candidate address invalid: "+std::string(c.name),Tone::Error);return 3;
            }
        }
    }
    status(log,"[i] Research candidates only; no offset receives VERIFIED status.",Tone::Warning);
    status(log,"[i] JSONL includes entity rejection stages, local-player cross-checks and projection attempts every 5 samples.",Tone::Muted);
    WindowsReadOnlyMemory memory(pid);
    auto read=[&](std::uint64_t addr,auto& value)->bool {
        const std::size_t length=sizeof(value);
        return userAddress(addr,length) && memory.readable(addr,length) &&
            memory.read(addr,std::as_writable_bytes(std::span(&value,1)));
    };
    auto readModule=[&](std::uint64_t rva,auto& value)->bool {
        std::uint64_t addr=0;
        return checkedAdd(module->base,rva,addr)&&read(addr,value);
    };
    auto readField=[&](std::uint64_t instance,std::uint64_t off,auto& value)->bool {
        std::uint64_t addr=0;
        return userAddress(instance,sizeof(std::uint64_t))&&checkedAdd(instance,off,addr)&&read(addr,value);
    };
    // Optional, UNVERIFIED research fields. None can bypass the build gate.
    const auto flagsField=candidate("C_BaseEntity.m_fFlags",OffsetKind::FieldOffset,DataType::UInt32);
    const auto movementField=candidate("C_BasePlayerPawn.m_pMovementServices",OffsetKind::FieldOffset,DataType::Pointer64);
    const auto forwardField=candidate("CPlayer_MovementServices.m_flForwardMove",OffsetKind::FieldOffset,DataType::Float32);
    const auto modelStateField=candidate("CSkeletonInstance.m_modelState",OffsetKind::FieldOffset,DataType::Opaque);
    const auto boneArrayField=candidate("CModelState.bone_array",OffsetKind::FieldOffset,DataType::Pointer64);
    auto inspectBones=[&](std::uint64_t scene,const Vector3& reference)->nlohmann::json {
        nlohmann::json result={{"status","not_sampled"},
            {"verified_bone_indices",false},{"coordinate_space","unknown"},
            {"model_state_field_offset",modelStateField?nlohmann::json(hexValue(*modelStateField)):nlohmann::json(nullptr)},
            {"bone_array_field_offset",boneArrayField?nlohmann::json(hexValue(*boneArrayField)):nlohmann::json(nullptr)},
            {"transform_stride_candidate_bytes",32},
            {"translation_offset_candidate_bytes",16},
            {"transforms",nlohmann::json::array()}};
        if(!modelStateField){result["status"]="missing_model_state_field";return result;}
        std::uint64_t modelState=0;
        if(!checkedAdd(scene,*modelStateField,modelState)||
            !userAddress(modelState,32)||!memory.readable(modelState,32)) {
            result["status"]="model_state_unreadable";return result;
        }
        result["model_state_readable"]=true;
        if(!boneArrayField){result["status"]="bone_array_offset_missing";return result;}
        // Only sample a pointer if a future, version-matched profile explicitly
        // describes the bone array as pointer64. No guessed pointer offsets.
        std::uint64_t boneArray=0;
        if(!readField(modelState,*boneArrayField,boneArray)||
            !userAddress(boneArray,32)||!memory.readable(boneArray,32)) {
            result["status"]="bone_array_pointer_unreadable";return result;
        }
        result["status"]="bounded_transform_hypotheses_only";
        result["bone_array_pointer"]=hexValue(boneArray);
        // The 0x20 stride and +0x10 translation are hypotheses, not a model
        // schema or a validated head-bone index. Limit to 24 indices and 2
        // candidate players per 5-second snapshot to bound overhead.
        for(std::uint64_t i=0;i<24;++i){
            std::uint64_t at=0;
            if(!checkedAdd(boneArray,i*32+16,at))break;
            std::array<float,3> xyz{};
            if(!read(at,xyz)||!research::plausibleBoneCandidate(xyz))continue;
            const double distance=std::hypot(std::hypot(
                static_cast<double>(xyz[0])-reference.x,
                static_cast<double>(xyz[1])-reference.y),
                static_cast<double>(xyz[2])-reference.z);
            result["transforms"].push_back({{"index",i},{"xyz",xyz},
                {"distance_from_pawn_origin_units",distance}});
        }
        return result;
    };
    // Existing research candidate inventory remains available to earlier report readers.
    nlohmann::json candidateRecord={{"type","probe_candidates"},{"utc",utcStamp()},
        {"candidates",nlohmann::json::array()},
        {"evidence_status","candidate_not_verified"}};
    for(const auto& c:fields)
        candidateRecord["candidates"].push_back({{"name",c.name},{"value",hexValue(c.value)}});
    out<<candidateRecord.dump()<<'\n';
    if(!out)throw std::runtime_error("cannot write probe candidate metadata");
    status(log,"[i] Detailed JSONL: "+flux::win::utf8(reportPath.wstring()),Tone::Muted);
    UniqueHandle game(OpenProcess(SYNCHRONIZE,FALSE,pid));
    if (!game) throw std::runtime_error(flux::win::win32Error("OpenProcess(probe lifetime)",GetLastError()));
    ProbeEvents detector;
    std::uint64_t samples=0,completeSamples=0,events=0,unavailable=0,entitySnapshots=0;
    flux::game::research::EntityProbeTally aggregateEntityStages;
    flux::game::research::LocalLinkTally aggregateLocalLinks;
    std::uint64_t localControllerMatchedSnapshots=0,localPawnMatchedSnapshots=0;
    // Preserve raw previous read-only snapshot references to distinguish a
    // changing direct pawn from a stable controller handle. No causal claim.
    struct LocalPointerObservation {
        std::uint64_t sampleSeq=0;
        std::optional<std::uint64_t> controller, directPawn, indexedPawn;
        std::optional<std::uint32_t> handle;
    };
    std::optional<LocalPointerObservation> previousLocalObservation;
    std::uint64_t controllerTransitions=0, directPawnTransitions=0,
        handleTransitions=0, indexedPawnTransitions=0;
    std::uint64_t pointerMismatchSnapshots=0, consistentPointerSnapshots=0;
    std::uint64_t consecutivePointerMismatchSnapshots=0, maxPointerMismatchStreak=0;
    const std::uint64_t begun=GetTickCount64();
    // Window client size, not the desktop DPI resolution, is the intended diagnostic canvas.
    auto gameClientSize=[&]()->std::pair<int,int> {
        struct WindowSearch { DWORD pid; int width=0,height=0; std::int64_t best=0; } window{pid};
        EnumWindows([](HWND h,LPARAM data)->BOOL {
            auto& s=*reinterpret_cast<WindowSearch*>(data);
            DWORD owner=0;GetWindowThreadProcessId(h,&owner);
            RECT bounds{};
            if (owner==s.pid && IsWindowVisible(h) && GetWindow(h,GW_OWNER)==nullptr && GetClientRect(h,&bounds)) {
                const int w=bounds.right-bounds.left, t=bounds.bottom-bounds.top;
                const auto area=static_cast<std::int64_t>(w)*t;
                if (w>0 && t>0 && area>s.best) {s.width=w;s.height=t;s.best=area;}
            }
            return TRUE;
        },reinterpret_cast<LPARAM>(&window));
        return {window.width,window.height};
    };
    // All entity-layout offsets are unverified structural hypotheses. Bounded, read-only.
    // Unlike v0.2.11, report the FIRST failed stage rather than silently dropping a slot.
    using flux::game::research::EntityProbeStage;
    using flux::game::research::EntityProbeTally;
    struct LookupResult {
        std::uint64_t pointer=0, chunk=0;
        EntityProbeStage failure=EntityProbeStage::Accepted;
    };
    auto entityAt=[&](std::uint64_t list,std::uint32_t index,bool pawnLookup)->LookupResult {
        using namespace flux::game::research;
        if (!validHandleIndex(index)) return {0,0,EntityProbeStage::PawnHandleIndexInvalid};
        const auto failedChunk=pawnLookup?EntityProbeStage::PawnChunkReadFailed:EntityProbeStage::ControllerChunkReadFailed;
        const auto badChunk=pawnLookup?EntityProbeStage::PawnChunkPointerInvalid:EntityProbeStage::ControllerChunkPointerInvalid;
        const auto failedEntry=pawnLookup?EntityProbeStage::PawnEntryReadFailed:EntityProbeStage::ControllerEntryReadFailed;
        const auto badEntry=pawnLookup?EntityProbeStage::PawnPointerInvalid:EntityProbeStage::ControllerPointerInvalid;
        std::uint64_t chunk=0,ptr=0;
        if (!readField(list,chunkPointerOffset(index),chunk)) return {0,0,failedChunk};
        if (!userAddress(chunk,sizeof(std::uint64_t))) return {0,chunk,badChunk};
        // The original 0x78 helper is still used by experimental ESP; probe
        // enumeration alone tests the observed 0x70 candidate.
        if (!readField(chunk,probeEntryPointerOffset(index),ptr)) return {0,chunk,failedEntry};
        if (!userAddress(ptr,sizeof(std::uint64_t))) return {0,chunk,badEntry};
        return {ptr,chunk,EntityProbeStage::Accepted};
    };
    auto stagesAsJson=[](const EntityProbeTally& tally)->nlohmann::json {
        nlohmann::json result=nlohmann::json::object();
        for (std::size_t i=0;i<flux::game::research::kEntityProbeStageCount;++i) {
            const auto stage=static_cast<EntityProbeStage>(i);
            if (tally.count(stage)) result[std::string(flux::game::research::stageName(stage))]=tally.count(stage);
        }
        return result;
    };
    auto localOutcomesAsJson=[](const flux::game::research::LocalLinkTally& tally)->nlohmann::json {
        nlohmann::json result=nlohmann::json::object();
        for (std::size_t i=0;i<flux::game::research::kLocalLinkOutcomeCount;++i) {
            const auto outcome=static_cast<flux::game::research::LocalLinkOutcome>(i);
            if (tally.count(outcome)) result[std::string(flux::game::research::localLinkName(outcome))]=tally.count(outcome);
        }
        return result;
    };
    bool exited=false;
    while (!cancel.requested()) {
        if (WaitForSingleObject(game.get(),0)==WAIT_OBJECT_0) { exited=true;break; }
        ProbeFrame frame;
        nlohmann::json record={{"type","sample"},{"utc",utcStamp()},{"elapsed_ms",GetTickCount64()-begun},
            {"seq",samples+1},{"health",nullptr},{"team",nullptr},{"life_state_raw",nullptr},
            {"max_health",nullptr},{"origin",nullptr},{"velocity",nullptr},{"velocity_speed",nullptr},
            {"view_angles",nullptr},{"view_matrix",nullptr},{"controller_available",false},
            {"pawn_available",false},{"evidence_status","candidate_not_verified"},
            {"movement_flags_candidate",nullptr},{"on_ground_bit0_candidate",nullptr},
            {"movement_services_pointer_candidate",nullptr},
            {"forward_move_candidate",nullptr}};
        std::uint64_t pawn=0;
        if (readModule(fields[0].value,pawn) && userAddress(pawn,sizeof(std::uint64_t))) {
            frame.pawnAvailable=true;
            std::int32_t hp=0,maxHp=0;
            std::uint8_t team=0,life=0;
            if (readField(pawn,fields[1].value,hp) && hp>=0 && hp<=1000) {frame.health=hp;record["health"]=hp;}
            if (readField(pawn,fields[2].value,team) && team<=3) {frame.team=team;record["team"]=team;}
            if (readField(pawn,fields[5].value,life) && life<=3) {frame.lifeState=life;record["life_state_raw"]=life;}
            if (readField(pawn,fields[9].value,maxHp) && maxHp>=0 && maxHp<=1000) {frame.maxHealth=maxHp;record["max_health"]=maxHp;}
            std::uint64_t scene=0;
            Vector3 origin{};
            if (readField(pawn,fields[3].value,scene) &&
                readField(scene,fields[4].value,origin) && plausible(origin,100000.0f))
                record["origin"]={origin.x,origin.y,origin.z};
            if(flagsField){
                std::uint32_t rawFlags=0;
                if(readField(pawn,*flagsField,rawFlags)) {
                    record["movement_flags_candidate"]=hexValue(rawFlags);
                    record["on_ground_bit0_candidate"]=(rawFlags&1U)!=0;
                }
            }
            if(movementField){
                std::uint64_t services=0;
                if(readField(pawn,*movementField,services)&&userAddress(services,8)) {
                    record["movement_services_pointer_candidate"]=hexValue(services);
                    if(forwardField){
                        float forward=0;
                        if(readField(services,*forwardField,forward)&&std::isfinite(forward)&&
                            std::abs(forward)<10000.0f)
                            record["forward_move_candidate"]=forward;
                    }
                }
            }
            Vector3 velocity{};
            if (readField(pawn,fields[6].value,velocity) && plausible(velocity,10000.0f)) {
                const float speed=std::hypot(std::hypot(velocity.x,velocity.y),velocity.z);
                if (std::isfinite(speed)&&speed<5000.0f) {
                    frame.speed=speed;record["velocity"]={velocity.x,velocity.y,velocity.z};record["velocity_speed"]=speed;
                }
            }
        }
        Vector3 measuredViewAngles{};
        if (readModule(fields[7].value,measuredViewAngles) && plausible(measuredViewAngles,10000.0f))
            record["view_angles"]={measuredViewAngles.x,measuredViewAngles.y,measuredViewAngles.z};
        std::uint64_t controller=0;
        if (readModule(fields[8].value,controller) && userAddress(controller,sizeof(std::uint64_t)) &&
            memory.readable(controller,sizeof(std::uint64_t))) frame.controllerAvailable=true;
        std::array<float,16> matrix{};
        bool hasMatrix=false;
        if (readModule(fields[10].value,matrix) &&
            std::all_of(matrix.begin(),matrix.end(),[](float v){return std::isfinite(v)&&std::abs(v)<1000000.0f;}) &&
            std::any_of(matrix.begin(),matrix.end(),[](float v){return std::abs(v)>0.000001f;}))
            {record["view_matrix"]=matrix;hasMatrix=true;}
        record["pawn_available"]=frame.pawnAvailable;
        record["controller_available"]=frame.controllerAvailable;
        const bool complete=frame.pawnAvailable && frame.health && frame.team &&
            (*frame.team==2 || *frame.team==3) && !record["origin"].is_null();
        record["baseline_complete"]=complete;
        ++samples;if (complete)++completeSamples;else ++unavailable;
        auto changeEvents=detector.observe(frame);
        for (const auto& event:changeEvents) {
            status(log,event,Tone::Muted);
            ++events;
            out<<nlohmann::json{{"type","event"},{"utc",utcStamp()},
                {"sample_seq",samples},{"message",event}}.dump()<<'\n';
        }
        out<<record.dump()<<'\n';
        if (samples%5==0) {
            EntityProbeTally stages;
            nlohmann::json snapshot={{"type","entity_candidates"},{"utc",utcStamp()},
                {"sample_seq",samples},{"probe_schema","v0.2.55"},
                {"verification","unverified_layout_and_projection"},
                {"entity_layout",{{"chunk_base_offset","0x10"},{"entry_stride","0x70"},
                    {"controller_slot_range","1..64"},{"status","research_only_unverified"},
                    {"selection_reason","v0.2.45 layout comparison: controller 19/19, pawn 16/19"}}},
                {"candidate_players",nlohmann::json::array()},
                {"view_matrix_available",hasMatrix},
                {"rejection_examples",nlohmann::json::array()}};
            const auto [screenWidth,screenHeight]=gameClientSize();
            snapshot["client_size"]={screenWidth,screenHeight};
            std::array<unsigned,flux::game::research::kEntityProbeStageCount> examplesPerStage{};
            auto note=[&](EntityProbeStage reason,std::uint32_t slot,std::uint32_t index)->void {
                stages.record(reason);
                aggregateEntityStages.record(reason);
                const auto i=static_cast<std::size_t>(reason);
                // Bounded examples: two slot/index pairs per failure stage per snapshot.
                if (reason!=EntityProbeStage::Accepted && examplesPerStage[i]++<2U)
                    snapshot["rejection_examples"].push_back({{"stage",std::string(flux::game::research::stageName(reason))},
                        {"controller_slot",slot},{"pawn_index",index}});
            };
            std::uint64_t list=0;
            const bool listReadable=readModule(fields[11].value,list);
            const bool listValid=listReadable && userAddress(list,sizeof(std::uint64_t));
            snapshot["list_pointer"]={{"readable",listReadable},{"canonical",listValid},
                {"value",listReadable?nlohmann::json(hexValue(list)):nlohmann::json(nullptr)}};
            flux::game::research::LocalLinkEvidence linkEvidence{};
            linkEvidence.controllerAvailable=frame.controllerAvailable;
            linkEvidence.pawnAvailable=frame.pawnAvailable;
            linkEvidence.listReadable=listReadable;
            linkEvidence.listValid=listValid;
            nlohmann::json local={{"controller_pointer_available",frame.controllerAvailable},
                {"pawn_pointer_available",frame.pawnAvailable},
                {"direct_controller_pointer",frame.controllerAvailable?nlohmann::json(hexValue(controller)):nlohmann::json(nullptr)},
                {"direct_pawn_pointer",frame.pawnAvailable?nlohmann::json(hexValue(pawn)):nlohmann::json(nullptr)},
                {"controller_seen_in_slots",false},{"pawn_seen_in_slots",false},
                {"controller_flag",nullptr},{"direct_pawn_handle",nullptr},
                {"direct_handle_index",nullptr},{"index_lookup_match",nullptr},
                {"index_lookup_failure",nullptr},{"indexed_pawn_pointer",nullptr},
                {"indexed_pawn_chunk_pointer",nullptr}};
            std::optional<std::uint32_t> observedLocalHandle;
            std::optional<std::uint64_t> observedIndexedPawn;
            // Independent reference path: inspect the already readable local controller,
            // even if the guessed list traversal cannot resolve a single candidate.
            if (frame.controllerAvailable) {
                std::uint8_t localFlag=0;
                if (readField(controller,fields[13].value,localFlag) && localFlag<=1)
                    local["controller_flag"]=localFlag;
                std::uint32_t localHandle=0;
                if (readField(controller,fields[12].value,localHandle)) {
                    linkEvidence.handleReadable=true;
                    observedLocalHandle=localHandle;
                    local["direct_pawn_handle"]=hexValue(localHandle);
                    const auto localIndex=flux::game::research::handleToIndex(localHandle);
                    local["direct_handle_index"]=localIndex;
                    linkEvidence.handleIndexValid=flux::game::research::validHandleIndex(localIndex);
                    if (listValid && linkEvidence.handleIndexValid) {
                        const auto linked=entityAt(list,localIndex,true);
                        if (linked.chunk) local["indexed_pawn_chunk_pointer"]=hexValue(linked.chunk);
                        if (linked.pointer) {
                            linkEvidence.indexedPawnResolved=true;
                            observedIndexedPawn=linked.pointer;
                            linkEvidence.indexedPawnMatches=frame.pawnAvailable && linked.pointer==pawn;
                            local["indexed_pawn_pointer"]=hexValue(linked.pointer);
                            local["index_lookup_match"]=frame.pawnAvailable && linked.pointer==pawn;
                        } else local["index_lookup_failure"]=std::string(flux::game::research::stageName(linked.failure));
                    } else if (listValid) {
                        local["index_lookup_failure"]="pawn_handle_index_invalid";
                    }
                } else {
                    local["index_lookup_failure"]="local_controller_handle_read_failed";
                }
            }
            // Bot takeover fields are pinned-schema candidates, not current
            // build guarantees; they remain behind the fingerprint gate.
            local["controlling_bot_candidate"]=nullptr;
            local["controller_alive_candidate"]=nullptr;
            local["original_bot_controller_handle_candidate"]=nullptr;
            if(frame.controllerAvailable){
                std::uint8_t controlling=0,alive=0;
                std::uint32_t original=0;
                if(readField(controller,flux::features::kControllingBotFieldCandidate,controlling)&&controlling<=1)
                    local["controlling_bot_candidate"]=controlling;
                if(readField(controller,flux::features::kControllerPawnAliveFieldCandidate,alive)&&alive<=1)
                    local["controller_alive_candidate"]=alive;
                if(readField(controller,flux::features::kOriginalBotControllerFieldCandidate,original))
                    local["original_bot_controller_handle_candidate"]=hexValue(original);
            }
            const auto localOutcome=flux::game::research::diagnoseLocalLink(linkEvidence);
            aggregateLocalLinks.record(localOutcome);
            if (localOutcome==research::LocalLinkOutcome::PawnPointerMismatch) {
                ++pointerMismatchSnapshots;
                ++consecutivePointerMismatchSnapshots;
                maxPointerMismatchStreak=std::max(maxPointerMismatchStreak,
                                                  consecutivePointerMismatchSnapshots);
            } else {
                consecutivePointerMismatchSnapshots=0;
                if (localOutcome==research::LocalLinkOutcome::ConsistentCandidate)
                    ++consistentPointerSnapshots;
            }
            // Sample-state context helps separate death/respawn observations
            // from unexplained mismatches while keeping all fields unverified.
            local["sample_health"]=record["health"];
            local["sample_life_state_raw"]=record["life_state_raw"];
            LocalPointerObservation current{};
            current.sampleSeq=samples;
            if (frame.controllerAvailable) current.controller=controller;
            if (frame.pawnAvailable) current.directPawn=pawn;
            current.indexedPawn=observedIndexedPawn;
            current.handle=observedLocalHandle;
            auto formatHex=[](const auto& value)->nlohmann::json {
                return value?nlohmann::json(hexValue(*value)):nlohmann::json(nullptr);
            };
            const auto changed=[&](const auto& before,const auto& now,
                                   std::uint64_t& counter)->nlohmann::json {
                if (!before || !now) return nullptr;
                const bool result=*before!=*now;
                if (result) ++counter;
                return result;
            };
            nlohmann::json pointerHistory={{"previous_sample_seq",nullptr},
                {"previous_controller_pointer",nullptr},{"previous_direct_pawn_pointer",nullptr},
                {"previous_pawn_handle",nullptr},{"previous_indexed_pawn_pointer",nullptr},
                {"controller_changed",nullptr},{"direct_pawn_changed",nullptr},
                {"pawn_handle_changed",nullptr},{"indexed_pawn_changed",nullptr}};
            if (previousLocalObservation) {
                const auto& old=*previousLocalObservation;
                pointerHistory["previous_sample_seq"]=old.sampleSeq;
                pointerHistory["previous_controller_pointer"]=formatHex(old.controller);
                pointerHistory["previous_direct_pawn_pointer"]=formatHex(old.directPawn);
                pointerHistory["previous_pawn_handle"]=formatHex(old.handle);
                pointerHistory["previous_indexed_pawn_pointer"]=formatHex(old.indexedPawn);
                pointerHistory["controller_changed"]=changed(old.controller,current.controller,controllerTransitions);
                pointerHistory["direct_pawn_changed"]=changed(old.directPawn,current.directPawn,directPawnTransitions);
                pointerHistory["pawn_handle_changed"]=changed(old.handle,current.handle,handleTransitions);
                pointerHistory["indexed_pawn_changed"]=changed(old.indexedPawn,current.indexedPawn,indexedPawnTransitions);
            }
            local["pointer_history"]=std::move(pointerHistory);
            if (localOutcome==research::LocalLinkOutcome::PawnPointerMismatch) {
                local["mismatch_evidence"]={{"direct_pawn_pointer",formatHex(current.directPawn)},
                    {"indexed_pawn_pointer",formatHex(current.indexedPawn)},
                    {"controller_handle",formatHex(current.handle)},
                    {"consecutive_mismatch_snapshots",consecutivePointerMismatchSnapshots},
                    {"interpretation","different live addresses observed; no cause inferred"}};
            }
            previousLocalObservation=std::move(current);
            local["diagnosis"]=std::string(flux::game::research::localLinkName(localOutcome));
            local["next_check"]=std::string(flux::game::research::localLinkNextCheck(localOutcome));
            local["candidate_status"]="research_only_not_verified";
            double bestHypotheticalError=9999.0;
            std::uint32_t bestHypotheticalSlot=0;
            if (!listReadable) note(EntityProbeStage::ListReadFailed,0,0);
            else if (!listValid) note(EntityProbeStage::ListPointerInvalid,0,0);
            else {
                std::size_t boneSamplesThisSnapshot=0;
                snapshot["target_geometry"]={{"mode","read_only_hypothesis"},
                    {"reference","pawn_origin_plus_72_units_NOT_a_bone"},
                    {"diagnostic_fov_degrees",5.0},
                    {"hypothetical_closest_enemy_slot",nullptr},
                    {"hypothetical_closest_enemy_angle_error_degrees",nullptr}};
                for (std::uint32_t slot=1;slot<=flux::game::research::kPlayerSlotCap;++slot) {
                    const auto slotEntry=entityAt(list,slot,false);
                    if (!slotEntry.pointer) {note(slotEntry.failure,slot,0);continue;}
                    const auto candidateController=slotEntry.pointer;
                    if (frame.controllerAvailable && controller==candidateController)
                        local["controller_seen_in_slots"]=true;
                    std::uint32_t pawnHandle=0;
                    if (!readField(candidateController,fields[12].value,pawnHandle)) {
                        note(EntityProbeStage::PawnHandleReadFailed,slot,0);continue;
                    }
                    const auto pawnIndex=flux::game::research::handleToIndex(pawnHandle);
                    if (!flux::game::research::validHandleIndex(pawnIndex)) {
                        note(EntityProbeStage::PawnHandleIndexInvalid,slot,pawnIndex);continue;
                    }
                    const auto linked=entityAt(list,pawnIndex,true);
                    if (!linked.pointer) {note(linked.failure,slot,pawnIndex);continue;}
                    const auto candidatePawn=linked.pointer;
                    if (frame.pawnAvailable && pawn==candidatePawn)
                        local["pawn_seen_in_slots"]=true;
                    std::int32_t candidateHp=0;
                    std::uint8_t candidateTeam=0;
                    if (!readField(candidatePawn,fields[1].value,candidateHp)) {
                        note(EntityProbeStage::HealthReadFailed,slot,pawnIndex);continue;
                    }
                    if (candidateHp<0 || candidateHp>100) {
                        note(EntityProbeStage::HealthOutsideRange,slot,pawnIndex);continue;
                    }
                    if (!readField(candidatePawn,fields[2].value,candidateTeam)) {
                        note(EntityProbeStage::TeamReadFailed,slot,pawnIndex);continue;
                    }
                    if (candidateTeam!=2 && candidateTeam!=3) {
                        note(EntityProbeStage::TeamNotPlayer,slot,pawnIndex);continue;
                    }
                    std::uint64_t scene=0;
                    if (!readField(candidatePawn,fields[3].value,scene)) {
                        note(EntityProbeStage::SceneReadFailed,slot,pawnIndex);continue;
                    }
                    if (!userAddress(scene,sizeof(std::uint64_t))) {
                        note(EntityProbeStage::ScenePointerInvalid,slot,pawnIndex);continue;
                    }
                    Vector3 position{};
                    if (!readField(scene,fields[4].value,position)) {
                        note(EntityProbeStage::OriginReadFailed,slot,pawnIndex);continue;
                    }
                    if (!plausible(position,100000.0f)) {
                        note(EntityProbeStage::OriginImplausible,slot,pawnIndex);continue;
                    }
                    note(EntityProbeStage::Accepted,slot,pawnIndex);
                    std::uint8_t localFlag=0;
                    const bool flagReadable=readField(candidateController,fields[13].value,localFlag) && localFlag<=1;
                    nlohmann::json player={{"slot",slot},{"pawn_index",pawnIndex},
                        {"team",candidateTeam},{"health",candidateHp},
                        {"origin",{position.x,position.y,position.z}},
                        {"controller_matches_local",frame.controllerAvailable && controller==candidateController},
                        {"pawn_matches_local",frame.pawnAvailable && pawn==candidatePawn},
                        {"is_local_flag",flagReadable?nlohmann::json(localFlag):nlohmann::json(nullptr)}};
                    if(boneSamplesThisSnapshot<2){
                        player["bone_research"]=inspectBones(scene,position);
                        ++boneSamplesThisSnapshot;
                    } else player["bone_research"]={{"status","skipped_bounded_budget"}};
                    player["target_geometry_dry_run"]=nullptr;
                    // Aiming diagnostics have NO effect on camera/input and
                    // cannot use unverified transforms as real bone targets.
                    if(candidateHp>0 && frame.team.has_value() &&
                       (*frame.team==2 || *frame.team==3) && candidateTeam!=*frame.team &&
                       record["origin"].is_array() && record["view_angles"].is_array()) {
                        const std::array<float,3> from{
                            record["origin"][0].get<float>(),record["origin"][1].get<float>(),
                            record["origin"][2].get<float>()};
                        const std::array<float,3> target{position.x,position.y,position.z+72.0f};
                        const std::array<float,3> angles{
                            record["view_angles"][0].get<float>(),record["view_angles"][1].get<float>(),
                            record["view_angles"][2].get<float>()};
                        const auto geometry=research::probeAimGeometry(from,target,angles);
                        if(geometry){
                            player["target_geometry_dry_run"]={{"distance_units",geometry->distanceUnits},
                                {"pitch_degrees",geometry->pitchDegrees},{"yaw_degrees",geometry->yawDegrees},
                                {"delta_pitch_degrees",geometry->deltaPitchDegrees},
                                {"delta_yaw_degrees",geometry->deltaYawDegrees},
                                {"angle_error_degrees",geometry->angularErrorDegrees},
                                {"within_diagnostic_fov",geometry->withinDiagnosticFov},
                                {"source","estimated_body_position_not_bone"}};
                            if(geometry->angularErrorDegrees<bestHypotheticalError){
                                bestHypotheticalError=geometry->angularErrorDegrees;
                                bestHypotheticalSlot=slot;
                            }
                        }
                    }
                    if (hasMatrix) {
                        const std::array<float,3> feet{position.x,position.y,position.z};
                        const std::array<float,3> head{position.x,position.y,position.z+72.0f};
                        const auto projectedFeet=flux::game::research::projectWorld(matrix,feet,screenWidth,screenHeight);
                        const auto projectedHead=flux::game::research::projectWorld(matrix,head,screenWidth,screenHeight);
                        if (projectedFeet && projectedHead) {
                            player["projected_feet"]={{"x",projectedFeet->x},{"y",projectedFeet->y},
                                {"depth_w",projectedFeet->depthW},{"on_screen",projectedFeet->onScreen}};
                            player["projected_head"]={{"x",projectedHead->x},{"y",projectedHead->y},
                                {"depth_w",projectedHead->depthW},{"on_screen",projectedHead->onScreen}};
                            player["head_height_estimate_units"]=72;
                        } else player["projection_status"]="projection_unavailable_or_outside_guard";
                    } else player["projection_status"]="view_matrix_unavailable";
                    snapshot["candidate_players"].push_back(std::move(player));
                }
            }
            if(snapshot.contains("target_geometry") &&
               snapshot["target_geometry"].is_object() &&
               snapshot["candidate_players"].is_array()) {
                // The diagnostic geometry block is never interpreted as an
                // actual selected target or evidence of a working aimbot.
                if(bestHypotheticalSlot) {
                    snapshot["target_geometry"]["hypothetical_closest_enemy_slot"]=bestHypotheticalSlot;
                    snapshot["target_geometry"]["hypothetical_closest_enemy_angle_error_degrees"]=bestHypotheticalError;
                }
            }
            // Reference projection check, independent of entity enumeration. This
            // does not prove matrix convention or screen coordinate correctness.
            if (hasMatrix && !record["origin"].is_null()) {
                const std::array<float,3> localOrigin{
                    record["origin"][0].get<float>(),record["origin"][1].get<float>(),record["origin"][2].get<float>()};
                const auto projected=flux::game::research::projectWorld(matrix,localOrigin,screenWidth,screenHeight);
                snapshot["local_origin_projection"] = projected ?
                    nlohmann::json{{"x",projected->x},{"y",projected->y},{"depth_w",projected->depthW},
                        {"on_screen",projected->onScreen}} : nlohmann::json(nullptr);
            } else snapshot["local_origin_projection"]=nullptr;
            if (local["controller_seen_in_slots"]==true) ++localControllerMatchedSnapshots;
            if (local["pawn_seen_in_slots"]==true) ++localPawnMatchedSnapshots;
            snapshot["local_cross_check"]=std::move(local);
            snapshot["local_link_diagnosis"]=std::string(flux::game::research::localLinkName(localOutcome));
            snapshot["attempted_controller_slots"]=listValid?flux::game::research::kPlayerSlotCap:0U;
            snapshot["rejection_counts"]=stagesAsJson(stages);
            snapshot["candidate_count"]=snapshot["candidate_players"].size();
            const auto dominant=stages.mostCommonFailure();
            snapshot["most_common_failure"]=(stages.count(dominant)>0)?
                nlohmann::json(std::string(flux::game::research::stageName(dominant))):nlohmann::json(nullptr);
            // v0.2.44: Retain all 9 read-only layout comparisons for auditability.
            // against the independently observed local controller and pawn.
            // This is strictly read-only, reported once per 30 samples, and
            // never alters the baseline traversal or promotes any offset.
            if (samples%30==0) {
                nlohmann::json comparison={{"status","research_only_unverified"},
                    {"schema","entity-layout-comparison-v1"},
                    {"candidates",nlohmann::json::array()},
                    {"local_handle_index",snapshot["local_cross_check"]["direct_handle_index"]}};
                if (!listValid || !frame.controllerAvailable || !frame.pawnAvailable ||
                    snapshot["local_cross_check"]["direct_handle_index"].is_null()) {
                    comparison["status"]="skipped_missing_local_reference";
                } else {
                    const std::uint32_t localIndex=snapshot["local_cross_check"]["direct_handle_index"].get<std::uint32_t>();
                    // No speculative dereference without the normal address
                    // and memory.readable checks. The existing read() does both.
                    auto candidateAddress=[&](std::uint32_t index,std::uint64_t chunkBase,
                                              std::uint64_t stride,
                                              std::uint64_t& chunkOut,
                                              std::uint64_t& entryOut)->bool {
                        if (!research::validHandleIndex(index)) return false;
                        if (!readField(list,research::candidateChunkPointerOffset(index,chunkBase),chunkOut) ||
                            !userAddress(chunkOut,sizeof(std::uint64_t))) return false;
                        if (!checkedAdd(chunkOut,research::candidateEntryPointerOffset(index,stride),entryOut))
                            return false;
                        return userAddress(entryOut,sizeof(std::uint64_t));
                    };
                    constexpr std::array<std::uint64_t,3> chunkOffsets{0x08,0x10,0x18};
                    constexpr std::array<std::uint64_t,3> entryStrides{0x70,0x78,0x80};
                    for (const auto chunkBase:chunkOffsets) for (const auto stride:entryStrides) {
                        std::uint64_t chunk=0,entry=0,rawPawn=0;
                        const bool entryAddressKnown=candidateAddress(localIndex,chunkBase,stride,chunk,entry);
                        const bool entryReadable=entryAddressKnown && read(entry,rawPawn);
                        const bool pawnMatch=entryReadable && rawPawn==pawn;
                        std::uint32_t controllerSlot=0;
                        // 1..128 is deliberately bounded and diagnostic-only;
                        // v0.2.46 probe enumeration is 1..64 at 0x10/0x70;
                        // comparison remains diagnostic-only with 1..128 slots.
                        for (std::uint32_t slot=1;slot<=128;++slot) {
                            std::uint64_t slotChunk=0,slotEntry=0,slotPointer=0;
                            if (candidateAddress(slot,chunkBase,stride,slotChunk,slotEntry) &&
                                read(slotEntry,slotPointer) && slotPointer==controller) {
                                controllerSlot=slot;break;
                            }
                        }
                        comparison["candidates"].push_back({
                            {"chunk_base_offset",hexValue(chunkBase)},
                            {"entry_stride",hexValue(stride)},
                            {"pawn_chunk",entryAddressKnown?nlohmann::json(hexValue(chunk)):nlohmann::json(nullptr)},
                            {"pawn_entry_address",entryAddressKnown?nlohmann::json(hexValue(entry)):nlohmann::json(nullptr)},
                            {"pawn_entry_raw",entryReadable?nlohmann::json(hexValue(rawPawn)):nlohmann::json(nullptr)},
                            {"pawn_entry_readable",entryReadable},
                            {"pawn_matches_direct",pawnMatch},
                            {"controller_match_slot",controllerSlot?nlohmann::json(controllerSlot):nlohmann::json(nullptr)},
                            {"controller_matches_direct",controllerSlot!=0}
                        });
                    }
                }
                snapshot["layout_comparison"]=std::move(comparison);
            }
            out<<snapshot.dump()<<'\n';
            ++entitySnapshots;
            if (samples%60==0) {
                const auto aggregateMain=aggregateEntityStages.mostCommonFailure();
                const std::string mainReason=aggregateEntityStages.count(aggregateMain)?
                    std::string(flux::game::research::stageName(aggregateMain)):"none";
                const auto frequentLocal=aggregateLocalLinks.mostCommonUnresolved();
                const std::string localReason=aggregateLocalLinks.unresolvedCount()?
                    std::string(flux::game::research::localLinkName(frequentLocal)):
                    (aggregateLocalLinks.count(flux::game::research::LocalLinkOutcome::ConsistentCandidate)?
                        "candidate_links_agree_not_verified":"no_local_link_observations");
                status(log,"[ENTITY] "+std::to_string(snapshot["candidate_count"].get<std::size_t>())+
                    " players this scan; leading slot failure: "+mainReason+
                    "; local link: "+localReason+". Full evidence in JSONL.",Tone::Muted);
            }
        }
        if (!out) throw std::runtime_error("probe JSONL write failed");
        if (samples%10==0) out.flush();
        if (samples%30==0) status(log,"[i] Probe running: "+std::to_string(samples)+" samples ("+
            std::to_string(completeSamples)+" complete). Detailed readings continue in JSONL.",Tone::Muted);
        for (int i=0;i<10 && !cancel.requested();++i) {
            if (WaitForSingleObject(cancel.handle(),100)==WAIT_FAILED)
                throw std::runtime_error(flux::win::win32Error("probe sample wait",GetLastError()));
        }
    }
    const nlohmann::json summary={{"type","summary"},{"utc",utcStamp()},{"samples",samples},
        {"complete_baseline_samples",completeSamples},{"incomplete_samples",unavailable},
        {"console_events",events},{"entity_snapshots",entitySnapshots},
        {"entity_first_failure_counts",stagesAsJson(aggregateEntityStages)},
        {"local_link_diagnosis_counts",localOutcomesAsJson(aggregateLocalLinks)},
        {"local_link_dominant_unresolved",aggregateLocalLinks.unresolvedCount()?
            nlohmann::json(std::string(flux::game::research::localLinkName(aggregateLocalLinks.mostCommonUnresolved()))):nlohmann::json(nullptr)},
        {"local_link_next_check",aggregateLocalLinks.unresolvedCount()?
            nlohmann::json(std::string(flux::game::research::localLinkNextCheck(aggregateLocalLinks.mostCommonUnresolved()))):
            nlohmann::json("No unresolved local links observed; matching candidates remain unverified")},
        {"local_controller_seen_in_entity_snapshots",localControllerMatchedSnapshots},
        {"local_pawn_seen_in_entity_snapshots",localPawnMatchedSnapshots},
        {"local_pointer_transition_counts",{{"controller",controllerTransitions},
            {"direct_pawn",directPawnTransitions},{"controller_pawn_handle",handleTransitions},
            {"indexed_pawn",indexedPawnTransitions}}},
        {"local_consistent_pointer_snapshots",consistentPointerSnapshots},
        {"local_pointer_mismatch_snapshots",pointerMismatchSnapshots},
        {"local_max_consecutive_mismatch_snapshots",maxPointerMismatchStreak},
        {"reason",exited?"cs2_exited":"user_stopped"},
        {"evidence_status","candidate_not_verified"}};
    out<<summary.dump()<<'\n';out.flush();
    if (!out) throw std::runtime_error("probe JSONL final write failed");
    status(log,"[i] Probe stopped: "+std::to_string(samples)+" samples; "+std::to_string(completeSamples)+
        " complete baseline; "+std::to_string(events)+" console events.",Tone::Success);
    if (entitySnapshots) {
        const auto frequentLocal=aggregateLocalLinks.mostCommonUnresolved();
        if (aggregateLocalLinks.unresolvedCount()) {
            status(log,"[ENTITY] Local link diagnosis: "+std::string(flux::game::research::localLinkName(frequentLocal))+
                "; next check: "+std::string(flux::game::research::localLinkNextCheck(frequentLocal)),Tone::Warning);
        } else {
            status(log,"[ENTITY] Observed local links were candidate-consistent; still NOT verified.",Tone::Muted);
        }
    }
    status(log,"[i] JSONL saved: "+flux::win::utf8(reportPath.wstring()),Tone::Muted);
    return 0;
}
} // namespace launcher
