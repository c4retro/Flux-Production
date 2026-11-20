#include "win_memory.hpp"
#ifdef _WIN32
#include <bcrypt.h>
#include <algorithm>
#include <cstring>
#include <array>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_set>
#pragma comment(lib, "bcrypt.lib")
namespace flux {
namespace {
struct ScopedHandle {
    HANDLE h;
    explicit ScopedHandle(HANDLE h) : h(h) {}
    ~ScopedHandle() { if(h!=INVALID_HANDLE_VALUE && h) CloseHandle(h); }
};
}
ProcessReader::~ProcessReader() { if (handle_) CloseHandle(handle_); }
bool ProcessReader::attach(DWORD pid) {
    if (handle_) { CloseHandle(handle_); handle_=nullptr; }
    pid_=0;
    handle_=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if(!handle_) return false;
    pid_=pid;
    return true;
}
bool ProcessReader::read(std::uint64_t addr, void* buf, std::size_t size) const {
    if (!handle_ || !buf || !addr || !size || addr > std::numeric_limits<std::uintptr_t>::max()) return false;
    SIZE_T got = 0;
    return ReadProcessMemory(handle_, reinterpret_cast<LPCVOID>(static_cast<std::uintptr_t>(addr)),
                             buf, size, &got) && got==size;
}
std::string ProcessReader::cstring(std::uint64_t addr, std::size_t limit) const {
    if(!addr || limit == 0 || limit>1024) return {};
    std::string out; out.reserve(limit);
    // Read in short segments, so strings at page boundaries do not invalidate an entire read.
    for (std::size_t offset=0;offset<limit;++offset) {
        char c=0;
        if (!read(addr+offset,&c,1)) return {};
        if (c=='\0') break;
        if (static_cast<unsigned char>(c)<32 && c!='\t') return {};
        out.push_back(c);
    }
    return out;
}
DWORD ProcessReader::find_pid(const std::wstring& process_name) {
    ScopedHandle ss(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if(ss.h==INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W p{};p.dwSize=sizeof(p);
    if(!Process32FirstW(ss.h,&p)) return 0;
    do { if(_wcsicmp(p.szExeFile, process_name.c_str())==0) return p.th32ProcessID; }
    while(Process32NextW(ss.h,&p));
    return 0;
}
std::vector<ModuleInfo> ProcessReader::modules() const {
    std::vector<ModuleInfo> out;
    for(int attempt=0;attempt<4;++attempt) {
        ScopedHandle ss(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid_));
        if(ss.h==INVALID_HANDLE_VALUE) { if(GetLastError()==ERROR_BAD_LENGTH) continue; return out; }
        MODULEENTRY32W m{};m.dwSize=sizeof(m);
        if(!Module32FirstW(ss.h,&m)) return out;
        do {
            ModuleInfo v;
            v.name=m.szModule; v.path=m.szExePath;
            v.base=reinterpret_cast<std::uint64_t>(m.modBaseAddr);
            v.image_size=m.modBaseSize;
            out.push_back(std::move(v));
        } while(Module32NextW(ss.h,&m));
        return out;
    }
    return out;
}
std::vector<SectionImage> ProcessReader::code_sections(const ModuleInfo& mod) const {
    std::vector<SectionImage> sections;
    auto dos=get<IMAGE_DOS_HEADER>(mod.base);
    if(!dos || dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 || dos->e_lfanew>0x2000) return sections;
    auto nt=get<IMAGE_NT_HEADERS64>(mod.base+static_cast<std::uint64_t>(dos->e_lfanew));
    if(!nt || nt->Signature!=IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC
        || nt->FileHeader.NumberOfSections>96 || nt->FileHeader.NumberOfSections==0) return sections;
    const std::uint64_t table=mod.base+static_cast<std::uint32_t>(dos->e_lfanew)
          + offsetof(IMAGE_NT_HEADERS64,OptionalHeader) + nt->FileHeader.SizeOfOptionalHeader;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i) {
        auto sh=get<IMAGE_SECTION_HEADER>(table+i*sizeof(IMAGE_SECTION_HEADER));
        if(!sh || !(sh->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        // Windows PE fields use DWORD (unsigned long in MSVC); std::uint32_t is
        // unsigned int. Normalize the types before std::min/std::max deduction.
        const std::uint32_t rva=static_cast<std::uint32_t>(sh->VirtualAddress);
        const std::uint32_t virtual_size=static_cast<std::uint32_t>(sh->Misc.VirtualSize);
        const std::uint32_t raw_size=static_cast<std::uint32_t>(sh->SizeOfRawData);
        std::uint32_t size=std::min(std::max(virtual_size,raw_size),std::uint32_t{32}*1024u*1024u);
        if(rva>=mod.image_size || size==0) continue;
        size=std::min(size,static_cast<std::uint32_t>(mod.image_size-rva));
        SectionImage section;
        section.rva=rva;
        section.name.assign(reinterpret_cast<const char*>(sh->Name), strnlen_s(reinterpret_cast<const char*>(sh->Name),8));
        section.bytes.assign(size,0);
        // Do not abort on individually inaccessible memory pages.
        for(std::size_t offset=0;offset<size;offset+=0x1000) {
            const auto count=std::min<std::size_t>(0x1000,size-offset);
            read(mod.base+rva+offset,section.bytes.data()+offset,count);
        }
        sections.push_back(std::move(section));
    }
    return sections;
}
std::optional<std::uint32_t> ProcessReader::export_rva(const ModuleInfo& module,const char* symbol) const {
    auto dos=get<IMAGE_DOS_HEADER>(module.base);
    if(!dos || dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 || dos->e_lfanew>0x2000) return std::nullopt;
    auto nt=get<IMAGE_NT_HEADERS64>(module.base+static_cast<std::uint64_t>(dos->e_lfanew));
    if(!nt || nt->Signature!=IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC) return std::nullopt;
    const auto dir=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if(!dir.VirtualAddress || dir.VirtualAddress>=module.image_size) return std::nullopt;
    auto exp=get<IMAGE_EXPORT_DIRECTORY>(module.base+dir.VirtualAddress);
    if(!exp || exp->NumberOfNames>65536 || exp->NumberOfFunctions>65536) return std::nullopt;
    for(std::uint32_t i=0;i<exp->NumberOfNames;++i) {
        const auto name_rva=get<std::uint32_t>(module.base+exp->AddressOfNames+i*4);
        if(!name_rva || *name_rva>=module.image_size) continue;
        if(cstring(module.base+*name_rva,128)!=symbol) continue;
        const auto ordinal=get<std::uint16_t>(module.base+exp->AddressOfNameOrdinals+i*2);
        if(!ordinal || *ordinal>=exp->NumberOfFunctions) return std::nullopt;
        const auto fn=get<std::uint32_t>(module.base+exp->AddressOfFunctions+*ordinal*4);
        if(!fn || *fn>=module.image_size) return std::nullopt;
        // Forwarded exports are strings in the export directory, not executable code.
        if(*fn>=dir.VirtualAddress && *fn<dir.VirtualAddress+dir.Size) return std::nullopt;
        return fn;
    }
    return std::nullopt;
}
std::optional<std::uint64_t> ProcessReader::resolve_rip(std::uint64_t ip) const {
    std::uint8_t bytes[7]{};
    if(!read(ip,bytes,sizeof(bytes))) return std::nullopt;
    // RIP-relative lea/mov instructions frequently used by Source 2.
    int displacement_at=-1;
    if(bytes[0]==0x48 && (bytes[1]==0x8b || bytes[1]==0x8d || bytes[1]==0x89)) displacement_at=3;
    else if(bytes[0]==0x4c && (bytes[1]==0x8b || bytes[1]==0x8d || bytes[1]==0x89)) displacement_at=3;
    else if(bytes[0]==0xff && bytes[1]==0x25) displacement_at=2;
    else if(bytes[0]==0xe9 || bytes[0]==0xe8) displacement_at=1;
    if(displacement_at<0) return std::nullopt;
    std::int32_t disp=0;
    std::memcpy(&disp,bytes+displacement_at,4);
    const auto target=static_cast<std::int64_t>(ip+displacement_at+4)+disp;
    return target>0 ? std::optional<std::uint64_t>(static_cast<std::uint64_t>(target)) : std::nullopt;
}
std::string utf8(const std::wstring& str) {
    if(str.empty()) return {};
    int size=WideCharToMultiByte(CP_UTF8,0,str.data(),static_cast<int>(str.size()),nullptr,0,nullptr,nullptr);
    if(size<=0) return {};
    std::string out(size,'\0');
    WideCharToMultiByte(CP_UTF8,0,str.data(),static_cast<int>(str.size()),out.data(),size,nullptr,nullptr);
    return out;
}
std::string hex64(std::uint64_t value) {
    std::ostringstream o;o<<"0x"<<std::hex<<std::uppercase<<value;return o.str();
}
std::string sha256_file(const std::wstring& path) {
    std::ifstream in(std::filesystem::path(path),std::ios::binary);
    if(!in) return {};
    BCRYPT_ALG_HANDLE alg=nullptr;
    BCRYPT_HASH_HANDLE hash=nullptr;
    if(!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)))return {};
    DWORD size=0,cb=0;
    if(!BCRYPT_SUCCESS(BCryptGetProperty(alg,BCRYPT_HASH_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof(size),&cb,0)) || size!=32) {
        BCryptCloseAlgorithmProvider(alg,0);return {};
    }
    if(!BCRYPT_SUCCESS(BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0))) {
        BCryptCloseAlgorithmProvider(alg,0);return {};
    }
    std::array<char,65536> block{};
    bool ok=true;
    while(in.read(block.data(),block.size()) || in.gcount()>0) {
        if(!BCRYPT_SUCCESS(BCryptHashData(hash,reinterpret_cast<PUCHAR>(block.data()),
             static_cast<ULONG>(in.gcount()),0))) {ok=false;break;}
    }
    std::array<unsigned char,32> digest{};
    if(ok) ok=BCRYPT_SUCCESS(BCryptFinishHash(hash,digest.data(),static_cast<ULONG>(digest.size()),0));
    BCryptDestroyHash(hash); BCryptCloseAlgorithmProvider(alg,0);
    if(!ok) return {};
    std::ostringstream out;out<<std::hex<<std::setfill('0');
    for(auto b:digest)out<<std::setw(2)<<static_cast<int>(b);
    return out.str();
}
}
#endif
