#include "src/game/OffsetManager.h"
#include "Shared/Types/Settings.h"
#include "src/game/OffsetPreflight.h"
#include "src/game/EntityProjection.h"
#include "Flux_DLL/src/features/esp/EspControlledPawn.h"
#include "Flux_DLL/src/features/esp/EspPlayerFilter.h"
#include "Flux_DLL/src/features/aim/AimRuntimeAcquisition.h"
#include "Flux_DLL/src/features/aim/AimObservedBindings.h"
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
    std::uint64_t base=0x100000;std::vector<std::byte> bytes=std::vector<std::byte>(8192);bool accessible=true;mutable std::size_t reads=0;
    bool readable(std::uint64_t address,std::size_t count)const noexcept override{return accessible&&address>=base&&address-base<=bytes.size()&&count<=bytes.size()-(address-base);}
    bool read(std::uint64_t address,std::span<std::byte> output)const noexcept override{++reads;if(!readable(address,output.size()))return false;std::memcpy(output.data(),bytes.data()+static_cast<std::size_t>(address-base),output.size());return true;}
    void integer(std::size_t offset,std::int32_t value){std::memcpy(bytes.data()+offset,&value,sizeof(value));}
    template<class T> void put(std::size_t offset,const T& value){std::memcpy(bytes.data()+offset,&value,sizeof(value));}
};
GameContext context(const OffsetProfile& p,const Buffer& memory){auto v=p.expectedVersion;v.instanceId="controlled-process-1";v.modules[0].base=memory.base;v.modules[1].base=0x200000;return {std::move(v),&memory};}
bool sentinel(std::span<const std::byte> bytes){if(bytes.size()!=4)return false;std::int32_t value=0;std::memcpy(&value,bytes.data(),4);return value==100;}
std::vector<std::byte> data(std::initializer_list<unsigned> list){std::vector<std::byte> result;for(auto n:list)result.push_back(static_cast<std::byte>(n));return result;}
}
std::pair<int,int> runGameTests(){
    using namespace flux::game;int passed=0,failed=0;
    auto test=[&](const char* name,const std::function<void()>& work){try{work();++passed;std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
    test("esp_player_filter_all_enemy_team_and_invalid",[]{
        using flux::features::espPlayerIncluded;
        require(espPlayerIncluded(0,2,2)&&espPlayerIncluded(0,2,3),"ALL did not include both teams");
        require(!espPlayerIncluded(1,3,3)&&espPlayerIncluded(1,3,2),"ENEMY filter wrong");
        require(espPlayerIncluded(2,3,3)&&!espPlayerIncluded(2,3,2),"TEAM filter wrong");
        require(!espPlayerIncluded(3,3,2)&&!espPlayerIncluded(-1,3,3),"unknown filter not rejected");
        require(!espPlayerIncluded(0,1,2)&&!espPlayerIncluded(0,2,0),"invalid teams included");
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
    test("offset_config_accepts_function_module_rva", []{
        auto j=fixture();
        auto functionEntry=j["offsets"][0];
        functionEntry["name"]="client.RenderSmokes";
        functionEntry["data_type"]="function";
        functionEntry["value"]="0x180";
        j["offsets"].push_back(functionEntry);

        auto profile=parse(j);
        require(profile.offsets.size()==2,"function RVA entry was not parsed");
        require(profile.offsets[1].type==DataType::Function,
                "function RVA data type changed during parse");
        require(profile.offsets[1].kind==OffsetKind::ModuleRva,
                "function RVA kind changed during parse");
        require(profile.offsets[1].value && *profile.offsets[1].value==0x180,
                "function RVA value changed during parse");
        require(typeSize(profile.offsets[1].type)==8,
                "function RVA type size must match x64 code address size");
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
    test("layout_constant_profile_kind_is_value_not_address",[]{
        auto j=fixture();auto constant=j["offsets"][0];
        constant["name"]="CModelState.bone_joint_stride";constant["kind"]="layout_constant";
        constant["data_type"]="uint32";constant["value"]="0x20";j["offsets"].push_back(constant);
        auto profile=parse(j);require(profile.offsets[1].kind==OffsetKind::LayoutConstant,"layout_constant kind did not parse");
        Buffer memory;auto c=context(profile,memory);OffsetManager manager(profile);std::string reason;
        const auto value=manager.layoutConstant("CModelState.bone_joint_stride",c,reason);
        require(value&&*value==0x20&&reason.empty(),"exact-build layout constant unavailable");
        require(manager.inspect("CModelState.bone_joint_stride",c).status==OffsetStatus::AvailableUnverified,
            "layout constant was treated as a process address");
        std::string verifyError;require(!manager.verify("CModelState.bone_joint_stride",c,0,sentinel,"not an address",verifyError),
            "layout constant accepted address verification");
        require(!manager.validatedAddress("CModelState.bone_joint_stride",c),"layout constant published a process address");
        c.version.steamBuildId="101";require(!manager.layoutConstant("CModelState.bone_joint_stride",c,reason),
            "layout constant crossed build identity");
    });
    test("aim_runtime_offset_extraction_requires_explicit_layout_constants",[]{
        using namespace flux::features::aim;auto j=fixture();
        auto add=[&](const char* name,const char* kind,const char* type,const char* value){
            auto e=j["offsets"][0];e["name"]=name;e["kind"]=kind;e["data_type"]=type;e["value"]=value;j["offsets"].push_back(e);
        };
        add("dwLocalPlayerPawn","module_rva","pointer64","0x110");
        add("dwLocalPlayerController","module_rva","pointer64","0x120");
        add("dwEntityList","module_rva","pointer64","0x130");
        add("dwViewAngles","module_rva","vec3","0x140");
        add("C_BaseEntity.m_iHealth","field_offset","int32","0x08");
        add("C_BaseEntity.m_iTeamNum","field_offset","uint8","0x10");
        add("CCSPlayerController.m_hPlayerPawn","field_offset","handle32","0x20");
        add("CCSPlayerController.m_bControllingBot","field_offset","uint8","0x24");
        add("CCSPlayerController.m_bPawnIsAlive","field_offset","uint8","0x25");
        add("CCSPlayerController.m_hOriginalControllerOfCurrentPawn","field_offset","handle32","0x28");
        add("C_BaseEntity.m_pGameSceneNode","field_offset","pointer64","0x30");
        add("CGameSceneNode.m_vecAbsOrigin","field_offset","vec3","0x40");
        add("C_BaseModelEntity.m_vecViewOffset","field_offset","vec3","0x50");
        add("CSkeletonInstance.m_modelState","field_offset","opaque","0x60");
        add("CModelState.m_ModelName","field_offset","pointer64","0x68");
        add("CModelState.bone_array","field_offset","opaque","0x80");
        add("CModelState.bone_joint_stride","layout_constant","uint32","0x20");
        add("CModelState.bone_joint_position_offset","layout_constant","uint32","0x0");
        add("C_BasePlayerPawn.m_hController","field_offset","handle32","0x1338");
        add("C_CSPlayerPawn.m_entitySpottedState","field_offset","opaque","0x22d8");
        add("EntitySpottedState_t.m_bSpotted","field_offset","uint8","0x8");
        add("EntitySpottedState_t.m_bSpottedByMask","field_offset","opaque","0xc");
        auto profile=parse(j);AimRuntimeOffsets out;std::string error;
        require(extractAimRuntimeOffsets(profile,out,error),error.c_str());
        require(out.boneStride==0x20&&out.bonePositionOffset==0,"aim runtime layout constants changed");
        auto broken=profile;for(auto& e:broken.offsets)if(e.name=="CModelState.bone_joint_stride")e.value.reset();
        const auto before=out;require(!extractAimRuntimeOffsets(broken,out,error),"missing bone stride was accepted");
        AimVisibilityOffsets visibility;
        require(extractAimVisibilityOffsets(profile,visibility,error),error.c_str());
        require(visibility.controllerHandle==0x1338 && visibility.spottedState==0x22d8 &&
                visibility.spotted==0x8 && visibility.spottedByMask==0xc,
                "visibility offsets parsed incorrectly");
        const std::array<std::uint32_t,2> mask{0x80000002u,0x00000004u};
        require(spottedMaskBit(mask,1),"low-word spotted bit missing");
        require(spottedMaskBit(mask,31),"low-word high spotted bit missing");
        require(spottedMaskBit(mask,34),"high-word spotted bit missing");
        require(!spottedMaskBit(mask,33),"unset spotted bit reported set");
        require(!spottedMaskBit(mask,64),"out-of-range spotted bit accepted");
        require(out.boneStride==before.boneStride,"failed extraction partially modified output");
    });
    test("aim_visibility_uses_owner_observed_slot_minus_one_bit",[]{
        using namespace flux::features::aim;
        Buffer memory;
        AimVisibilityOffsets offsets;
        offsets.controllerHandle=0x20;
        offsets.spottedState=0x100;
        offsets.spotted=0x8;
        offsets.spottedByMask=0xc;

        const std::uint64_t pawn=memory.base+0x400;
        std::array<std::uint32_t,2> mask{1u,0u};
        memory.put(0x400+0x100+0xc,mask);

        bool visible=false;
        require(readAimLocalVisibility(memory,offsets,1,pawn,visible) && visible,
            "owner-observed slot-1 visibility bit was not accepted");

        mask={2u,0u};
        memory.put(0x400+0x100+0xc,mask);
        require(readAimLocalVisibility(memory,offsets,1,pawn,visible) && !visible,
            "wrong slot bit was accepted instead of slot-1");

        mask={0u,1u};
        memory.put(0x400+0x100+0xc,mask);
        require(readAimLocalVisibility(memory,offsets,33,pawn,visible) && visible,
            "slot-1 mapping failed across the 32-bit mask boundary");

        require(!readAimLocalVisibility(memory,offsets,0,pawn,visible),
            "zero controller slot was accepted");
        require(!readAimLocalVisibility(memory,offsets,65,pawn,visible),
            "out-of-range controller slot was accepted");
    });

    test("aim_runtime_bone_reader_materializes_only_explicit_binding",[]{
        using namespace flux::features;using namespace flux::features::aim;Buffer memory;
        const std::uint64_t boneArray=memory.base+0x400;SemanticVec3 head{100.0f,200.0f,72.0f},chest{100.0f,200.0f,48.0f};
        memory.put(0x400+6*0x20,head);memory.put(0x400+4*0x20,chest);
        SemanticBoneBinding binding;require(binding.bind(SemanticBone::Head,6)&&binding.bind(SemanticBone::Chest,4),
            "semantic binding fixture failed");
        SemanticSkeleton skeleton;require(readBoundSemanticSkeleton(memory,boneArray,0x20,0,binding,{100.0f,200.0f,0.0f},skeleton),
            "valid bounded bone array rejected");
        require(skeleton.find(SemanticBone::Head)&&skeleton.find(SemanticBone::Head)->position.z==72.0f,
            "head bone position changed");
        const auto before=skeleton;require(!readBoundSemanticSkeleton(memory,boneArray,8,0,binding,{100.0f,200.0f,0.0f},skeleton),
            "undersized bone stride accepted");
        require(skeleton.find(SemanticBone::Head)&&skeleton.find(SemanticBone::Head)->position.z==
            before.find(SemanticBone::Head)->position.z,"failed bone read partially modified output");
    });
    test("aim_runtime_model_name_reader_is_bounded_and_atomic",[]{
        using namespace flux::features::aim;
        Buffer memory;
        const std::string valid="characters/models/player/test_player.vmdl";
        std::memcpy(memory.bytes.data()+0x500,valid.c_str(),valid.size()+1);
        std::string output="old";
        memory.reads=0;
        require(readBoundedAimModelName(memory,memory.base+0x500,output)&&output==valid,
            "valid bounded model name rejected");
        require(memory.reads==1,
            "bounded model name reader regressed to multiple process reads");

        std::fill(memory.bytes.begin()+0x600,memory.bytes.begin()+0x600+384,std::byte{'a'});
        const auto before=output;
        require(!readBoundedAimModelName(memory,memory.base+0x600,output),
            "unterminated model name accepted");
        require(output==before,"failed model-name read partially modified output");

        const std::array<unsigned char,8> bad{{'x','.', 'v','m','d','l',1,0}};
        std::memcpy(memory.bytes.data()+0x800,bad.data(),bad.size());
        require(!readBoundedAimModelName(memory,memory.base+0x800,output),
            "control byte in model name accepted");
    });
    test("owner_observed_aim_bindings_are_exact_build_and_model_scoped",[]{
        using namespace flux::features;
        using namespace flux::features::aim;
        flux::game::OffsetProfile profile;
        profile.sourceBuildNumber=kOwnerObservedAimSourceBuild;
        profile.expectedVersion.steamBuildId=std::string(kOwnerObservedAimSteamBuild);

        std::array<RuntimeModelBinding,2> bindings{};
        std::string error;
        require(buildOwnerObservedAimBindings(profile,bindings,error),error.c_str());
        require(bindings[0].modelName==kPhoenixModel&&bindings[1].modelName==kSasModel,
            "owner-observed model identities changed");
        for(const auto& binding:bindings){
            require(binding.binding.sourceIndex(SemanticBone::Head)==7,
                "owner-observed Head index changed");
            require(binding.binding.sourceIndex(SemanticBone::Neck)==12,
                "owner-observed Neck index changed");
            require(binding.binding.sourceIndex(SemanticBone::Pelvis)==20,
                "owner-observed Pelvis index changed");
            require(binding.binding.sourceIndex(SemanticBone::Chest)==kInvalidBoneIndex,
                "ambiguous chest observation was incorrectly promoted");
            require(binding.binding.sourceIndex(SemanticBone::LeftHip)==kInvalidBoneIndex&&
                    binding.binding.sourceIndex(SemanticBone::RightHip)==kInvalidBoneIndex,
                "upper-leg observations were incorrectly promoted as hips");
        }

        auto wrong=profile;
        wrong.sourceBuildNumber=kOwnerObservedAimSourceBuild+1;
        const auto before=bindings;
        require(!buildOwnerObservedAimBindings(wrong,bindings,error),
            "owner-observed binding crossed Source build");
        require(bindings[0].modelName==before[0].modelName&&
                bindings[0].binding.sourceIndex(SemanticBone::Head)==7,
            "failed owner-observed binding changed output");

        wrong=profile;
        wrong.expectedVersion.steamBuildId="27215355";
        require(!buildOwnerObservedAimBindings(wrong,bindings,error),
            "owner-observed binding crossed Steam build");
    });
    test("aim_runtime_selection_respects_live_fov_degrees",[]{
        using namespace flux::features;
        using namespace flux::features::aim;
        AimRuntimeFrame frame;
        frame.eye={0.0f,0.0f,0.0f};
        frame.view={0.0f,0.0f};
        frame.localTeam=2;
        frame.targetCount=1;
        frame.targets[0].stableId=9;
        frame.targets[0].team=3;
        frame.targets[0].enemy=true;
        require(frame.targets[0].skeleton.set(
            SemanticBone::Head,7,{100.0f,10.0f,0.0f}),
            "live-FOV fixture failed");
        TargetSelection selected;
        require(!selectFromAimRuntimeFrame(
            frame,{SemanticBone::Head,5.0f,true,false},selected),
            "5-degree FOV accepted a roughly 5.7-degree target");
        require(selectFromAimRuntimeFrame(
            frame,{SemanticBone::Head,10.0f,true,false},selected)&&
            selected.stableId==9,
            "10-degree FOV rejected a roughly 5.7-degree target");
    });
    test("aim_players_all_accepts_same_team_without_accepting_dead_targets",[]{
        using namespace flux::features;
        using namespace flux::features::aim;
        AimRuntimeFrame frame;
        frame.eye={0.0f,0.0f,0.0f};
        frame.view={0.0f,0.0f};
        frame.localTeam=2;
        frame.targetCount=1;
        frame.targets[0].stableId=11;
        frame.targets[0].team=2;
        frame.targets[0].enemy=false;
        require(frame.targets[0].skeleton.set(
            SemanticBone::Head,7,{100.0f,0.0f,0.0f}),
            "same-team Aim Players fixture failed");

        TargetSelection selected;
        require(!selectFromAimRuntimeFrame(
            frame,{SemanticBone::Head,25.0f,true,false},selected),
            "ENEMY policy accepted same-team target");
        require(selectFromAimRuntimeFrame(
            frame,{SemanticBone::Head,25.0f,false,false},selected) &&
            selected.stableId==11,
            "ALL policy rejected same-team target");
    });
    test("aim_players_team_accepts_same_team_and_rejects_enemy",[]{
        using namespace flux::features;
        using namespace flux::features::aim;

        SemanticSkeleton sameSkeleton;
        SemanticSkeleton enemySkeleton;
        require(sameSkeleton.set(SemanticBone::Head,7,{100.0f,0.0f,0.0f}) &&
                enemySkeleton.set(SemanticBone::Head,7,{90.0f,0.0f,0.0f}),
            "TEAM Aim Players skeleton fixture failed");

        std::array<TargetCandidate,2> candidates{{
            {21,&sameSkeleton,true,false,true},
            {22,&enemySkeleton,true,true,true}
        }};

        TargetSelectionPolicy teamPolicy{
            SemanticBone::Head,25.0f,false,true
        };
        teamPolicy.teamOnly=true;

        TargetSelection selected;
        require(selectBestTarget(
                    {0.0f,0.0f,0.0f},{0.0f,0.0f},
                    candidates,teamPolicy,selected) &&
                selected.stableId==21,
            "TEAM Aim Players did not choose same-team target");

        candidates[0].alive=false;
        require(!selectBestTarget(
                    {0.0f,0.0f,0.0f},{0.0f,0.0f},
                    candidates,teamPolicy,selected),
            "TEAM Aim Players accepted enemy target when no teammate was eligible");

        require(flux::aimPlayerIncluded(flux::kAimPlayersEnemy,2,3) &&
                !flux::aimPlayerIncluded(flux::kAimPlayersEnemy,2,2) &&
                flux::aimPlayerIncluded(flux::kAimPlayersAll,2,2) &&
                flux::aimPlayerIncluded(flux::kAimPlayersAll,2,3) &&
                flux::aimPlayerIncluded(flux::kAimPlayersTeam,2,2) &&
                !flux::aimPlayerIncluded(flux::kAimPlayersTeam,2,3),
            "three-way Aim Players relation helper changed");
    });
    test("aim_runtime_slot_filter_rejects_out_of_range_before_scan",[]{
        using namespace flux::features::aim;
        struct DummyMemory final : flux::game::ReadOnlyMemory {
            bool readable(std::uint64_t,std::size_t) const noexcept override { return false; }
            bool read(std::uint64_t,std::span<std::byte>) const noexcept override { return false; }
        } memory;
        flux::game::OffsetProfile profile;
        RuntimeModelBinding binding;
        binding.modelName="agents/models/tm_phoenix/tm_phoenix.vmdl";
        require(binding.binding.bind(flux::features::SemanticBone::Head,7),
            "slot-filter binding fixture failed");
        flux::game::GameContext context;
        context.memory=&memory;
        AimRuntimeFrame frame;
        std::string error;
        require(!acquireAimRuntimeFrame(
            context,profile,std::span<const RuntimeModelBinding>(&binding,1),
            frame,error,65),
            "out-of-range targeted slot was accepted");
        require(error=="aim-runtime requested slot is outside bounded player range",
            "out-of-range targeted slot failed for the wrong reason");
    });
    test("aim_lock_retention_does_not_reapply_acquisition_fov",[]{
        using namespace flux::features::aim;
        const Vec3 eye{0.0f,0.0f,0.0f};
        const Vec3 head{100.0f,10.0f,0.0f};
        Angles desired;
        CandidateScore score;
        require(scoreCandidate(
            eye,{0.0f,0.0f},head,10.0f,7,desired,score),
            "initial target inside acquisition FOV was rejected");

        // After acquisition the same target is still geometrically valid even
        // when manual view movement puts it far outside the original FOV.
        Angles retained;
        require(computeAimAngles(eye,head,retained),
            "locked-target angle computation failed after acquisition");
        CandidateScore movedScore;
        Angles movedDesired;
        require(!scoreCandidate(
            eye,{0.0f,90.0f},head,10.0f,7,movedDesired,movedScore),
            "fixture no longer proves moved view is outside acquisition FOV");
        require(std::abs(retained.yaw-desired.yaw)<0.001f,
            "retained target angle changed without target movement");
    });
    test("aim_runtime_selection_keeps_unknown_visibility_fail_closed",[]{
        using namespace flux::features;using namespace flux::features::aim;AimRuntimeFrame frame;
        frame.eye={0.0f,0.0f,0.0f};frame.view={0.0f,0.0f};frame.localTeam=2;frame.targetCount=1;
        frame.targets[0].stableId=7;frame.targets[0].team=3;frame.targets[0].enemy=true;
        require(frame.targets[0].skeleton.set(SemanticBone::Head,6,{100.0f,0.0f,0.0f}),"runtime selection fixture failed");
        TargetSelection selected;require(!selectFromAimRuntimeFrame(frame,{SemanticBone::Head,30.0f,true,true},selected),
            "unknown visibility passed visibility-check policy");
        require(selectFromAimRuntimeFrame(frame,{SemanticBone::Head,30.0f,true,false},selected)&&selected.stableId==7,
            "visibility-disabled policy failed valid target");
    });
    test("signature_pattern_and_mask_validation",[]{Pattern p;std::string error;require(parsePattern("48 8b ?? ? 90","xx??x",p,error),"valid wildcard pattern rejected");for(const auto* bad:{"","?? ??","GG","0x48","4","123","-1"})require(!parsePattern(bad,"",p,error),"invalid token accepted");require(!parsePattern("48 ??","xx",p,error),"disagreeing mask accepted");});
    test("signature_unique_notfound_and_ambiguous_results",[]{auto bytes=data({0,0x48,0x8b,0x77,0x90,0});Signature s;s.pattern="48 8B ?? 90";auto r=resolveSignature(bytes,0x100000,s,{0x100000,0x1000});require(r.status==ScanStatus::Resolved&&r.address==0x100001,"unique match wrong");s.pattern="FF FF";require(resolveSignature(bytes,0x100000,s,{0x100000,0x1000}).status==ScanStatus::NotFound,"missing pattern matched");s.pattern="90";bytes=data({0x90,0x90});require(resolveSignature(bytes,0x100000,s,{0x100000,0x1000}).status==ScanStatus::Ambiguous,"ambiguous pattern resolved");});
    test("signature_rip_relative_positive_and_negative",[]{Signature s;s.pattern="48 8B 05 ?? ?? ?? ?? 90";s.method=ResolutionMethod::RipRelative32;s.displacementOffset=3;s.instructionSize=7;auto bytes=data({0x48,0x8b,5,0x20,0,0,0,0x90});auto r=resolveSignature(bytes,0x100000,s,{0xff000,0x3000});require(r.status==ScanStatus::Resolved&&r.address==0x100027,"positive displacement wrong");bytes[3]=std::byte{0xf0};bytes[4]=bytes[5]=bytes[6]=std::byte{0xff};r=resolveSignature(bytes,0x100000,s,{0xff000,0x3000});require(r.status==ScanStatus::Resolved&&r.address==0xffff7,"signed negative displacement wrong");});
    test("signature_resolution_rejects_truncation_and_wrong_module",[]{Signature s;s.pattern="48 8B 05 ?? ?? ?? ??";s.method=ResolutionMethod::RipRelative32;s.displacementOffset=3;s.instructionSize=7;auto bytes=data({0x48,0x8b,5,0xff,0xff,0x7f,0});require(resolveSignature(bytes,0x100000,s,{0x100000,0x1000}).status==ScanStatus::InvalidResolution,"RIP target outside module accepted");s.instructionSize=20;require(resolveSignature(bytes,0x100000,s,{0x100000,0x1000}).status==ScanStatus::InvalidResolution,"truncated instruction accepted");s.instructionSize=7;require(resolveSignature(bytes,0x100000,s,{0x200000,0x1000}).status==ScanStatus::InvalidResolution,"snapshot outside declared module accepted");});
    test("signature_addend_underflow_overflow_and_missing",[]{auto bytes=data({0x90});Signature s;s.pattern="90";s.addend=INT64_MIN;require(resolveSignature(bytes,0x10000,s,{0x10000,0x1000}).status==ScanStatus::InvalidResolution,"signed underflow accepted");s.addend=INT64_MAX;require(resolveSignature(bytes,0x10000,s,{0x10000,0x1000}).status==ScanStatus::InvalidResolution,"noncanonical addend accepted");s.pattern.clear();require(resolveSignature(bytes,0x10000,s,{0x10000,0x1000}).status==ScanStatus::Missing,"missing signature invented");});
    test("bot_takeover_direct_pawn_follows_probed_bot_ownership",[]{
        using namespace flux::features;
        // Bot-control field addresses now come from the generated offsets.json
        // profile. This unit test covers only the pure selection logic.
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
