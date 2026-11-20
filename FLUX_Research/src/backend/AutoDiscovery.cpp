#include "AutoDiscovery.h"
#include "CandidateLiveResearch.h"
#include "src/game/ResearchFieldCatalog.h"
#include "dumper/dumper.hpp"
#include "dumper/win_memory.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace launcher {
namespace {
using json=nlohmann::json;
namespace fs=std::filesystem;

std::string safeBuild(std::string_view build) {
    if(build.empty() || build.size()>24 ||
       !std::all_of(build.begin(),build.end(),[](unsigned char c){return std::isdigit(c)!=0;}))
        throw std::runtime_error("Cannot auto-discover without a numeric Steam build ID");
    return std::string(build);
}
json readJson(const fs::path& path) {
    std::ifstream input(path,std::ios::binary);
    if(!input) return json::object();
    try {json value;input>>value;return value;} catch(...) {return json::object();}
}
void writeJson(const fs::path& path,const json& value) {
    const auto tmp=path.wstring()+L".tmp";
    {std::ofstream out(fs::path(tmp),std::ios::binary|std::ios::trunc);
     if(!out)throw std::runtime_error("Cannot open recovery summary for writing");
     out<<value.dump(2)<<'\n';
     if(!out)throw std::runtime_error("Could not finish recovery summary");}
    std::error_code error;
    fs::rename(fs::path(tmp),path,error);
    if(error) {
        // Windows rename does not overwrite existing files. Cache is never
        // trusted unless it includes the precise current module fingerprints.
        fs::remove(path,error);
        error.clear();fs::rename(fs::path(tmp),path,error);
    }
    if(error)throw std::runtime_error("Could not publish recovery summary: "+error.message());
}
std::optional<std::uint64_t> candidateOffset(const json& offsets,
                                              const std::string& module,
                                              const std::string& name) {
    if(!offsets.is_object() || !offsets.contains(module) ||
       !offsets[module].is_object())return std::nullopt;
    const auto& object=offsets[module];
    if(!object.contains(name) || !object[name].is_number_unsigned())return std::nullopt;
    return object[name].get<std::uint64_t>();
}
std::optional<std::uint64_t> schemaField(const json& schema,
                                        const std::string& module,
                                        const std::string& full) {
    const auto dot=full.find('.');
    if(dot==std::string::npos || !schema.is_object() || !schema.contains(module))return std::nullopt;
    const std::string scope=full.substr(0,dot),field=full.substr(dot+1);
    const auto& root=schema[module];
    if(!root.is_object() || !root.contains("classes"))return std::nullopt;
    const auto& classes=root["classes"];
    if(!classes.is_object() || !classes.contains(scope))return std::nullopt;
    const auto& entity=classes[scope];
    if(!entity.is_object()||!entity.contains("fields"))return std::nullopt;
    const auto& fields=entity["fields"];
    if(!fields.is_object() || !fields.contains(field) || !fields[field].is_number_integer())return std::nullopt;
    const auto value=fields[field].get<std::int64_t>();
    return value>=0?std::optional<std::uint64_t>(static_cast<std::uint64_t>(value)):std::nullopt;
}
std::optional<std::uint64_t> lookup(const json& offsets,const json& schema,
                                    const std::string& module,const std::string& name,
                                    bool field) {
    if(field)return schemaField(schema,module,name);
    return candidateOffset(offsets,module,name);
}
json compareOffsetEvidence(const flux::game::OffsetProfile* profile,
                           const json& offsets,const json& schema) {
    json results=json::array();
    if(!profile)return results;
    for(const auto& item:profile->offsets) {
        const auto next=lookup(offsets,schema,item.module,item.name,
                              item.kind==flux::game::OffsetKind::FieldOffset);
        const json prev=item.value?json(*item.value):json(nullptr);
        std::string state="not_extracted";
        if(next)state=!item.value?"new_candidate":*next==*item.value?"same_candidate":"changed_candidate";
        results.push_back({{"name",item.name},{"module",item.module},
            {"kind",item.kind==flux::game::OffsetKind::FieldOffset?"field_offset":"module_rva"},
            {"previous_value",prev},{"new_candidate",next?json(*next):json(nullptr)},
            {"comparison",state},{"runtime_verified",false}});
    }
    return results;
}
// Report every documented FLUX feature dependency, not just the handful
// needed by today's active features. The native Dumper already exports all
// available schemas, so adding a feature no longer requires a new scan stage.
json featureInventory(const json& offsets,const json& schema) {
    using namespace flux::game::research;
    json out=json::object();
    for(const auto& target:kResearchTargets) {
        const auto value=lookup(offsets,schema,std::string(target.module),
                                std::string(target.name),target.schemaField);
        const std::string group(target.feature);
        if(!out.contains(group))out[group]={{"requested_fields",0},
            {"candidate_fields_found",0},{"required_fields",0},
            {"required_fields_found",0},{"runtime_verified",false},
            {"fields",json::array()}};
        auto& entry=out[group];
        entry["requested_fields"]=entry["requested_fields"].get<std::size_t>()+1;
        if(target.required)
            entry["required_fields"]=entry["required_fields"].get<std::size_t>()+1;
        if(value) {
            entry["candidate_fields_found"]=entry["candidate_fields_found"].get<std::size_t>()+1;
            if(target.required)
                entry["required_fields_found"]=entry["required_fields_found"].get<std::size_t>()+1;
        }
        entry["fields"].push_back({{"name",std::string(target.name)},
            {"module",std::string(target.module)},
            {"source",target.schemaField?"schema":"unique_signature"},
            {"required",target.required},
            {"candidate",value?json(*value):json(nullptr)},
            {"status",value?"candidate_extracted_unverified":"not_extracted"},
            {"verified",false}});
    }
    for(auto it=out.begin();it!=out.end();++it){
        auto& entry=it.value();
        const auto requested=entry["required_fields"].get<std::size_t>();
        const auto found=entry["required_fields_found"].get<std::size_t>();
        entry["discovery_status"]=found==requested?"all_required_candidates_extracted":
            found==0?"required_candidates_missing":"partial_candidates_extracted";
    }
    return out;
}
// The Dumper scans all schema classes in every supported module and saves
// raw schemas separately. Inventory their coverage in the ONE-file handoff.
json allSchemaInventory(const fs::path& directory) {
    json modules=json::object();
    if(!fs::exists(directory))return modules;
    for(const auto& entry:fs::directory_iterator(directory)){
        if(!entry.is_regular_file())continue;
        const auto filename=entry.path().filename().string();
        if(!filename.ends_with("_dll.json") || entry.file_size()>16*1024*1024)continue;
        const auto schema=readJson(entry.path());
        std::size_t classes=0,fields=0;
        if(schema.is_object())for(auto mod=schema.begin();mod!=schema.end();++mod){
            const auto& object=mod.value();
            if(!object.is_object()||!object.contains("classes")||!object["classes"].is_object())continue;
            for(auto cl=object["classes"].begin();cl!=object["classes"].end();++cl){
                ++classes;
                const auto& body=cl.value();
                if(body.is_object()&&body.contains("fields")&&body["fields"].is_object())
                    fields+=body["fields"].size();
            }
        }
        modules[filename]={{"class_count",classes},{"field_count",fields},
            {"raw_dump_file",filename},{"fields_are_candidates",true}};
    }
    return modules;
}
// Automatically surface relevant NEW schema names even if the field catalogue
// hasn't been updated. A keyword match is discovery evidence, never an offset.
json relatedSchemaFields(const json& schema){
    json findings=json::array();
    if(!schema.is_object()||!schema.contains("client.dll"))return findings;
    const auto& module=schema["client.dll"];
    if(!module.is_object()||!module.contains("classes")||!module["classes"].is_object())return findings;
    constexpr std::array<std::string_view,15> terms{{"bone","hitbox","skeleton","aim","recoil",
        "view","eye","velocity","ground","duck","observer","weapon","movement","spotted","camera"}};
    for(const auto& [klass,obj]:module["classes"].items()){
        if(!obj.is_object()||!obj.contains("fields")||!obj["fields"].is_object())continue;
        for(const auto& [field,value]:obj["fields"].items()){
            std::string lower=field;
            std::transform(lower.begin(),lower.end(),lower.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
            const bool relevant=std::any_of(terms.begin(),terms.end(),[&](std::string_view term){return lower.find(term)!=std::string::npos;});
            if(relevant && value.is_number_integer() && findings.size()<160)
                findings.push_back({{"symbol",klass+"."+field},{"candidate",value},
                    {"source","schema_keyword_match"},{"verified",false}});
        }
    }
    return findings;
}
// For long sessions preserve the first observations, first live pawns,
// on-ground state transitions, and last 64 samples. Never keep *only* the
// early samples before the player has entered a practice match.
json readJsonLines(const fs::path& path) {
    json session=nullptr,summary=nullptr;
    std::map<std::uint64_t,json> selected;
    std::deque<json> latest;
    std::ifstream input(path,std::ios::binary);
    std::string line;
    std::size_t early=0,firstPawns=0,groundTransitions=0,boneResearchFrames=0;
    std::optional<bool> previousGround;
    while(std::getline(input,line)) {
        json item;
        try {item=json::parse(line);} catch(...) {continue;}
        if(!item.is_object())continue;
        const std::string type=item.value("type",std::string{});
        if(type=="session") {session=std::move(item);continue;}
        if(type=="summary") {summary=std::move(item);continue;}
        if(type!="candidate_sample"||!item.contains("sample")||
           !item["sample"].is_number_unsigned())continue;
        const auto sequence=item["sample"].get<std::uint64_t>();
        if(early++<6)selected.emplace(sequence,item);
        if(item.contains("pawn") && item["pawn"].is_string()) {
            if(firstPawns++<48)selected.emplace(sequence,item);
            if(item.contains("on_ground_bit0") && item["on_ground_bit0"].is_boolean()) {
                const bool onGround=item["on_ground_bit0"].get<bool>();
                if(previousGround && *previousGround!=onGround && groundTransitions++<128)
                    selected.emplace(sequence,item);
                previousGround=onGround;
            }
        }
        if(item.contains("bone_pointer_search") && item["bone_pointer_search"].is_object() &&
           boneResearchFrames++<24)selected.emplace(sequence,item);
        latest.push_back(std::move(item));
        if(latest.size()>64)latest.pop_front();
    }
    for(const auto& item:latest)selected.insert_or_assign(item["sample"].get<std::uint64_t>(),item);
    json result=json::array();
    if(!session.is_null())result.push_back(session);
    for(auto& [sequence,item]:selected)result.push_back(std::move(item));
    if(!summary.is_null())result.push_back(summary);
    return result;
}
std::size_t countCandidateOffsets(const json& data) {
    std::size_t count=0;
    if(data.is_object())for(auto i=data.begin();i!=data.end();++i)
        if(i.value().is_object())for(auto j=i.value().begin();j!=i.value().end();++j)
            if(j.value().is_number_integer())++count;
    return count;
}
}

AutoDiscoveryResult autoDiscoverCandidateData(
    DWORD pid,const flux::game::InstalledGame& installed,
    const flux::game::OffsetProfile* existing,
    flux::win::Logger& log,Cancellation& cancel,bool interactiveProbe) {
    AutoDiscoveryResult result;
    try {
        const auto* client=installed.version.module("client.dll");
        const auto* engine=installed.version.module("engine2.dll");
        if(!client || !engine || client->sha256.size()!=64 || engine->sha256.size()!=64)
            throw std::runtime_error("client/engine2 fingerprints unavailable");
        const std::string build=safeBuild(installed.version.steamBuildId);
        const auto root=flux::win::moduleDirectory()/L"reports"/L"auto-recovery";
        const std::string folder="build-"+build+"-"+client->sha256.substr(0,12)+"-"+engine->sha256.substr(0,12);
        result.directory=root/fs::path(folder); // ASCII-only build/hash folder; C++20-safe path constructor.
        result.summaryPath=result.directory/L"recovery.json";
        fs::create_directories(result.directory);
        // The combined button saves Diagnosis first. Embed its snapshot in
        // the single recovery.json so the user uploads exactly one report.
        const json diagnosisSnapshot=readJson(flux::win::moduleDirectory()/L"reports"/
            (L"cs2-"+std::to_wstring(pid)+L".json"));
        status(log,"[i] Full Research catalog: "+std::to_string(flux::game::research::kResearchTargets.size())+
            " dependencies across ESP, movement, skeleton, camera, weapons and other feature groups.",Tone::Muted);
        json existingReport=readJson(result.summaryPath);
        if(existingReport.value("status",std::string{})=="candidate_capture_complete" &&
           existingReport.value("steam_build_id",std::string{})==build &&
           existingReport.value("client_sha256",std::string{})==client->sha256 &&
           existingReport.value("engine2_sha256",std::string{})==engine->sha256 &&
           fs::exists(result.directory/L"scan_report.json") &&
           fs::exists(result.directory/L"offsets.json") &&
           fs::exists(result.directory/L"modules.json")) {
            result.status="cached_candidates";result.reused=true;
            result.offsetCandidateCount=countCandidateOffsets(readJson(result.directory/L"offsets.json"));
            result.candidatesWritten=result.offsetCandidateCount>0;
            status(log,"[+] Existing read-only offset candidates match this CS2 fingerprint; reusing report.",Tone::Success);
            existingReport["diagnostic_snapshot"]=diagnosisSnapshot;
            existingReport["latest_read_only_live_research"]={{"status","sampling_in_progress"},
                {"mode",interactiveProbe?"interactive_probe":"quick_diagnosis"}};
            writeJson(result.summaryPath,existingReport);
            existingReport["bone_pointer_search_policy"]={{"status","bounded_read_only_hypotheses"},
                {"field_offsets_tested_max",49},{"transform_strides",{32,48}},
                {"translation_component_offset",16},{"scan_period_samples",20},
                {"automatic_feature_enable",false}};
            existingReport["feature_research"]=featureInventory(
                readJson(result.directory/L"offsets.json"),readJson(result.directory/L"client_dll.json"));
            existingReport["all_schema_inventory"]=allSchemaInventory(result.directory);
            existingReport["additional_schema_field_candidates"]=relatedSchemaFields(
                readJson(result.directory/L"client_dll.json"));
            const auto live=captureCandidateResearch(pid,installed,result.directory,cancel,log,interactiveProbe);
            existingReport["latest_read_only_live_research"]={{"status",live.status},
                {"file",live.jsonl.filename().string()},{"samples",live.samples},
                {"pawn_samples",live.pawnSamples},{"ground_samples",live.groundSamples},
                {"target_geometry_samples",live.geometrySamples},
                {"skeleton_transform_hypotheses",live.skeletonCandidates},
                {"bone_pointer_hypotheses",live.bonePointerCandidates},
                {"bone_search_snapshots",live.boneSearchSnapshots}};
            existingReport["latest_live_samples"]=readJsonLines(live.jsonl);
            writeJson(result.summaryPath,existingReport);
            status(log,"[i] Auto-recovery report: "+flux::win::utf8(result.summaryPath.wstring()),Tone::Muted);
            return result;
        }
        if(cancel.requested()) {result.status="cancelled";return result;}
        status(log,"[i] CS2 update detected. Running integrated native candidate discovery (read-only)...",Tone::Warning);
        status(log,"[i] Scanning all supported schemas and signatures; mapping ESP, movement, bones, camera and weapons.",Tone::Muted);
        flux::ProcessReader proc;
        if(!proc.attach(pid))throw std::runtime_error("native dumper cannot attach with read-only process permissions");
        auto modules=proc.modules();
        if(modules.empty())throw std::runtime_error("native dumper module enumeration failed");
        bool foundClient=false,foundEngine=false;
        for(const auto& mod:modules){
            if(_wcsicmp(mod.name.c_str(),L"client.dll")==0)foundClient=true;
            if(_wcsicmp(mod.name.c_str(),L"engine2.dll")==0)foundEngine=true;
        }
        if(!foundClient || !foundEngine)throw std::runtime_error("required CS2 modules disappeared before native scan");
        flux::Dumper dumper(proc,std::move(modules),result.directory);
        dumper.set_cancel_checker([&cancel]{return cancel.requested();});
        dumper.run(true,true,true);
        if(cancel.requested()) {result.status="cancelled";return result;}
        const json offsets=readJson(result.directory/L"offsets.json");
        const json schema=readJson(result.directory/L"client_dll.json");
        const json scan=readJson(result.directory/L"scan_report.json");
        const json modulesJson=readJson(result.directory/L"modules.json");
        result.offsetCandidateCount=countCandidateOffsets(offsets);
        json report={{"type","flux_auto_discovery"},{"flux_version","0.2.59.2"},
            {"status","candidate_capture_complete"},{"read_only",true},
            {"steam_build_id",build},{"client_sha256",client->sha256},
            {"engine2_sha256",engine->sha256},
            {"profile_auto_modified",false},{"gameplay_features_auto_enabled",false},
            {"new_candidate_count",result.offsetCandidateCount},
            {"prior_profile_id",existing?json(existing->profileId):json(nullptr)},
            {"prior_steam_build_id",existing?json(existing->expectedVersion.steamBuildId):json(nullptr)},
            {"offset_comparison",compareOffsetEvidence(existing,offsets,schema)},
            {"feature_research",featureInventory(offsets,schema)},
            {"all_schema_inventory",allSchemaInventory(result.directory)},
            {"additional_schema_field_candidates",relatedSchemaFields(schema)},
            {"bone_pointer_search_policy",{{"status","bounded_read_only_hypotheses"},
                {"field_offsets_tested_max",49},{"transform_strides",{32,48}},
                {"translation_component_offset",16},{"scan_period_samples",20},
                {"automatic_feature_enable",false}}},
            {"native_scan_stages",scan.value("stages",json::object())},
            {"module_count",modulesJson.is_object()?modulesJson.size():0},
            // Embedded evidence makes recovery.json the ONLY file a user needs
            // to upload after a game update. Raw files remain separately available.
            {"native_offset_candidates",offsets},
            {"native_client_schema",schema},
            {"native_scan_report",scan},
            {"native_module_inventory",modulesJson},
            {"output_files",{{"offsets","offsets.json"},{"schema","client_dll.json"},
                {"modules","modules.json"},{"signature_report","scan_report.json"},
                {"interfaces","interfaces.json"},{"buttons","buttons.json"}}},
            {"warning","All extracted offsets and bone-pointer hypotheses are unverified research evidence; no automatic gameplay activation. Bone indices require visual verification."}};
        report["diagnostic_snapshot"]=diagnosisSnapshot;
        report["latest_read_only_live_research"]={{"status","sampling_in_progress"},
            {"mode",interactiveProbe?"interactive_probe":"quick_diagnosis"}};
        writeJson(result.summaryPath,report);
        const auto live=captureCandidateResearch(pid,installed,result.directory,cancel,log,interactiveProbe);
        report["latest_read_only_live_research"]={{"status",live.status},
            {"file",live.jsonl.filename().string()},{"samples",live.samples},
            {"pawn_samples",live.pawnSamples},{"ground_samples",live.groundSamples},
            {"target_geometry_samples",live.geometrySamples},
            {"skeleton_transform_hypotheses",live.skeletonCandidates},
            {"bone_pointer_hypotheses",live.bonePointerCandidates},
            {"bone_search_snapshots",live.boneSearchSnapshots}};
        report["latest_live_samples"]=readJsonLines(live.jsonl);
        writeJson(result.summaryPath,report);
        result.status="candidate_capture_complete";result.candidatesWritten=result.offsetCandidateCount>0;
        status(log,"[+] Integrated read-only scan completed. "+std::to_string(result.offsetCandidateCount)+" global offset candidates extracted.",Tone::Success);
        status(log,"[i] Automatic candidate comparison + ESP/Bunny Hop/Skeleton research report: "+
            flux::win::utf8(result.summaryPath.wstring()),Tone::Muted);
        status(log,"[!] Original offsets.json is unchanged; newly found addresses are NOT enabled for features.",Tone::Warning);
    } catch(const std::exception& e) {
        result.status=cancel.requested()?"cancelled":"discovery_failed";
        result.detail=e.what();
        status(log,"[!] Automatic read-only discovery: "+result.detail,Tone::Warning);
    }
    return result;
}
} // namespace launcher
