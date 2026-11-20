#include "../Flux_Launcher_GUI/src/backend/dumper/pattern.hpp"
#include "../Flux_Launcher_GUI/src/backend/dumper/json.hpp"
#include <algorithm>
#include <cstdint>
#include <cassert>
#include <iostream>
using namespace flux;
// Windows uses DWORD=unsigned long and (MSVC) uint32_t=unsigned int.
// Exercise the explicit conversion used in win_memory.cpp on mismatched types.
static void test_windows_pe_section_bounds(){
    using MockDword = unsigned long;
    const MockDword native_rva=0x1000UL;
    const MockDword native_virtual_size=0x3000UL;
    const MockDword native_raw_size=0x2800UL;
    const std::uint32_t module_image_size=0x2000u;
    const std::uint32_t rva=static_cast<std::uint32_t>(native_rva);
    const std::uint32_t virtual_size=static_cast<std::uint32_t>(native_virtual_size);
    const std::uint32_t raw_size=static_cast<std::uint32_t>(native_raw_size);
    std::uint32_t size=std::min(std::max(virtual_size,raw_size),std::uint32_t{32}*1024u*1024u);
    assert(rva<module_image_size);
    size=std::min(size,static_cast<std::uint32_t>(module_image_size-rva));
    assert(size==0x1000u);
}
int main(){
    test_windows_pe_section_bounds();
    const auto p=parse_pattern("488b05${'} 8b7058 eb? 8bf5 33c9 e8");
    assert(p.bytes.size()==17);
    std::vector<std::uint8_t> data(96,0xCC);
    const std::uint8_t sig[]={0x48,0x8b,0x05,0x10,0x00,0x00,0x00,0x8b,0x70,0x58,0xeb,0x07,0x8b,0xf5,0x33,0xc9,0xe8};
    for(std::size_t i=0;i<sizeof(sig);++i)data[20+i]=sig[i];
    auto hits=scan_pattern(data,p,0x1000);
    assert(hits.size()==1 && hits[0].saved.at(0)==0x1000+20+7+16);
    auto branch=parse_pattern("f6c1010f85${} 4c8b05${'} 4d85");
    assert(branch.captures.size()==1 && branch.captures.front().offset==12);
    auto imm=parse_pattern("ff81u4 4885d2");
    std::vector<std::uint8_t> d={0xff,0x81,0x20,0x21,0x00,0x00,0x48,0x85,0xd2};
    assert(scan_pattern(d,imm,0).at(0).saved.at(0)==0x2120);
    auto multi=parse_pattern("48890d${'} e9${} cc");
    assert(multi.bytes.size()==13 && multi.captures.size()==1);
    auto a=parse_pattern("0f1007 0f1147u1 0f104f10 0f114f? 0f104720 0f1187[4]");
    assert(a.captures.size()==1 && a.bytes.size()>10);
    Json j=Json::object(); j["num"]=std::uint64_t(1844674407370955ULL); j["str"]="a\"\\\n";
    j["arr"]=Json::array(); j["arr"].push(2);
    assert(j.dump().find("a\\\"\\\\\\n")!=std::string::npos);
    std::cout << "portable pattern + JSON tests passed\n";
}
