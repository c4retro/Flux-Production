#include "WindowsGameContext.h"
#include <bcrypt.h>
#include <tlhelp32.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <regex>
#include <set>

namespace flux::game {
WindowsReadOnlyMemory::WindowsReadOnlyMemory(DWORD pid):process_(OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid)){
    if(!process_)throw std::runtime_error(win::win32Error("OpenProcess(read-only diagnostics)",GetLastError()));
}
bool WindowsReadOnlyMemory::readable(std::uint64_t address,std::size_t size) const noexcept{
    if(!userAddress(address,size))return false;
    std::uint64_t end=address+size;
    while(address<end){
        MEMORY_BASIC_INFORMATION region{};
        if(!VirtualQueryEx(process_.get(),reinterpret_cast<const void*>(address),&region,sizeof(region)))return false;
        const DWORD p=region.Protect & 0xff;
        if(region.State!=MEM_COMMIT||(region.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
            (p!=PAGE_READONLY&&p!=PAGE_READWRITE&&p!=PAGE_WRITECOPY&&p!=PAGE_EXECUTE_READ&&p!=PAGE_EXECUTE_READWRITE&&p!=PAGE_EXECUTE_WRITECOPY))return false;
        std::uint64_t next=0;if(!checkedAdd(reinterpret_cast<std::uint64_t>(region.BaseAddress),region.RegionSize,next)||next<=address)return false;
        address=(std::min)(next,end);
    }return true;
}
bool WindowsReadOnlyMemory::read(std::uint64_t address,std::span<std::byte> bytes) const noexcept{
    if(bytes.size()>128U*1024U*1024U||!readable(address,bytes.size()))return false;
    SIZE_T read=0;return ReadProcessMemory(process_.get(),reinterpret_cast<const void*>(address),bytes.data(),bytes.size(),&read)&&read==bytes.size();
}
std::string sha256File(const std::filesystem::path& path){
    win::UniqueHandle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!file)throw std::runtime_error(win::win32Error("open module for fingerprint",GetLastError()));
    BY_HANDLE_FILE_INFORMATION before{},after{};
    if(!GetFileInformationByHandle(file.get(),&before))throw std::runtime_error(win::win32Error("module fingerprint metadata",GetLastError()));
    const auto size=(static_cast<std::uint64_t>(before.nFileSizeHigh)<<32)|before.nFileSizeLow;
    if(size>512ULL*1024*1024)throw std::runtime_error("module exceeds 512 MiB fingerprint bound");
    struct Hash {BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;~Hash(){if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}} hash;
    auto check=[](NTSTATUS s){if(s<0)throw std::runtime_error(win::hrError("SHA256",static_cast<HRESULT>(s)));};
    check(BCryptOpenAlgorithmProvider(&hash.algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0));
    check(BCryptCreateHash(hash.algorithm,&hash.hash,nullptr,0,nullptr,0,0));
    std::array<unsigned char,65536> buffer{};DWORD count=0;
    for(;;){if(!ReadFile(file.get(),buffer.data(),static_cast<DWORD>(buffer.size()),&count,nullptr))throw std::runtime_error(win::win32Error("fingerprint read",GetLastError()));if(!count)break;check(BCryptHashData(hash.hash,buffer.data(),count,0));}
    std::array<unsigned char,32> digest{};check(BCryptFinishHash(hash.hash,digest.data(),static_cast<ULONG>(digest.size()),0));
    if(!GetFileInformationByHandle(file.get(),&after)||before.nFileSizeHigh!=after.nFileSizeHigh||before.nFileSizeLow!=after.nFileSizeLow||CompareFileTime(&before.ftLastWriteTime,&after.ftLastWriteTime)!=0)throw std::runtime_error("module changed during fingerprinting");
    constexpr char digits[]="0123456789abcdef";std::string text;for(auto b:digest){text+=digits[b>>4];text+=digits[b&15];}return text;
}
win::UniqueHandle snapshotGameModules(DWORD pid){
    constexpr unsigned maxAttempts=30;
    constexpr DWORD retryDelayMs=100;
    for(unsigned attempt=1;attempt<=maxAttempts;++attempt){
        win::UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid));
        if(snapshot)return snapshot;
        const DWORD error=GetLastError();
        if(error!=ERROR_BAD_LENGTH)throw std::runtime_error(win::win32Error("module snapshot",error));
        if(attempt<maxAttempts)Sleep(retryDelayMs);
    }
    throw std::runtime_error("module snapshot: Win32 24 (ERROR_BAD_LENGTH) persisted after " +
        std::to_string(maxAttempts) + " attempts; game module list is not stable; no DLL was loaded");
}
InstalledGame inspectInstalledGame(DWORD pid){
    InstalledGame result;
    win::UniqueHandle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid));
    if(!process)throw std::runtime_error(win::win32Error("OpenProcess(process identity)",GetLastError()));
    std::array<wchar_t,32768> image{};DWORD count=static_cast<DWORD>(image.size());
    if(!QueryFullProcessImageNameW(process.get(),0,image.data(),&count))throw std::runtime_error(win::win32Error("QueryFullProcessImageNameW",GetLastError()));
    result.executable=std::wstring(image.data(),count);
    FILETIME created{},exited{},kernel{},user{};
    if(!GetProcessTimes(process.get(),&created,&exited,&kernel,&user))throw std::runtime_error(win::win32Error("process creation identity",GetLastError()));
    result.version.instanceId=std::to_string(pid)+":"+std::to_string((static_cast<std::uint64_t>(created.dwHighDateTime)<<32)|created.dwLowDateTime);
    win::UniqueHandle snapshot=snapshotGameModules(pid);
    MODULEENTRY32W entry{};entry.dwSize=sizeof(entry);std::set<std::string> names;
    if(!Module32FirstW(snapshot.get(),&entry))throw std::runtime_error(win::win32Error("Module32FirstW",GetLastError()));
    WindowsReadOnlyMemory memory(pid);
    do{
        auto name=win::utf8(entry.szModule);for(auto& c:name)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');names.insert(name);
        if(name!="client.dll"&&name!="engine2.dll"&&name!="navsystem.dll"&&
           name!="scenesystem.dll"&&name!="rendersystemdx11.dll"&&
           name!="rendersystemvulkan.dll")continue;
        ModuleInfo m{name,reinterpret_cast<std::uint64_t>(entry.modBaseAddr),entry.modBaseSize,0,{}};
        IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 nt{};
        if(memory.read(m.base,std::as_writable_bytes(std::span(&dos,1)))&&dos.e_magic==IMAGE_DOS_SIGNATURE&&dos.e_lfanew>0&&static_cast<std::uint32_t>(dos.e_lfanew)<m.imageSize&&
            memory.read(m.base+static_cast<std::uint32_t>(dos.e_lfanew),std::as_writable_bytes(std::span(&nt,1)))&&nt.Signature==IMAGE_NT_SIGNATURE&&nt.FileHeader.Machine==IMAGE_FILE_MACHINE_AMD64&&nt.OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR64_MAGIC&&nt.OptionalHeader.SizeOfImage==m.imageSize)m.peTimestamp=nt.FileHeader.TimeDateStamp;
        else throw std::runtime_error("invalid or unsupported loaded PE64 module: "+name);
        if(name=="client.dll"||name=="engine2.dll"||name=="navsystem.dll"||
           name=="scenesystem.dll")m.sha256=sha256File(entry.szExePath);
        result.version.modules.push_back(std::move(m));
    }while(Module32NextW(snapshot.get(),&entry));
    if(GetLastError()!=ERROR_NO_MORE_FILES)throw std::runtime_error(win::win32Error("Module32NextW",GetLastError()));
    const bool dx=names.contains("rendersystemdx11.dll"),vk=names.contains("rendersystemvulkan.dll");
    result.backend=dx&&!vk?"dx11_candidate":vk&&!dx?"vulkan_candidate":"unknown_or_ambiguous";
    result.reason="module observation only; a validated IDXGISwapChain->ID3D11Device is required to confirm DX11";
    for(auto folder=result.executable.parent_path();!folder.empty();){
        const auto manifest=folder/L"appmanifest_730.acf";
        std::ifstream input(manifest,std::ios::binary);
        if(input){
            std::string text(262145,'\0');input.read(text.data(),static_cast<std::streamsize>(text.size()));text.resize(static_cast<std::size_t>(input.gcount()));
            if(text.size()<=262144){std::smatch app,build;const std::regex appPattern("\"appid\"\\s*\"730\"");const std::regex buildPattern("\"buildid\"\\s*\"([0-9]+)\"");
                if(std::regex_search(text,app,appPattern)&&std::regex_search(text,build,buildPattern))result.version.steamBuildId=build[1].str();}
            break;
        }
        const auto parent=folder.parent_path();if(parent==folder)break;folder=parent;
    }
    if(WaitForSingleObject(process.get(),0)==WAIT_OBJECT_0)throw std::runtime_error("game exited during inspection; discard the snapshot");
    return result;
}
bool snapshotSection(const WindowsReadOnlyMemory& memory,const ModuleInfo& m,std::string_view name,std::vector<std::byte>& output,std::uint64_t& base,std::string& error){
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 nt{};
    if(!memory.read(m.base,std::as_writable_bytes(std::span(&dos,1)))||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<=0||static_cast<std::uint32_t>(dos.e_lfanew)>m.imageSize){error="invalid PE DOS header";return false;}
    const auto pe=static_cast<std::uint32_t>(dos.e_lfanew);
    if(!memory.read(m.base+pe,std::as_writable_bytes(std::span(&nt,1)))||nt.Signature!=IMAGE_NT_SIGNATURE||nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||nt.FileHeader.NumberOfSections>96){error="invalid PE64/section header";return false;}
    std::uint64_t table=0;
    if(!checkedAdd(m.base,pe+4ULL+sizeof(IMAGE_FILE_HEADER)+nt.FileHeader.SizeOfOptionalHeader,table)){error="PE section table overflow";return false;}
    for(unsigned i=0;i<nt.FileHeader.NumberOfSections;++i){
        IMAGE_SECTION_HEADER s{};if(!memory.read(table+i*sizeof(s),std::as_writable_bytes(std::span(&s,1)))){error="unreadable section header";return false;}
        char label[9]{};std::memcpy(label,s.Name,8);if(name!=label)continue;
        if(!(s.Characteristics&IMAGE_SCN_MEM_EXECUTE)||!s.Misc.VirtualSize||s.Misc.VirtualSize>128U*1024U*1024U||s.VirtualAddress>=m.imageSize||s.Misc.VirtualSize>m.imageSize-s.VirtualAddress||!checkedAdd(m.base,s.VirtualAddress,base)){error="invalid/non-executable/oversized section";return false;}
        std::vector<std::byte> bytes(s.Misc.VirtualSize);if(!memory.read(base,bytes)){error="section snapshot read failed";return false;}output=std::move(bytes);error.clear();return true;
    }error="named section missing";return false;
}
}
