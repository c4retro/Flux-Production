#include "Offsets.h"
#include <nlohmann/json.hpp>
#include <charconv>
#include <fstream>
#include <set>
#include <stdexcept>
#include <chrono>

namespace flux::game {
namespace {
using Json = nlohmann::json;
constexpr std::size_t maxBytes = 1024U*1024U;
void check(bool condition, const char* error) { if (!condition) throw std::runtime_error(error); }
void keys(const Json& j, std::initializer_list<std::string_view> allowed) {
    check(j.is_object(), "expected an object");
    for (auto i=j.begin(); i!=j.end(); ++i) {
        bool found=false; for (auto name:allowed) if (name==i.key()) {found=true;break;}
        if (!found) throw std::runtime_error("unknown offset configuration property: "+i.key());
    }
}
std::string text(const Json& j, const char* key, bool nullable=false) {
    const auto& v=j.at(key); if (nullable && v.is_null()) return {};
    check(v.is_string(), "metadata must be a string (or permitted null)");
    auto s=v.get<std::string>(); check(s.size()<=2048 && (nullable || !s.empty()), "empty or oversized metadata");
    for (const char c : s) check(c>=32 && c<127, "metadata must be printable ASCII");
    return s;
}
std::uint64_t number(const Json& j) {
    check(j.is_number_integer() && !j.is_boolean(), "expected unsigned integer");
    if (j.is_number_unsigned()) return j.get<std::uint64_t>();
    const auto n=j.get<std::int64_t>(); check(n>=0,"negative integer rejected"); return static_cast<std::uint64_t>(n);
}
std::uint64_t hex(const Json& j) {
    check(j.is_string(), "offset value must be a 0x hex string or null"); const auto s=j.get<std::string>();
    check(s.size()>=3 && s.size()<=18 && s.substr(0,2)=="0x", "invalid offset hex string");
    std::uint64_t n=0; const auto r=std::from_chars(s.data()+2,s.data()+s.size(),n,16);
    check(r.ec==std::errc{} && r.ptr==s.data()+s.size(), "invalid/overflowing offset hex value"); return n;
}
DataType dataType(const std::string& s) {
    if(s=="pointer64")return DataType::Pointer64;
    if(s=="function")return DataType::Function;
    if(s=="int32")return DataType::Int32;
    if(s=="uint32")return DataType::UInt32;
    if(s=="uint8")return DataType::UInt8;
    if(s=="uint16")return DataType::UInt16;
    if(s=="float32")return DataType::Float32;
    if(s=="vec2")return DataType::Vec2;
    if(s=="vec3")return DataType::Vec3;
    if(s=="matrix4x4")return DataType::Matrix4x4;
    if(s=="handle32")return DataType::Handle32;
    if(s=="opaque")return DataType::Opaque;
    throw std::runtime_error("unsupported data_type");
}
bool date(const std::string& s) {
    if(s.size()!=10 || s[4]!='-' || s[7]!='-')return false;
    for(std::size_t i=0;i<s.size();++i)if(i!=4 && i!=7 && (s[i]<'0'||s[i]>'9'))return false;
    const auto year=std::stoi(s.substr(0,4)),month=std::stoi(s.substr(5,2)),day=std::stoi(s.substr(8,2));
    return year>0 && std::chrono::year_month_day{std::chrono::year{year},std::chrono::month{static_cast<unsigned>(month)},std::chrono::day{static_cast<unsigned>(day)}}.ok();
}
}
std::size_t typeSize(DataType t) noexcept {
    switch(t){case DataType::Pointer64:case DataType::Function:return 8;case DataType::Vec2:return 8;case DataType::Vec3:return 12;case DataType::Matrix4x4:return 64;case DataType::UInt16:return 2;case DataType::UInt8:case DataType::Opaque:return 1;default:return 4;}
}
bool parseOffsets(std::string_view json, OffsetProfile& output, std::string& error) {
    try {
        check(json.size()<=maxBytes,"offsets.json exceeds 1 MiB limit");
        std::vector<std::set<std::string>> objects; std::size_t nodes=0;
        auto callback=[&](int depth,Json::parse_event_t event,Json& value){
            check(depth<=32 && ++nodes<=50000,"offset JSON nesting/node limit exceeded");
            if(event==Json::parse_event_t::object_start)objects.emplace_back();
            if(event==Json::parse_event_t::key)check(!objects.empty() && objects.back().insert(value.get<std::string>()).second,"duplicate JSON property");
            if(event==Json::parse_event_t::object_end)objects.pop_back();
            return true;
        };
        const Json j=Json::parse(json.begin(),json.end(),callback);
        keys(j,{"schema_version","profile_id","game","platform","game_version","offsets","signatures"});
        check(number(j.at("schema_version"))==1,"unsupported offset schema_version");
        OffsetProfile profile; profile.profileId=text(j,"profile_id");
        profile.expectedVersion.game=text(j,"game"); profile.expectedVersion.platform=text(j,"platform");
        const auto& v=j.at("game_version"); keys(v,{"steam_build_id","modules","source_build_number"});
        profile.expectedVersion.steamBuildId=text(v,"steam_build_id",true);
        if(!profile.expectedVersion.steamBuildId.empty())for(const char c:profile.expectedVersion.steamBuildId)check(c>='0'&&c<='9',"invalid Steam build ID");
        check(v.at("source_build_number").is_null() || v.at("source_build_number").is_number_integer(),"source build number must be integer/null");
        if(!v.at("source_build_number").is_null()){profile.sourceBuildNumber=number(v.at("source_build_number"));check(*profile.sourceBuildNumber<=0x7fffffffULL,"invalid source build number");}
        check(v.at("modules").is_array() && v.at("modules").size()<=32,"invalid module inventory");
        std::set<std::string> modules;
        for(const auto& m:v.at("modules")){
            keys(m,{"name","sha256","pe_timestamp","image_size"}); ModuleInfo module;
            module.name=text(m,"name"); check(modules.insert(module.name).second,"duplicate module");
            module.sha256=text(m,"sha256",true); check(module.sha256.empty()||validSha256(module.sha256),"invalid module SHA256");
            const auto stamp=m.at("pe_timestamp").is_null()?0:number(m.at("pe_timestamp"));check(stamp<=0xffffffffULL,"invalid PE timestamp");module.peTimestamp=static_cast<std::uint32_t>(stamp);
            module.imageSize=m.at("image_size").is_null()?0:number(m.at("image_size"));check(module.imageSize<=0xffffffffULL,"invalid image size");
            profile.expectedVersion.modules.push_back(std::move(module));
        }
        check(j.at("offsets").is_array()&&j.at("offsets").size()<=1024,"invalid offset inventory");
        std::set<std::string> names;
        for(const auto& o:j.at("offsets")){
            keys(o,{"name","module","structure","kind","data_type","value","source","compatibility_note","verification_status","verified_at","verification_evidence"});
            OffsetDefinition d; d.name=text(o,"name");check(names.insert(d.name).second,"duplicate offset name");
            d.module=text(o,"module");check(modules.contains(d.module),"offset references undeclared module");d.structure=text(o,"structure");
            const auto kind=text(o,"kind");check(kind=="module_rva"||kind=="field_offset"||kind=="layout_constant","unknown offset kind");
            d.kind=kind=="module_rva"?OffsetKind::ModuleRva:(kind=="field_offset"?OffsetKind::FieldOffset:OffsetKind::LayoutConstant);d.type=dataType(text(o,"data_type"));
            if(!o.at("value").is_null()) {d.value=hex(o.at("value"));const auto limit=d.kind==OffsetKind::ModuleRva?0xffffffffULL:0x100000ULL;check(*d.value<=limit,"offset is out of allowed range");check(d.kind!=OffsetKind::ModuleRva||*d.value!=0,"zero module RVA rejected");}
            const auto& s=o.at("source");keys(s,{"url","revision","method","retrieved_at"});
            d.sourceUrl=text(s,"url");check(d.sourceUrl.starts_with("https://"),"source URL must use https");d.sourceRevision=text(s,"revision");d.discoveryMethod=text(s,"method");d.retrievedDate=text(s,"retrieved_at");check(date(d.retrievedDate),"invalid retrieval date");
            d.compatibilityNote=text(o,"compatibility_note");d.claimedStatus=text(o,"verification_status");
            check(d.claimedStatus=="unverified"||d.claimedStatus=="verified"||d.claimedStatus=="missing","unknown verification status");
            check((d.claimedStatus=="missing")==!d.value.has_value(),"missing status must correspond to null value");
            d.verifiedDate=text(o,"verified_at",true);d.verificationEvidence=text(o,"verification_evidence",true);
            if(d.claimedStatus=="verified")check(date(d.verifiedDate)&&!d.verificationEvidence.empty(),"claimed verification needs date and evidence; runtime proof is still required");
            else check(d.verifiedDate.empty()&&d.verificationEvidence.empty(),"unverified entry cannot claim verification evidence");
            profile.offsets.push_back(std::move(d));
        }
        check(j.at("signatures").is_array()&&j.at("signatures").size()<=128,"invalid signature inventory");names.clear();
        for(const auto& s:j.at("signatures")){
            keys(s,{"name","module","section","pattern","mask","resolution","displacement_offset","instruction_size","addend","expected_type","source_url","source_revision"});
            Signature d;d.name=text(s,"name");check(names.insert(d.name).second,"duplicate signature name");d.module=text(s,"module");check(modules.contains(d.module),"signature module unavailable");d.section=text(s,"section");
            d.pattern=text(s,"pattern",true);d.mask=text(s,"mask",true);d.expectedType=text(s,"expected_type");check(d.expectedType=="module_address"||d.expectedType=="code_address","unsupported signature result type");
            const auto method=text(s,"resolution");check(method=="match_address"||method=="rip_relative_32","unsupported resolution method");d.method=method=="rip_relative_32"?ResolutionMethod::RipRelative32:ResolutionMethod::MatchAddress;
            const auto displacement=number(s.at("displacement_offset")),instruction=number(s.at("instruction_size"));check(displacement<=512&&instruction<=512,"signature instruction bounds exceeded");d.displacementOffset=static_cast<std::uint32_t>(displacement);d.instructionSize=static_cast<std::uint32_t>(instruction);
            check(s.at("addend").is_number_integer(),"signature addend must be an integer");
            if(s.at("addend").is_number_unsigned())check(s.at("addend").get<std::uint64_t>()<=0x7fffffffffffffffULL,"signature addend overflow");
            d.addend=s.at("addend").get<std::int64_t>();d.sourceUrl=text(s,"source_url");d.sourceRevision=text(s,"source_revision");
            if(!d.pattern.empty()){Pattern p;std::string why;check(parsePattern(d.pattern,d.mask,p,why),"invalid signature pattern/mask");}
            else check(d.mask.empty(),"missing signature must have null/empty mask");
            profile.signatures.push_back(std::move(d));
        }
        output=std::move(profile);error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
bool loadOffsets(const std::filesystem::path& path,OffsetProfile& output,std::string& error){
    std::ifstream input(path,std::ios::binary);if(!input){error="offsets.json unavailable: "+path.string();return false;}
    std::string bytes(maxBytes+1,'\0');input.read(bytes.data(),static_cast<std::streamsize>(bytes.size()));
    if(input.bad()){error="offset configuration read failed";return false;}bytes.resize(static_cast<std::size_t>(input.gcount()));
    return parseOffsets(bytes,output,error);
}
}
