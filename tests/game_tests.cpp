#include "src/game/OffsetManager.h"
#include "src/game/OffsetPreflight.h"
#include "src/game/ProbeEvents.h"
#include "src/game/EntityProjection.h"
#include "Flux_DLL/src/features/esp/EspControlledPawn.h"
#include "Flux_DLL/src/features/esp/EspPlayerFilter.h"
#include "src/game/EntityProbeDiagnostics.h"
#include "src/game/ProbeBuildGate.h"
#include "src/game/ProbeAimDiagnostics.h"
#include <nlohmann/json.hpp>
#include <array>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
using namespace flux::game;
using Json=nlohmann::json;
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
std::filesystem::path config(){
#ifdef _WIN32
    wchar_t path[32768]{};const DWORD n=GetModuleFileNameW(nullptr,path,32768);require(n>0&&n<32768,"test executable path unavailable");return std::filesystem::path(path).parent_path()/L"offsets.json";
#else
    return "offsets.json";
#endif
}
Json fixture(){
    return Json{{"schema_version",1},{"profile_id","controlled-fixture"},{"game","cs2"},{"platform","windows-x64"},
        {"game_version",{{"steam_build_id","100"},{"source_build_number",nullptr},{"modules",Json::array({
            {{"name","client.dll"},{"sha256",std::string(64,'a')},{"pe_timestamp",1},{"image_size",8192}},
            {{"name","engine2.dll"},{"sha256",std::string(64,'b')},{"pe_timestamp",1},{"image_size",8192}}
        })}}},{"offsets",Json::array({{
            {"name","fixture.health"},{"module","client.dll"},{"structure","module"},{"kind","module_rva"},{"data_type","int32"},{"value","0x100"},
            {"source",{{"url","https://example.invalid/controlled-buffer"},{"revision","synthetic-test-only"},{"method","controlled test fixture, not game data"},{"retrieved_at","2026-11-13"}}},
            {"compatibility_note","synthetic data; not a CS2 offset"},{"verification_status","unverified"},{"verified_at",nullptr},{"verification_evidence",nullptr}
        }})},{"signatures",Json::array()}};
}
OffsetProfile parse(const Json& value){OffsetProfile p;std::string error;require(parseOffsets(value.dump(),p,error),error.c_str());return p;}
struct Buffer final:ReadOnlyMemory{
    std::uint64_t base=0x100000;std::vector<std::byte> bytes=std::vector<std::byte>(8192);bool accessible=true;
    bool readable(std::uint64_t address,std::size_t count)const noexcept override{return accessible&&address>=base&&address-base<=bytes.size()&&count<=bytes.size()-(address-base);}
    bool read(std::uint64_t address,std::span<std::byte> output)const noexcept override{if(!readable(address,output.size()))return false;std::memcpy(output.data(),bytes.data()+static_cast<std::size_t>(address-base),output.size());return true;}
    void integer(std::size_t offset,std::int32_t value){std::memcpy(bytes.data()+offset,&value,sizeof(value));}
};
GameContext context(const OffsetProfile& p,const Buffer& memory){auto v=p.expectedVersion;v.instanceId="controlled-process-1";v.modules[0].base=memory.base;v.modules[1].base=0x200000;return {std::move(v),&memory};}
bool sentinel(std::span<const std::byte> bytes){if(bytes.size()!=4)return false;std::int32_t value=0;std::memcpy(&value,bytes.data(),4);return value==100;}
std::vector<std::byte> data(std::initializer_list<unsigned> list){std::vector<std::byte> result;for(auto n:list)result.push_back(static_cast<std::byte>(n));return result;}
}
std::pair<int,int> runGameTests(){
    using namespace flux::game;int passed=0,failed=0;
    auto test=[&](const char* name,const std::function<void()>& work){try{work();++passed;std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
    test("v055_probe_geometry_is_read_only_bounded_and_angle_wrapped",[]{
        using namespace flux::game::research;
        const std::array<float,3> origin{0,0,0}, east{100,0,0}, north{0,100,0};
        auto forward=probeAimGeometry(origin,east,{0,0,0});
        require(forward && std::abs(forward->distanceUnits-100.0)<0.001 &&
            forward->withinDiagnosticFov && forward->angularErrorDegrees<0.001,
            "forward reference geometry incorrect");
        auto side=probeAimGeometry(origin,north,{0,0,0});
        require(side && std::abs(side->deltaYawDegrees-90.0)<0.001 &&
            !side->withinDiagnosticFov,"lateral FOV reference incorrect");
        auto wrap=probeAimGeometry(origin,{-100,0,0},{0,-179,0});
        require(wrap && std::abs(wrap->deltaYawDegrees+1.0)<0.001 &&
            wrap->withinDiagnosticFov,"yaw seam incorrectly wraps");
        auto up=probeAimGeometry(origin,{100,0,100},{0,0,0});
        require(up && std::abs(up->pitchDegrees+45.0)<0.001,
            "diagnostic pitch convention incorrect");
        require(!probeAimGeometry(origin,origin,{0,0,0}),"zero distance accepted");
        require(!probeAimGeometry(origin,east,{0,0,0},0),"invalid diagnostic FOV accepted");
        require(!probeAimGeometry(origin,east,{1000,0,0}),"out-of-range camera pitch accepted");
        require(plausibleBoneCandidate({5,6,7}) &&
            !plausibleBoneCandidate({200001,0,0}),"bone plausibility guard incorrect");
    });
    test("esp_player_filter_all_enemy_team_and_invalid",[]{
        using flux::features::espPlayerIncluded;
        require(espPlayerIncluded(0,2,2)&&espPlayerIncluded(0,2,3),"ALL did not include both teams");
        require(!espPlayerIncluded(1,3,3)&&espPlayerIncluded(1,3,2),"ENEMY filter wrong");
        require(espPlayerIncluded(2,3,3)&&!espPlayerIncluded(2,3,2),"TEAM filter wrong");
        require(!espPlayerIncluded(3,3,2)&&!espPlayerIncluded(-1,3,3),"unknown filter not rejected");
        require(!espPlayerIncluded(0,1,2)&&!espPlayerIncluded(0,2,0),"invalid teams included");
    });
    test("probe_new_build_and_two_fingerprints_must_match",[]{
        using namespace flux::game::research;
        require(probeFingerprintMatches(kProbeSteamBuild,kProbeClientSha256,kProbeEngineSha256),
            "current diagnostic baseline rejected");
        require(!probeFingerprintMatches("26748068",kProbeClientSha256,kProbeEngineSha256),
            "previous Steam build accepted");
        require(!probeFingerprintMatches("",kProbeClientSha256,kProbeEngineSha256),
            "empty Steam build accepted");
        require(!probeFingerprintMatches(kProbeSteamBuild,"",kProbeEngineSha256),
            "empty client fingerprint accepted");
        require(!probeFingerprintMatches(kProbeSteamBuild,kProbeClientSha256,""),
            "empty engine fingerprint accepted");
        require(!probeFingerprintMatches(kProbeSteamBuild,
            "39de4a6d1881ebf9726a43ffcb1e05ce12d007750053afc52eed5a97b7d21c7d",
            kProbeEngineSha256),"previous build client accepted");
        require(!probeFingerprintMatches(kProbeSteamBuild,kProbeClientSha256,
            "0000000000000000000000000000000000000000000000000000000000000000"),
            "other engine fingerprint accepted");
    });
    test("research_inventory_is_pinned_and_never_auto_verified",[]{
        OffsetProfile profile;std::string error;require(loadOffsets(config(),profile,error),error.c_str());require(profile.offsets.size()==65&&profile.signatures.size()==3,"research inventory count mismatch");
        // The Steam build was observed in a user-provided diagnostic report;
        // that is NOT a validated fingerprint binding for these new candidates.
        require(!profile.sourceBuildNumber && profile.expectedVersion.steamBuildId=="26772654",
            "target Steam build metadata or stale engine build number");
        for (const auto& m:profile.expectedVersion.modules)
            require(m.sha256.empty() && !m.imageSize && !m.peTimestamp,
                "candidate profile incorrectly claims an installed module fingerprint");
        OffsetManager manager(profile);GameContext unknown;
        unknown.version.steamBuildId="26772654";
        std::string why;
        require(compareVersions(profile.expectedVersion,unknown.version,why)==Compatibility::Unbound,
            "user-uploaded candidates were automatically marked compatible");
        int missing=0, newlyStaged=0;
        for(const auto& d:profile.offsets){
            const bool oldA2x=d.sourceRevision=="cb01076744f3554324d76b7a4830f0fcdfde95fb";
            const bool oldUser=d.sourceRevision=="main-snapshot-2026-11-16-unpinned";
            const bool newUser=d.sourceRevision=="user-upload-2026-11-18-no-commit-sha";
            const bool nativeUser=d.sourceRevision=="user-native-scan-2026-11-19-unpinned";
            require(d.claimedStatus!="verified"&&d.verifiedDate.empty()&&(oldA2x||oldUser||newUser||nativeUser),
                "unverified provenance changed");
            if(newUser) ++newlyStaged;
            const auto r=manager.inspect(d.name,unknown);
            require(!r.address&&!manager.validatedAddress(d.name,unknown),"public listing exposed a usable address");
            if(!d.value){++missing;require(r.status==OffsetStatus::Missing,"missing definition mislabeled");}
            else require(r.status==OffsetStatus::AvailableUnverified,"unbound research definition mislabeled");
        }
        require(missing==2,"missing bone/nav definitions lost");
        require(newlyStaged==17,"expected exactly 17 unchanged original user-uploaded global candidates");
    });
    test("native_research_candidates_staged_but_never_verified",[]{
        using namespace flux::game::research;
        require(kProbeSteamBuild=="26772654" &&
            kProbeClientSha256=="9e0fd6aa19a8cb491c45ae5e9ce3d13716892a42c578e0c4911cf9c3ffaa67ee" &&
            kProbeEngineSha256=="604e3d5420023826991c7c0ac575229b39e505912f7ae0d5ea5b82900970f79e",
            "guard baseline does not match user diagnostics");
        OffsetProfile profile;std::string error;
        require(loadOffsets(config(),profile,error),error.c_str());
        require(profile.profileId=="flux-native-user-dump-20261119-build26772654-unbound",
            "stale profile ID");
        auto candidate=[&](std::string_view name){
            const auto it=std::find_if(profile.offsets.begin(),profile.offsets.end(),
                [&](const auto& d){return d.name==name;});
            require(it!=profile.offsets.end(),"expected native research candidate missing");
            return *it;
        };
        const auto rules=candidate("dwGameRules");
        const auto sensitivity=candidate("dwSensitivity");
        require(rules.value==0x2556e78 && sensitivity.value==0x2554648,
            "native scan changed offsets not staged");
        require(rules.sourceRevision=="user-native-scan-2026-11-19-unpinned" &&
            sensitivity.sourceRevision=="user-native-scan-2026-11-19-unpinned",
            "native candidate provenance missing");
        require(candidate("dwEntityList").value==0x270c680 &&
                candidate("dwLocalPlayerPawn").value==0x2557538 &&
                candidate("dwLocalPlayerController").value==0x252ed78,
            "stable entity-list research offsets modified");
        for(const auto& d:profile.offsets)
            require(d.claimedStatus!="verified" && d.verifiedDate.empty(),
                "staged source candidate promoted to verified");
    });
    test("public_repository_provenance_never_implies_verified",[]{
        auto j=fixture();
        j["offsets"][0]["source"]["url"]="https://github.com/sezzyaep/CS2-OFFSETS/blob/main/offsets.json";
        j["offsets"][0]["source"]["revision"]="main-snapshot-2026-11-16-unpinned";
        j["offsets"][0]["source"]["method"]="public offset snapshot, candidate only";
        auto profile=parse(j);
        require(profile.offsets[0].claimedStatus=="unverified","source link automatically verified offset");
        std::string error;
        j["offsets"][0]["source"]["url"]="";
        require(!parseOffsets(j.dump(),profile,error),"unattributed source allowed");
    });
    test("offset_config_round_trip_and_schema_transaction",[]{
        auto j=fixture();auto original=parse(j);auto output=original;std::string error;
        std::vector<Json> bad;auto add=[&](const std::function<void(Json&)>& change){auto v=j;change(v);bad.push_back(std::move(v));};
        add([](Json& v){v["schema_version"]="1";});add([](Json& v){v["schema_version"]=2;});add([](Json& v){v["unknown"]=1;});
        add([](Json& v){v["offsets"][0]["value"]="0x7ff123450000";});add([](Json& v){v["offsets"][0]["value"]=-1;});add([](Json& v){v["offsets"][0]["value"]="0x-1";});add([](Json& v){v["offsets"][0]["value"]="0x0";});
        add([](Json& v){v["offsets"][0]["data_type"]="guess";});add([](Json& v){v["offsets"][0]["verification_status"]="verified";});add([](Json& v){v["offsets"][0]["value"]=nullptr;});
        add([](Json& v){v["offsets"][0]["module"]="unknown.dll";});add([](Json& v){v["offsets"].push_back(v["offsets"][0]);});add([](Json& v){v["game_version"]["modules"][0]["sha256"]="bad";});
        add([](Json& v){v["offsets"][0]["source"]["retrieved_at"]="2026-02-31";});add([](Json& v){v["offsets"][0]["source"]["url"]="http://example.invalid/";});
        for(const auto& v:bad){require(!parseOffsets(v.dump(),output,error)&&output.profileId==original.profileId&&!error.empty(),"invalid config committed or error missing");}
        auto duplicate=j.dump();duplicate.insert(1,"\"schema_version\":1,");require(!parseOffsets(duplicate,output,error),"duplicate JSON key accepted");
        require(!parseOffsets(j.dump()+" trailing",output,error),"trailing bytes accepted");
        require(!parseOffsets(std::string(1024U*1024U+1,' '),output,error),"config size limit ignored");
    });
    test("offset_config_rejects_deep_and_random_malformed_documents",[]{
        OffsetProfile profile;std::string error;require(!parseOffsets(std::string(50,'[')+std::string(50,']'),profile,error),"depth limit ignored");
        std::mt19937 random(123);for(int i=0;i<3000;++i){std::string bytes;for(unsigned n=0,count=static_cast<unsigned>(random()%200U);n<count;++n)bytes+=static_cast<char>(random()&255U);(void)parseOffsets(bytes,profile,error);}
    });
    test("offset_missing_and_unsupported_version_states",[]{
        Buffer b;auto p=parse(fixture());auto c=context(p,b);OffsetManager m(p);require(m.inspect("unknown",c).status==OffsetStatus::Missing,"unknown name usable");
        c.version.steamBuildId.clear();require(m.inspect("fixture.health",c).status==OffsetStatus::UnsupportedVersion,"unknown installed build accepted");c.version.platform="linux-x64";require(m.inspect("fixture.health",c).status==OffsetStatus::UnsupportedVersion,"unsupported platform accepted");
        p.offsets[0].value.reset();m.replaceProfile(p);require(m.inspect("fixture.health",c).status==OffsetStatus::Missing,"null value accepted");
    });
    test("offset_build_and_fingerprint_mismatches_are_stale",[]{Buffer b;auto p=parse(fixture());auto c=context(p,b);OffsetManager m(p);c.version.steamBuildId="101";require(m.inspect("fixture.health",c).status==OffsetStatus::Stale,"old build accepted");c=context(p,b);c.version.modules[0].sha256=std::string(64,'c');require(m.inspect("fixture.health",c).status==OffsetStatus::Stale,"changed image accepted");});
    test("offset_requires_all_expected_module_fingerprints",[]{Buffer b;auto p=parse(fixture());auto c=context(p,b);p.expectedVersion.modules[1].sha256.clear();OffsetManager m(p);require(m.inspect("fixture.health",c).status==OffsetStatus::AvailableUnverified,"missing expected engine SHA accepted");p=parse(fixture());m.replaceProfile(p);c.version.modules.erase(c.version.modules.begin()+1);require(m.inspect("fixture.health",c).status==OffsetStatus::UnsupportedVersion,"missing observed module accepted");});
    test("preflight_rva_in_bounds_never_means_verified",[]{
        Buffer buffer; auto profile=parse(fixture());auto c=context(profile,buffer);
        const auto pre=preflightOffset(profile.offsets[0],c.version);
        require(pre.status==PreflightStatus::RvaInImage,"valid synthetic RVA not recognized");
        // Public profile lacks installed-build binding: structural bounds alone
        // must never grant semantic verification or a usable pointer.
        profile.expectedVersion.steamBuildId.clear();OffsetManager manager(profile);
        require(manager.inspect("fixture.health",c).status==OffsetStatus::AvailableUnverified,
            "in-bounds unbound RVA promoted to verified");
        require(!manager.validatedAddress("fixture.health",c),"unbound candidate usable");
    });
    test("preflight_detects_out_of_image_even_when_profile_unbound",[]{
        Buffer buffer; auto profile=parse(fixture());auto c=context(profile,buffer);
        profile.offsets[0].value=8191;profile.expectedVersion.steamBuildId.clear();
        const auto pre=preflightOffset(profile.offsets[0],c.version);
        require(pre.status==PreflightStatus::RvaOutsideImage,"out-of-bounds RVA not flagged");
        OffsetManager manager(profile);
        require(manager.inspect("fixture.health",c).status==OffsetStatus::InvalidAddress,
            "impossible RVA marked only unverified");
        require(!manager.validatedAddress("fixture.health",c),"invalid RVA usable");
    });
    test("preflight_defers_unknown_modules_and_structure_fields",[]{
        Buffer buffer; auto profile=parse(fixture());auto c=context(profile,buffer);
        auto definition=profile.offsets[0];
        definition.kind=OffsetKind::FieldOffset;
        require(preflightOffset(definition,c.version).status==PreflightStatus::FieldInstanceRequired,
            "field offset accepted without object instance");
        definition.kind=OffsetKind::ModuleRva;definition.module="unknown.dll";
        require(preflightOffset(definition,c.version).status==PreflightStatus::ModuleNotObserved,
            "absent module accepted");
        definition.value.reset();
        require(preflightOffset(definition,c.version).status==PreflightStatus::MissingValue,
            "missing value ignored");
        definition.value=0x100;definition.module="client.dll";c.version.modules[0].imageSize=0;
        require(preflightOffset(definition,c.version).status==PreflightStatus::ImageSizeUnknown,
            "zero image size accepted");
    });
    test("offset_module_bounds_and_read_protection",[]{
        Buffer b;auto p=parse(fixture());auto c=context(p,b);OffsetManager m(p);c.version.modules[0].base=0;require(m.inspect("fixture.health",c).status==OffsetStatus::InvalidAddress,"invalid base accepted");
        c=context(p,b);b.accessible=false;require(m.inspect("fixture.health",c).status==OffsetStatus::InvalidAddress,"unreadable bytes accepted");b.accessible=true;p.offsets[0].value=8191;m.replaceProfile(p);require(m.inspect("fixture.health",c).status==OffsetStatus::InvalidAddress,"straddling RVA accepted");
    });
    test("public_verified_claim_cannot_promote_an_offset",[]{auto j=fixture();j["offsets"][0]["verification_status"]="verified";j["offsets"][0]["verified_at"]="2026-11-13";j["offsets"][0]["verification_evidence"]="external claim only";Buffer b;auto p=parse(j);OffsetManager m(p);const auto c=context(p,b);require(m.inspect("fixture.health",c).status==OffsetStatus::AvailableUnverified&&!m.validatedAddress("fixture.health",c),"JSON claim granted local verification");});
    test("local_semantic_proof_required_and_rechecked",[]{Buffer b;b.integer(0x100,100);auto p=parse(fixture());auto c=context(p,b);OffsetManager m(p);std::string error;require(!m.verify("fixture.health",c,0,{},"",error),"missing verifier accepted");require(m.verify("fixture.health",c,0,sentinel,"controlled buffer sentinel=100",error),error.c_str());require(m.inspect("fixture.health",c).status==OffsetStatus::Verified&&m.validatedAddress("fixture.health",c)==b.base+0x100,"successful proof unavailable");b.integer(0x100,99);require(m.inspect("fixture.health",c).status==OffsetStatus::AvailableUnverified&&!m.validatedAddress("fixture.health",c),"failed live semantic test remained verified");});
    test("proof_is_scoped_to_process_module_base_and_profile_generation",[]{Buffer b;b.integer(0x100,100);auto p=parse(fixture());auto c=context(p,b);OffsetManager m(p);std::string error;require(m.verify("fixture.health",c,0,sentinel,"fixture proof",error),"proof rejected");auto other=c;other.version.instanceId="controlled-process-2";require(!m.validatedAddress("fixture.health",other),"proof crossed process instances");other=c;other.version.modules[0].base+=0x10;require(!m.validatedAddress("fixture.health",other),"proof crossed ASLR bases");m.replaceProfile(p);require(!m.validatedAddress("fixture.health",c),"profile reload retained proofs");});
    test("field_offsets_require_an_explicit_instance_and_checked_addition",[]{Buffer b;auto p=parse(fixture());p.offsets[0].kind=OffsetKind::FieldOffset;p.offsets[0].value=0x40;auto c=context(p,b);OffsetManager m(p);std::string error;b.integer(0xc0,100);require(m.inspect("fixture.health",c).status==OffsetStatus::AvailableUnverified,"field silently based on module");require(m.verify("fixture.health",c,b.base+0x80,sentinel,"controlled structure instance",error),error.c_str());require(m.validatedAddress("fixture.health",c,b.base+0x80)==b.base+0xc0,"field based on wrong instance");require(!m.validatedAddress("fixture.health",c,b.base+0x90),"field proof applied to another object");require(m.inspect("fixture.health",c,(std::numeric_limits<std::uint64_t>::max)()).status==OffsetStatus::InvalidAddress,"field overflow accepted");});
    test("read_and_verifier_failures_do_not_publish_addresses",[]{Buffer b;auto p=parse(fixture());auto c=context(p,b);OffsetManager m(p);std::string error;require(!m.verify("fixture.health",c,0,sentinel,"wrong sentinel",error),"wrong data verified");require(!m.verify("fixture.health",c,0,[](auto)->bool{throw std::runtime_error("fixture");},"throws",error),"throwing verifier escaped");require(!m.validatedAddress("fixture.health",c),"failed verifier published address");});
    test("canonical_user_range_and_overflow_guards",[]{std::uint64_t out=0;require(!checkedAdd(UINT64_MAX,1,out),"addition overflow accepted");require(!userAddress(0)&&!userAddress(0xffff)&&!userAddress(0x800000000000ULL)&&!userAddress(0x7fffffffffffULL,2),"invalid user range accepted");require(userAddress(0x10000,1),"minimum user range rejected");});
    test("signature_pattern_and_mask_validation",[]{Pattern p;std::string error;require(parsePattern("48 8b ?? ? 90","xx??x",p,error),"valid wildcard pattern rejected");for(const auto* bad:{"","?? ??","GG","0x48","4","123","-1"})require(!parsePattern(bad,"",p,error),"invalid token accepted");require(!parsePattern("48 ??","xx",p,error),"disagreeing mask accepted");});
    test("signature_unique_notfound_and_ambiguous_results",[]{auto bytes=data({0,0x48,0x8b,0x77,0x90,0});Signature s;s.pattern="48 8B ?? 90";auto r=resolveSignature(bytes,0x100000,s,{0x100000,0x1000});require(r.status==ScanStatus::Resolved&&r.address==0x100001,"unique match wrong");s.pattern="FF FF";require(resolveSignature(bytes,0x100000,s,{0x100000,0x1000}).status==ScanStatus::NotFound,"missing pattern matched");s.pattern="90";bytes=data({0x90,0x90});require(resolveSignature(bytes,0x100000,s,{0x100000,0x1000}).status==ScanStatus::Ambiguous,"ambiguous pattern resolved");});
    test("signature_rip_relative_positive_and_negative",[]{Signature s;s.pattern="48 8B 05 ?? ?? ?? ?? 90";s.method=ResolutionMethod::RipRelative32;s.displacementOffset=3;s.instructionSize=7;auto bytes=data({0x48,0x8b,5,0x20,0,0,0,0x90});auto r=resolveSignature(bytes,0x100000,s,{0xff000,0x3000});require(r.status==ScanStatus::Resolved&&r.address==0x100027,"positive displacement wrong");bytes[3]=std::byte{0xf0};bytes[4]=bytes[5]=bytes[6]=std::byte{0xff};r=resolveSignature(bytes,0x100000,s,{0xff000,0x3000});require(r.status==ScanStatus::Resolved&&r.address==0xffff7,"signed negative displacement wrong");});
    test("signature_resolution_rejects_truncation_and_wrong_module",[]{Signature s;s.pattern="48 8B 05 ?? ?? ?? ??";s.method=ResolutionMethod::RipRelative32;s.displacementOffset=3;s.instructionSize=7;auto bytes=data({0x48,0x8b,5,0xff,0xff,0x7f,0});require(resolveSignature(bytes,0x100000,s,{0x100000,0x1000}).status==ScanStatus::InvalidResolution,"RIP target outside module accepted");s.instructionSize=20;require(resolveSignature(bytes,0x100000,s,{0x100000,0x1000}).status==ScanStatus::InvalidResolution,"truncated instruction accepted");s.instructionSize=7;require(resolveSignature(bytes,0x100000,s,{0x200000,0x1000}).status==ScanStatus::InvalidResolution,"snapshot outside declared module accepted");});
    test("signature_addend_underflow_overflow_and_missing",[]{auto bytes=data({0x90});Signature s;s.pattern="90";s.addend=INT64_MIN;require(resolveSignature(bytes,0x10000,s,{0x10000,0x1000}).status==ScanStatus::InvalidResolution,"signed underflow accepted");s.addend=INT64_MAX;require(resolveSignature(bytes,0x10000,s,{0x10000,0x1000}).status==ScanStatus::InvalidResolution,"noncanonical addend accepted");s.pattern.clear();require(resolveSignature(bytes,0x10000,s,{0x10000,0x1000}).status==ScanStatus::Missing,"missing signature invented");});
    test("probe_events_team_switch_t_ct_t_ct",[]{
        ProbeEvents events;ProbeFrame f;f.pawnAvailable=true;f.health=100;f.team=2;
        (void)events.observe(f);
        for(unsigned team: {3U,2U,3U}) {
            f.team=team;auto messages=events.observe(f);
            require(std::any_of(messages.begin(),messages.end(),[](const auto& msg){return msg.find("[EVENT] Team:")!=std::string::npos;}),"team switch not logged");
        }
    });
    test("probe_events_damage_death_respawn",[]{
        ProbeEvents events;ProbeFrame f;f.pawnAvailable=true;f.health=100;f.team=3;(void)events.observe(f);
        f.health=41;auto out=events.observe(f);require(std::any_of(out.begin(),out.end(),[](const auto& msg){return msg.find("Damage: 100 -> 41")!=std::string::npos;}),"damage absent");
        f.health=0;out=events.observe(f);require(std::any_of(out.begin(),out.end(),[](const auto& msg){return msg.find("Player died")!=std::string::npos;}),"death absent");
        f.health=100;out=events.observe(f);require(std::any_of(out.begin(),out.end(),[](const auto& msg){return msg.find("respawned")!=std::string::npos;}),"respawn absent");
    });
    test("probe_events_repeated_stable_samples_do_not_spam",[]{
        ProbeEvents events;ProbeFrame f;f.pawnAvailable=true;f.health=100;f.team=3;f.lifeState=0;f.maxHealth=100;f.controllerAvailable=true;f.speed=0.0f;
        (void)events.observe(f);
        for(int i=0;i<50;++i) require(events.observe(f).empty(),"stable sample emitted a duplicate event");
    });
    test("probe_events_movement_has_hysteresis",[]{
        ProbeEvents events;ProbeFrame f;f.pawnAvailable=true;f.health=100;f.team=3;f.speed=0.0f;(void)events.observe(f);
        f.speed=21.0f;auto out=events.observe(f);require(std::any_of(out.begin(),out.end(),[](const auto& msg){return msg.find("started")!=std::string::npos;}),"movement start absent");
        f.speed=12.0f;require(events.observe(f).empty(),"movement deadzone jitter");
        f.speed=4.0f;out=events.observe(f);require(std::any_of(out.begin(),out.end(),[](const auto& msg){return msg.find("stopped")!=std::string::npos;}),"movement stop absent");
    });
    test("probe_events_pawn_unavailable_is_not_fake_death",[]{
        ProbeEvents events;ProbeFrame f;f.pawnAvailable=true;f.health=100;f.team=3;(void)events.observe(f);
        f={};auto out=events.observe(f);
        require(out.size()==1&&out[0].find("unavailable")!=std::string::npos,"pawn loss misclassified");
        f.pawnAvailable=true;f.health=100;f.team=3;out=events.observe(f);
        require(std::none_of(out.begin(),out.end(),[](const auto& msg){return msg.find("respawned")!=std::string::npos;}),"rejoin incorrectly reported respawn");
    });
    test("probe_events_raw_life_and_maxhealth_do_not_claim_verification",[]{
        ProbeEvents events;ProbeFrame f;f.pawnAvailable=true;f.health=100;f.team=3;f.lifeState=0;f.maxHealth=100;(void)events.observe(f);
        f.lifeState=2;f.maxHealth=110;auto out=events.observe(f);
        require(std::any_of(out.begin(),out.end(),[](const auto& msg){return msg.find("LifeState raw=2")!=std::string::npos;}),"life state event absent");
        require(std::any_of(out.begin(),out.end(),[](const auto& msg){return msg.find("MaxHealth=110")!=std::string::npos;}),"max health change absent");
        require(std::none_of(out.begin(),out.end(),[](const auto& msg){return msg.find("VERIFIED")!=std::string::npos;}),"event mislabeled a research offset verified");
    });
    test("entity_probe_stage_names_and_sentinel",[]{
        using namespace flux::game::research;
        require(stageName(EntityProbeStage::ListReadFailed)=="list_read_failed","stage label drift");
        require(stageName(EntityProbeStage::PawnHandleIndexInvalid)=="pawn_handle_index_invalid","pawn-stage label drift");
        require(stageName(EntityProbeStage::OriginImplausible)=="origin_implausible","origin-stage label drift");
        require(stageName(EntityProbeStage::Count)=="unknown_stage","sentinel counted as real stage");
    });
    test("entity_probe_first_failure_counts_and_dominant_reason",[]{
        using namespace flux::game::research;
        EntityProbeTally t;
        t.record(EntityProbeStage::ControllerChunkReadFailed);
        t.record(EntityProbeStage::ControllerChunkReadFailed);
        t.record(EntityProbeStage::PawnHandleReadFailed);
        t.record(EntityProbeStage::Accepted);
        require(t.count(EntityProbeStage::ControllerChunkReadFailed)==2,"stage count incorrect");
        require(t.count(EntityProbeStage::Accepted)==1,"accepted candidate missing");
        require(t.mostCommonFailure()==EntityProbeStage::ControllerChunkReadFailed,"dominant reason incorrect");
        require(t.count(EntityProbeStage::Count)==0,"invalid sentinel count");
    });
    test("entity_probe_session_aggregate_and_accepted_not_failure",[]{
        using namespace flux::game::research;
        EntityProbeTally a,b;
        a.record(EntityProbeStage::ListReadFailed);
        b.record(EntityProbeStage::ListReadFailed);
        b.record(EntityProbeStage::Accepted);
        a.merge(b);
        require(a.count(EntityProbeStage::ListReadFailed)==2,"aggregate lost failures");
        require(a.count(EntityProbeStage::Accepted)==1,"aggregate lost accepted candidates");
        require(a.mostCommonFailure()==EntityProbeStage::ListReadFailed,"success incorrectly dominant");
    });
    test("local_link_diagnosis_preserves_first_failed_dependency",[]{
        using namespace flux::game::research;
        LocalLinkEvidence e{};
        require(diagnoseLocalLink(e)==LocalLinkOutcome::ControllerUnavailable,"missing controller stage incorrect");
        e.controllerAvailable=true;
        require(diagnoseLocalLink(e)==LocalLinkOutcome::PawnUnavailable,"missing pawn stage incorrect");
        e.pawnAvailable=true;
        require(diagnoseLocalLink(e)==LocalLinkOutcome::ListReadFailed,"missing list stage incorrect");
        e.listReadable=true;
        require(diagnoseLocalLink(e)==LocalLinkOutcome::ListPointerInvalid,"bad list pointer stage incorrect");
        e.listValid=true;
        require(diagnoseLocalLink(e)==LocalLinkOutcome::HandleReadFailed,"handle read stage incorrect");
        e.handleReadable=true;
        require(diagnoseLocalLink(e)==LocalLinkOutcome::HandleIndexInvalid,"invalid handle stage incorrect");
        e.handleIndexValid=true;
        require(diagnoseLocalLink(e)==LocalLinkOutcome::IndexedLookupFailed,"failed entity lookup stage incorrect");
        e.indexedPawnResolved=true;
        require(diagnoseLocalLink(e)==LocalLinkOutcome::PawnPointerMismatch,"mismatched pawn stage incorrect");
        e.indexedPawnMatches=true;
        require(diagnoseLocalLink(e)==LocalLinkOutcome::ConsistentCandidate,"consistent candidate stage incorrect");
        require(localLinkName(LocalLinkOutcome::Count)=="unknown_local_link_status","invalid sentinel label incorrect");
    });
    test("local_link_diagnostics_tally_and_guidance",[]{
        using namespace flux::game::research;
        LocalLinkTally tally;
        tally.record(LocalLinkOutcome::IndexedLookupFailed);
        tally.record(LocalLinkOutcome::IndexedLookupFailed);
        tally.record(LocalLinkOutcome::PawnPointerMismatch);
        tally.record(LocalLinkOutcome::ConsistentCandidate);
        require(tally.count(LocalLinkOutcome::IndexedLookupFailed)==2,"local-link counts wrong");
        require(tally.unresolvedCount()==3,"consistent candidates incorrectly counted as unresolved");
        require(tally.mostCommonUnresolved()==LocalLinkOutcome::IndexedLookupFailed,"wrong dominant unresolved link");
        require(localLinkNextCheck(LocalLinkOutcome::IndexedLookupFailed).find("chunk/entry")!=std::string_view::npos,
            "missing actionable local-link guidance");
        require(tally.count(LocalLinkOutcome::Count)==0,"invalid sentinel was counted");
        LocalLinkTally allConsistent;
        allConsistent.record(LocalLinkOutcome::ConsistentCandidate);
        require(allConsistent.unresolvedCount()==0,"all-consistent session misclassified as unresolved");
    });
    test("entity_candidate_layout_and_handle_guards",[]{
        using namespace flux::game::research;
        require(handleToIndex(0x10021U)==0x21U,"handle index mask changed");
        require(!validHandleIndex(0) && validHandleIndex(1) && validHandleIndex(32767),"invalid entity index accepted");
        require(chunkPointerOffset(1)==0x10 && chunkPointerOffset(512)==0x18,"chunk offset candidate wrong");
        require(entryPointerOffset(1)==0x78 && entryPointerOffset(512)==0,"entry stride candidate wrong");
    });
    test("esp_v0_2_49_candidate_matches_probe_without_changing_legacy_layout",[]{
        using namespace flux::game::research;
        require(kChunkBaseOffset==0x10,"entity chunk-table offset changed");
        require(kEntryStrideCandidate==0x78,"historical ESP stride candidate changed");
        require(kReadOnlyProbeEntryStrideCandidate==0x70,"probe stride candidate changed");
        require(entryPointerOffset(1)==0x78,"historical helper unexpectedly changed");
        require(probeEntryPointerOffset(1)==0x70,"probe stride candidate mismatch");
        require(espEntryPointerOffset(1)==probeEntryPointerOffset(1),"ESP probe layout mismatch");
        require(espEntryPointerOffset(545)==33U*0x70U,"ESP pawn slot indexing incorrect");
        require(espEntryPointerOffset(512)==0,"ESP chunk boundary not masked");
        require(espEntryPointerOffset(32767)==511U*0x70U,"ESP final index arithmetic incorrect");
        require(entryPointerOffset(545)!=espEntryPointerOffset(545),
            "historical and candidate layouts unexpectedly identical");
    });
    test("bot_takeover_direct_pawn_follows_probed_bot_ownership",[]{
        using namespace flux::features;
        require(kControllingBotFieldCandidate==0x920,"bot flag offset changed");
        require(kControllerPawnAliveFieldCandidate==0x934,"controller alive flag changed");
        require(kOriginalBotControllerFieldCandidate==0x950,"bot owner offset changed");
        const auto own=chooseControlledPawn(0x110000,0x110000,0,0,1,false);
        require(own.pawn==0x110000&&own.mode==ControlledPawnMode::OwnPawn,"normal state rejected");
        require(!chooseControlledPawn(0x110000,0x110000,0,0,0,false).pawn,"dead original accepted");
        require(!chooseControlledPawn(0x330000,0x110000,0,0,1,false).pawn,"arbitrary pointer mismatch accepted");
        require(!chooseControlledPawn(0,0x110000,0,1,0,true).pawn,"no direct bot pawn accepted");
        require(!chooseControlledPawn(0x330000,0x110000,0,1,0,true).pawn,"unresolved bot pawn accepted");
        require(!chooseControlledPawn(0x330000,0x110000,0x330000,1,0,false).pawn,"missing bot controller accepted");
        require(!chooseControlledPawn(0x330000,0x110000,0x440000,1,0,true).pawn,"unrelated bot pawn accepted");
        const auto bot=chooseControlledPawn(0x330000,0x110000,0x330000,1,0,true);
        require(bot.pawn==0x330000&&bot.mode==ControlledPawnMode::BotTakeover,"live bot pawn not selected");
        const auto bot2=chooseControlledPawn(0x440000,0x110000,0x440000,1,0,true);
        require(bot2.pawn==0x440000&&bot2.mode==ControlledPawnMode::BotTakeover,"second bot takeover rejected");
        require(!chooseControlledPawn(0x330000,0x110000,0x330000,2,0,true).pawn,"invalid bot flag accepted");
        require(!chooseControlledPawn(0x330000,0x110000,0x330000,1,2,true).pawn,"invalid controller alive flag accepted");
        const auto next=chooseControlledPawn(0x110000,0x110000,0,0,1,false);
        require(next.pawn==0x110000&&next.mode==ControlledPawnMode::OwnPawn,"next round did not reset");
    });
    test("candidate_entity_layout_arithmetic_preserves_baseline",[]{
        using namespace flux::game::research;
        require(candidateChunkPointerOffset(1,0x10)==chunkPointerOffset(1),
            "baseline chunk helper changed");
        require(candidateEntryPointerOffset(545,0x78)==entryPointerOffset(545),
            "baseline entry helper changed");
        require(candidateChunkPointerOffset(545,0x10)==0x18,
            "pawn index 545 should map to next 512-entry chunk");
        require(candidateEntryPointerOffset(545,0x70)==33U*0x70U,
            "alternative 0x70 stride arithmetic incorrect");
        require(candidateEntryPointerOffset(545,0x80)==33U*0x80U,
            "alternative 0x80 stride arithmetic incorrect");
        require(candidateChunkPointerOffset(545,0x08)==0x10,
            "alternative chunk offset arithmetic incorrect");
        require(candidateChunkPointerOffset(545,0x18)==0x20,
            "alternative chunk offset arithmetic incorrect");
        require(candidateEntryPointerOffset(512,0x70)==0,
            "entry-index mask lost at chunk boundary");
    });
    test("projection_candidate_identity_matrix_center_and_boundaries",[]{
        using namespace flux::game::research;
        const std::array<float,16> m{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        auto c=projectWorld(m,{0,0,0},1920,1080);
        require(c && c->onScreen && c->x==960 && c->y==540,"center mapping incorrect");
        c=projectWorld(m,{1,1,0},1920,1080);
        require(c && c->onScreen && c->x==1920 && c->y==0,"NDC corner mapping incorrect");
        c=projectWorld(m,{2,0,0},1920,1080);
        require(c && !c->onScreen && c->x>1920,"off-screen point falsely visible");
    });
    test("projection_candidate_rejects_bad_matrix_and_dimensions",[]{
        using namespace flux::game::research;
        std::array<float,16> m{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        require(!projectWorld(m,{0,0,0},0,1080),"zero width accepted");
        m[15]=0;require(!projectWorld(m,{0,0,0},1920,1080),"zero clip w accepted");
        m[15]=-1;require(!projectWorld(m,{0,0,0},1920,1080),"behind camera accepted");
        m[15]=1;m[0]=std::numeric_limits<float>::infinity();
        require(!projectWorld(m,{0,0,0},1920,1080),"NaN/Inf matrix accepted");
    });
    std::cout<<"GAME_RESULT "<<passed<<" passed, "<<failed<<" failed\n";return {passed,failed};
}
