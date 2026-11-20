#include "dumper.hpp"
#ifdef _WIN32
#include <Windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <unordered_set>
namespace flux {
namespace {
// Reimplemented from the independently available MIT-licensed a2x signature definitions.
// This is a separate native Win32 implementation, NOT Rust/FFI and NOT memflow.
// Signatures are research candidates: when CS2 updates they may stop matching.
constexpr Spec specs[] = {
    {"client.dll","dwCSGOInput", "488905${'} 0f57c0 0f1105",true},
    {"client.dll","dwEntityList", "48890d${'} e9${} cc",true},
    {"client.dll","dwGameEntitySystem", "488b1d${'} 48891d[4] 4c63b3",true},
    {"client.dll","dwGameEntitySystem_highestEntityIndex","ff81u4 4885d2",false},
    {"client.dll","dwGameRules","f6c1010f85${} 4c8b05${'} 4d85",true},
    {"client.dll","dwGlobalVars","488915${'} 488942",true},
    {"client.dll","dwGlowManager","488b05${'} c3 cccccccccccccccc 8b41",true},
    {"client.dll","dwLocalPlayerController","488b05${'} 4189be",true},
    {"client.dll","dwPlantedC4","488b05${'} 4532c0 4885c0 74? 443880",true},
    {"client.dll","dwPrediction","488d05${'} c3 cccccccccccccccc 405356 4154",true},
    {"client.dll","dwSensitivity","488b05${'} 8b7058 eb? 8bf5 33c9 e8",true},
    {"client.dll","dwServerConfirmedReservation","488905${'} e8${} 4885db",true},
    {"client.dll","dwViewMatrix","488d0d${'} 48c1e006",true},
    {"client.dll","dwViewRender","488905${'} 488bc8 4885c0",true},
    {"client.dll","dwWeaponC4","488b15${'} 488b5c24? ffc0 8905${} 488bc6 488934ea 80be",true},
    {"engine2.dll","dwBuildNumber","8905${'} 488d0d${} ff15${} 488b0d",true},
    {"engine2.dll","dwNetworkGameClient","48893d${'} ff87",true},
    {"engine2.dll","dwNetworkGameClient_clientTickCount","8b81u4 c3 cccccccccccccccccc 8b81${} c3 cccccccccccccccccc 83b9",false},
    {"engine2.dll","dwNetworkGameClient_deltaTick","4c8db7u4 4c897c24",false},
    {"engine2.dll","dwNetworkGameClient_isBackgroundMap","0fb681u4 c3 cccccccccccccccc 0fb681${} c3 cccccccccccccccc 4883ec",false},
    {"engine2.dll","dwNetworkGameClient_localPlayer","428b94d3u4 5b 49ffe3 32c0 5b c3 cccccccccccccccc 4053",false},
    {"engine2.dll","dwNetworkGameClient_maxClients","8b81u4 c3????????? 8b81[4] c3????????? 8b81",false},
    {"engine2.dll","dwNetworkGameClient_serverTickCount","8b81u4 c3 cccccccccccccccccc 83b9",false},
    {"engine2.dll","dwNetworkGameClient_signOnState","448b81u4 488d0d",false},
    {"engine2.dll","dwWindowHeight","8b05${'} 8903",true},
    {"engine2.dll","dwWindowWidth","8b05${'} 8907",true},
    {"inputsystem.dll","dwInputSystem","488905${'} 33c0",true},
    {"matchmaking.dll","dwGameTypes","488d0d${'} ff90",true},
    {"soundsystem.dll","dwSoundSystem","488d0d${'} e8${} 488b0d${} [3] 4c8b82",true},
    {"soundsystem.dll","dwSoundSystem_engineViewData","0f1007 0f1147u1 0f104f10 0f114f? 0f104720 0f1187[4]",false},
};
std::string now_utc() {
    SYSTEMTIME st{};GetSystemTime(&st);
    char buf[64]{};
    sprintf_s(buf,"%04u-%02u-%02uT%02u:%02u:%02uZ",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond);
    return buf;
}
std::string lowercase(std::string s) {
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    return s;
}
std::string describe_rva(const std::uint32_t rva) {
    std::ostringstream out;out << "0x" << std::hex << std::uppercase << rva;return out.str();
}
}
void Dumper::abort_if_cancelled() const {
    if(cancel_checker_ && cancel_checker_()) throw std::runtime_error("Native candidate scan cancelled");
}
Dumper::Dumper(const ProcessReader& proc, std::vector<ModuleInfo> modules,std::filesystem::path output_dir)
: proc_(proc),output_(std::move(output_dir)) {
    for(auto &m:modules) mods_[lowercase(utf8(m.name))]=std::move(m);
}
const ModuleInfo* Dumper::module(const std::string& name) const {
    auto it=mods_.find(lowercase(name));return it==mods_.end()?nullptr:&it->second;
}
std::optional<ScanResult> Dumper::pattern(const std::string& name,const std::string& signature) {
    const auto* mod=module(name);
    if(!mod) return std::nullopt;
    auto it=code_cache_.find(name);
    if(it==code_cache_.end()) it=code_cache_.emplace(name,proc_.code_sections(*mod)).first;
    const auto pat=parse_pattern(signature);
    ScanResult result;
    for(const auto& section:it->second) {
        abort_if_cancelled();
        auto hits=scan_pattern(section.bytes,pat,section.rva,3);
        for(const auto& h:hits) {
            if(result.hits==0) {
                result.match_rva=static_cast<std::uint32_t>(section.rva+h.index);
                result.captured=h.saved;
            }
            ++result.hits;
            if(result.hits>=3) return result;
        }
    }
    return result;
}
void Dumper::offsets() {
    std::cout << "[offsets] Scanning signatures in executable sections...\n";
    std::size_t success=0;
    auto record=[&](std::string mod,std::string key,std::string status,
                    std::uint64_t value,std::size_t hits,const std::string& reason) {
        Json item=Json::object();
        item["module"]=mod;item["name"]=key;item["status"]=status;
        item["candidate_value"]=status=="candidate" ? Json(value) : Json(nullptr);
        item["matches"]=std::uint64_t(hits);item["reason"]=reason;
        diagnostics_.push(std::move(item));
        if(status=="candidate") {
            offset_values_[mod][key]=static_cast<std::uint32_t>(value);
            ++success;
            std::cout << "  [+] " << mod << " " << key << " = " << describe_rva(static_cast<std::uint32_t>(value)) << " (candidate)\n";
        }
    };
    for(const auto& s:specs) {
        abort_if_cancelled();
        if(!module(s.module)) {
            record(s.module,s.name,"module_missing",0,0,"module not loaded");continue;
        }
        try {
            auto found=pattern(s.module,s.signature);
            if(!found || !found->hits) {record(s.module,s.name,"no_match",0,0,"signature did not match executable sections");continue;}
            if(found->hits!=1) {record(s.module,s.name,"ambiguous",0,found->hits,"multiple signature matches; deliberately not choosing an arbitrary candidate");continue;}
            if(found->captured.empty()) {record(s.module,s.name,"no_capture",0,1,"signature did not capture a value");continue;}
            const auto v=found->captured.front();
            if(s.value_in_module && v>=module(s.module)->image_size) {
                record(s.module,s.name,"outside_image",0,1,"captured RVA is outside the observed module");continue;
            }
            record(s.module,s.name,"candidate",v,1,"unique pattern hit; data semantics not independently verified");
        } catch(const std::exception& err) {
            record(s.module,s.name,"invalid_signature",0,0,err.what());
        }
    }
    // Derived offsets: same parent/child relationship as the upstream scanner.
    struct Derived {const char* parent;const char* name;const char* signature;};
    constexpr Derived derived[]={
        {"dwCSGOInput","dwViewAngles","f2420f108428u4"},
        {"dwPrediction","dwLocalPlayerPawn","4c39b6u4 74? 4488be"},
    };
    for(auto d:derived) {
        abort_if_cancelled();
        const auto parent=offset_values_["client.dll"].find(d.parent);
        if(parent==offset_values_["client.dll"].end()) {
            record("client.dll",d.name,"parent_unavailable",0,0,"required parent offset absent");continue;
        }
        auto found=pattern("client.dll",d.signature);
        if(!found || !found->hits || found->captured.empty()) {
            record("client.dll",d.name,"no_match",0,found?found->hits:0,"derived field signature not found");continue;
        }
        if(found->hits>1) {
            record("client.dll",d.name,"ambiguous",0,found->hits,"derived field signature matched multiple times");continue;
        }
        const auto value=std::uint64_t(parent->second)+found->captured[0];
        if(value>=module("client.dll")->image_size) {
            record("client.dll",d.name,"outside_image",0,1,"derived RVA outside client.dll");continue;
        }
        record("client.dll",d.name,"candidate",value,1,"derived from parent and independently matched field signature");
    }
    // Upstream's fixed sensitivity subfield value; dependency is still a candidate.
    if(offset_values_["client.dll"].count("dwSensitivity")) {
        record("client.dll","dwSensitivity_sensitivity","candidate",0x58,1,
               "fixed field offset derived from upstream signature callback; not independently verified");
    } else {
        record("client.dll","dwSensitivity_sensitivity","parent_unavailable",0,0,
               "dwSensitivity global signature was not resolved");
    }
    // This is a heuristic comparison, not proof of either address's meaning.
    auto& client=offset_values_["client.dll"];
    if(client.count("dwEntityList") && client.count("dwGameEntitySystem")) {
        stages_["entity_list_offset_agrees_with_game_entity_system"]=
            client.at("dwEntityList")==client.at("dwGameEntitySystem");
    }
    Json values=Json::object();
    for(const auto& [mod,entries]:offset_values_) {
        for(const auto& [name,value]:entries) values[mod][name]=value;
    }
    write("offsets.json",values);
    stages_["offset_signatures_found"]=std::uint64_t(success);
    stages_["offset_signatures_total"]=std::uint64_t(std::size(specs)+std::size(derived)+1);
    stages_["offsets"]=success?"candidate_data_written":"no_reliable_signature_matches";
}

std::vector<std::uint64_t> Dumper::hash_elements(std::uint64_t base,std::size_t max_elements) const {
    std::vector<std::uint64_t> result;
    std::unordered_set<std::uint64_t> seen_nodes;
    std::unordered_set<std::uint64_t> seen_objects;
    // CUtlTSHash: 0x60-byte pool followed by 256 buckets, each 0x18 bytes.
    for(unsigned bucket=0;bucket<256 && result.size()<max_elements;++bucket) {
        abort_if_cancelled();
        for(unsigned list=0;list<2;++list) {
            const auto head=proc_.get<std::uint64_t>(base+0x60+bucket*0x18+0x8+list*0x8);
            if(!head) continue;
            std::uint64_t node=*head;
            for(unsigned i=0;i<512 && node && result.size()<max_elements;++i) {
                if(!seen_nodes.insert(node).second) break;
                const auto next=proc_.get<std::uint64_t>(node+0x8);
                const auto data=proc_.get<std::uint64_t>(node+0x10);
                if(!next || !data) break;
                if(*data && seen_objects.insert(*data).second) result.push_back(*data);
                node=*next;
            }
        }
    }
    return result;
}
void Dumper::schema() {
    std::cout << "[schema] Inspecting Source 2 SchemaSystem...\n";
    const auto* mod=module("schemasystem.dll");
    if(!mod) { stages_["schemas"]="schemasystem.dll not loaded";return; }
    auto found=pattern("schemasystem.dll","4c8d35${'} 0f2845");
    if(!found || found->hits!=1 || found->captured.empty()) {
        stages_["schemas"]="schema pattern missing or ambiguous";return;
    }
    const std::uint64_t sys=mod->base+found->captured.front();
    const auto registrations=proc_.get<std::int32_t>(sys+0x280);
    const auto count=proc_.get<std::int32_t>(sys+0x190);
    const auto vector=proc_.get<std::uint64_t>(sys+0x198);
    if(!registrations || *registrations<=0 || !count || *count<1 || *count>512 || !vector || !*vector) {
        stages_["schemas"]="schema vector layout check failed";return;
    }
    std::size_t total_classes=0,total_enums=0,total_scopes=0;
    for(int i=0;i<*count;++i) {
        abort_if_cancelled();
        const auto scope=proc_.get<std::uint64_t>(*vector+std::uint64_t(i)*8);
        if(!scope || !*scope) continue;
        std::string name=proc_.cstring(*scope+8,256);
        if(name.empty() || name.size()>128 || name.find(".dll")==std::string::npos) continue;
        // Scope names are untrusted process data; restrict generated output filenames.
        if(std::any_of(name.begin(),name.end(),[](unsigned char c){
             return !(std::isalnum(c) || c=='.' || c=='_' || c=='-'); })) continue;
        Json root=Json::object();
        Json& body=root[name];
        body["classes"]=Json::object();
        body["enums"]=Json::object();
        std::size_t scope_classes=0,scope_enums=0;
        const auto class_ptrs=hash_elements(*scope+0x560);
        for(const auto cls:class_ptrs) {
            abort_if_cancelled();
            const auto nameptr=proc_.get<std::uint64_t>(cls+0x8);
            if(!nameptr) continue;
            const std::string class_name=proc_.cstring(*nameptr,256);
            if(class_name.empty() || class_name.size()>180) continue;
            const auto field_count=proc_.get<std::int16_t>(cls+0x24);
            const auto fields_ptr=proc_.get<std::uint64_t>(cls+0x30);
            if(!field_count || *field_count<0 || *field_count>1000 || !fields_ptr) continue;
            Json c=Json::object();c["fields"]=Json::object();c["metadata"]=Json::array();c["parent"]=Json(nullptr);
            if(auto base=proc_.get<std::uint64_t>(cls+0x40);base && *base) {
                if(auto ptr=proc_.get<std::uint64_t>(*base+0x18);ptr && *ptr) {
                    if(auto parent_nameptr=proc_.get<std::uint64_t>(*ptr+0x10);parent_nameptr && *parent_nameptr) {
                        auto parent_name=proc_.cstring(*parent_nameptr,192);
                        if(!parent_name.empty()) c["parent"]=parent_name;
                    }
                }
            }
            if(*fields_ptr) {
                for(int f=0;f<*field_count;++f) {
                    const auto entry=*fields_ptr+std::uint64_t(f)*0x20;
                    const auto field_nameptr=proc_.get<std::uint64_t>(entry);
                    const auto offset=proc_.get<std::int32_t>(entry+0x10);
                    if(!field_nameptr || !offset || *offset<0 || *offset>0x100000) continue;
                    const auto field_name=proc_.cstring(*field_nameptr,192);
                    if(field_name.empty() || field_name.size()>128) continue;
                    c["fields"][field_name]=*offset;
                    schema_fields_[name][class_name][field_name]=static_cast<std::uint32_t>(*offset);
                }
            }
            if(auto num_meta=proc_.get<std::int16_t>(cls+0x26);num_meta && *num_meta>=0 && *num_meta<=256) {
                if(auto meta=proc_.get<std::uint64_t>(cls+0x48);meta && *meta) {
                    for(int m=0;m<*num_meta;++m) {
                        auto m_name=proc_.get<std::uint64_t>(*meta+std::uint64_t(m)*0x10);
                        if(!m_name || !*m_name) continue;
                        auto n=proc_.cstring(*m_name,128);
                        if(n.empty()) continue;
                        Json item=Json::object();item["name"]=n;item["type"]="Unknown";
                        c["metadata"].push(item);
                    }
                }
            }
            body["classes"][class_name]=std::move(c);
            ++scope_classes;
        }
        const auto enum_ptrs=hash_elements(*scope+0x1DD0);
        for(const auto en:enum_ptrs) {
            auto nm=proc_.get<std::uint64_t>(en+0x8);
            auto count_e=proc_.get<std::uint16_t>(en+0x1C);
            auto align=proc_.get<std::uint8_t>(en+0x19);
            auto size=proc_.get<std::uint8_t>(en+0x18);
            auto members_ptr=proc_.get<std::uint64_t>(en+0x20);
            if(!nm || !count_e || !align || !size || !members_ptr || *count_e>8192) continue;
            auto enum_name=proc_.cstring(*nm,192);
            if(enum_name.empty()) continue;
            Json e=Json::object();e["alignment"]=*align;
            e["type"]="uint"+std::to_string(*size*8);
            e["members"]=Json::object();
            if(*members_ptr) for(unsigned n=0;n<*count_e;++n) {
                auto addr=*members_ptr+std::uint64_t(n)*0x20;
                auto nm_ptr=proc_.get<std::uint64_t>(addr);
                auto val=proc_.get<std::uint64_t>(addr+8);
                if(!nm_ptr || !val) continue;
                const auto member=proc_.cstring(*nm_ptr,192);
                if(!member.empty()) e["members"][member]=static_cast<std::int64_t>(*val);
            }
            body["enums"][enum_name]=std::move(e);
            ++scope_enums;
        }
        if(!scope_classes && !scope_enums) continue;
        schemas_[name]=root;
        write(safe_identifier(name.substr(0,name.size()-4))+"_dll.json",root);
        total_classes+=scope_classes;total_enums+=scope_enums;++total_scopes;
        std::cout << "  [+] "<<name<<": "<<scope_classes<<" classes, "<<scope_enums<<" enums\n";
    }
    stages_["schemas"]=total_scopes?"candidate_schema_data_written":"no_scopes_resolved";
    stages_["schema_scopes"]=std::uint64_t(total_scopes);
    stages_["schema_classes"]=std::uint64_t(total_classes);
    stages_["schema_enums"]=std::uint64_t(total_enums);
    stages_["schema_warning"]="Best-effort CUtlTSHash traversal; memory layouts may vary and uncommitted pools may be omitted";
}

void Dumper::interfaces() {
    std::cout << "[interfaces] Enumerating CreateInterface exports...\n";
    Json result=Json::object();
    std::size_t count=0;
    for(const auto& [name,mod]:mods_) {
        abort_if_cancelled();
        if(name.size()<4 || name.substr(name.size()-4)!=".dll") continue;
        auto exp=proc_.export_rva(mod,"CreateInterface");
        if(!exp) continue;
        std::uint64_t ip=mod.base+*exp;
        // Typical exported stub may begin with a jmp to real code.
        for(int n=0;n<3;++n) {
            const auto first=proc_.get<std::uint8_t>(ip);
            if(!first || *first!=0xe9) break;
            const auto newip=proc_.resolve_rip(ip);
            if(!newip || *newip<mod.base || *newip>=mod.base+mod.image_size) break;
            ip=*newip;
        }
        auto list_address=proc_.resolve_rip(ip);
        if(!list_address) continue;
        auto list_head=proc_.get<std::uint64_t>(*list_address);
        if(!list_head) continue;
        std::uint64_t reg=*list_head;
        std::unordered_set<std::uint64_t> seen;
        for(int i=0;i<512 && reg && seen.insert(reg).second;++i) {
            auto fn=proc_.get<std::uint64_t>(reg);
            auto name_ptr=proc_.get<std::uint64_t>(reg+8);
            auto next=proc_.get<std::uint64_t>(reg+16);
            if(!fn || !name_ptr || !next) break;
            auto interface_name=proc_.cstring(*name_ptr,128);
            if(!interface_name.empty() && interface_name.size()<100) {
                auto instance=proc_.resolve_rip(*fn);
                if(instance && *instance>=mod.base && *instance<mod.base+mod.image_size) {
                    result[name][interface_name]=std::uint64_t(*instance-mod.base);
                    ++count;
                }
            }
            reg=*next;
        }
    }
    write("interfaces.json",result);
    stages_["interfaces"]=count?"candidate_interface_data_written":"no_interfaces_resolved";
    stages_["interface_count"]=std::uint64_t(count);
    std::cout << "  [i] "<<count<<" candidate interfaces\n";
}
void Dumper::buttons() {
    std::cout << "[buttons] Looking for input button registry...\n";
    Json result=Json::object();
    auto m=module("client.dll");
    if(!m) { stages_["buttons"]="client.dll missing";return; }
    const auto matched=pattern("client.dll","488b15${'} 4885d2 74? 488b02 4885c0");
    if(!matched || matched->hits!=1 || matched->captured.empty()) {
        stages_["buttons"]="button list signature missing or ambiguous";return;
    }
    auto head=proc_.get<std::uint64_t>(m->base+matched->captured[0]);
    if(!head) {stages_["buttons"]="button list head unreadable";return;}
    std::uint64_t cur=*head;
    std::unordered_set<std::uint64_t> visited;
    std::size_t count=0;
    for(int i=0;i<512 && cur && visited.insert(cur).second;++i) {
        auto n_ptr=proc_.get<std::uint64_t>(cur+8);
        auto next=proc_.get<std::uint64_t>(cur+0x88);
        if(!n_ptr || !next) break;
        auto n=proc_.cstring(*n_ptr,32);
        const auto state=cur+0x30;
        if(!n.empty() && state>=m->base && state<m->base+m->image_size) {
            result[n]=std::uint64_t(state-m->base);++count;
        }
        cur=*next;
    }
    write("buttons.json",result);
    stages_["buttons"]=count?"candidate_button_data_written":"no_buttons_resolved";
    stages_["button_count"]=std::uint64_t(count);
}
std::string Dumper::safe_identifier(std::string s) {
    for(char &c:s) if(!std::isalnum(static_cast<unsigned char>(c)) && c!='_') c='_';
    if(s.empty() || std::isdigit(static_cast<unsigned char>(s[0]))) s="x_"+s;
    return s;
}
void Dumper::write(const std::string& file,const Json& data) const {write(file,data.dump());}
void Dumper::write(const std::string& file,const std::string& contents) const {
    std::ofstream out(output_/file,std::ios::binary);
    if(!out) throw std::runtime_error("could not open output file: "+file);
    out<<contents;
    if(!out) throw std::runtime_error("could not write output file: "+file);
}
void Dumper::write_headers() const {
    std::ostringstream o;
    o<<"// Generated by Flux Native CS2 Dumper. Offsets are RESEARCH CANDIDATES.\n#pragma once\n#include <cstddef>\nnamespace flux_cs2_dumper { namespace offsets {\n";
    for(const auto& [module,entries]:offset_values_) {
        o<<"namespace "<<safe_identifier(module)<<" {\n";
        for(const auto& [key,val]:entries) {
            o<<"inline constexpr std::ptrdiff_t "<<safe_identifier(key)<<" = "<<describe_rva(val)<<";\n";
        }
        o<<"}\n";
    }
    o<<"}} // namespace flux_cs2_dumper::offsets\n";
    write("offsets.hpp",o.str());
    for(const auto& [mod,classes]:schema_fields_) {
        auto stem=safe_identifier(mod.substr(0,mod.size()-4))+"_dll";
        std::ostringstream h;
        h<<"// Generated by Flux Native CS2 Dumper. Schema fields are RESEARCH CANDIDATES.\n#pragma once\n#include <cstddef>\nnamespace flux_cs2_dumper { namespace schemas { namespace "<<stem<<" {\n";
        for(const auto& [class_name,fields]:classes) {
            h<<"namespace "<<safe_identifier(class_name)<<" {\n";
            for(const auto& [name,val]:fields) h<<"inline constexpr std::ptrdiff_t "<<safe_identifier(name)<<" = "<<describe_rva(val)<<";\n";
            h<<"}\n";
        }
        h<<"}}} // namespaces\n";
        write(stem+".hpp",h.str());
    }
}
void Dumper::run(bool do_schemas,bool do_interfaces,bool do_buttons) {
    std::filesystem::create_directories(output_);
    Json modules=Json::object();
    for(const auto& [name,mod]:mods_) {
        abort_if_cancelled();
        Json entry=Json::object();
        entry["base_address"]=hex64(mod.base);
        entry["image_size"]=mod.image_size;
        if(name=="client.dll" || name=="engine2.dll" || name=="schemasystem.dll")
            entry["sha256_on_disk"]=sha256_file(mod.path);
        modules[name]=entry;
    }
    write("modules.json",modules);
    stages_["read_only"] = true;
    stages_["output_compatibility"]="candidate, best-effort; not a complete or tested port of a2x";
    abort_if_cancelled();
    offsets();
    abort_if_cancelled();
    if(do_schemas) schema(); else stages_["schemas"]="disabled";
    abort_if_cancelled();
    if(do_interfaces) interfaces();else stages_["interfaces"]="disabled";
    abort_if_cancelled();
    if(do_buttons) buttons();else stages_["buttons"]="disabled";
    abort_if_cancelled();
    write_headers();
    Json report=Json::object();
    report["tool"]="Flux Native CS2 Dumper";
    report["version"]="0.1.0";
    report["utc_timestamp"]=now_utc();
    report["pid"]=std::uint64_t(proc_.pid());
    report["candidate_warning"]="A signature match does NOT independently verify the runtime semantics of an offset";
    report["stages"]=stages_;
    report["signature_results"]=diagnostics_;
    write("scan_report.json",report);
    std::cout << "[done] Output directory: "<< output_.string()<<"\n";
}
}
#endif
