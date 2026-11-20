#include "ModuleLoader.h"
#include "src/game/WindowsGameContext.h"
#include <tlhelp32.h>
#include <cstring>
#include <fstream>
#include <vector>
#include "../diagnostics/Console.h"

namespace launcher {
namespace {
struct RemoteModule{std::uint64_t base;std::uint32_t size;std::filesystem::path path;};
RemoteModule module(DWORD pid,const wchar_t* name){
    flux::win::UniqueHandle list=flux::game::snapshotGameModules(pid);
    MODULEENTRY32W e{};e.dwSize=sizeof(e);
    if(Module32FirstW(list.get(),&e))do{if(!_wcsicmp(e.szModule,name))return {reinterpret_cast<std::uint64_t>(e.modBaseAddr),e.modBaseSize,e.szExePath};}while(Module32NextW(list.get(),&e));
    return {};
}
flux::win::UniqueHandle open(DWORD pid){
    flux::win::UniqueHandle process(OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ|PROCESS_VM_WRITE|PROCESS_VM_OPERATION|PROCESS_CREATE_THREAD|SYNCHRONIZE,FALSE,pid));
    if(!process)throw std::runtime_error(flux::win::win32Error("OpenProcess(explicit module load)",GetLastError()));
    USHORT machine=0,native=0;
    if(!IsWow64Process2(process.get(),&machine,&native)||machine!=IMAGE_FILE_MACHINE_UNKNOWN||native!=IMAGE_FILE_MACHINE_AMD64)throw std::runtime_error("module loader requires a native x64 target");
    wchar_t image[32768]{};DWORD count=32768;
    if(!QueryFullProcessImageNameW(process.get(),0,image,&count)||_wcsicmp(std::filesystem::path(std::wstring(image,count)).filename().c_str(),L"cs2.exe"))throw std::runtime_error("explicit loader target is not cs2.exe");
    return process;
}
void executable(HANDLE process,std::uint64_t address){
    MEMORY_BASIC_INFORMATION p{};
    if(!VirtualQueryEx(process,reinterpret_cast<const void*>(address),&p,sizeof(p))||p.State!=MEM_COMMIT||(p.Protect&(PAGE_GUARD|PAGE_NOACCESS)))throw std::runtime_error("remote entry point is not committed readable code");
    const auto access=p.Protect&0xff;if(access!=PAGE_EXECUTE&&access!=PAGE_EXECUTE_READ&&access!=PAGE_EXECUTE_READWRITE&&access!=PAGE_EXECUTE_WRITECOPY)throw std::runtime_error("remote entry point is not executable");
}
DWORD call(HANDLE process,std::uint64_t address,const void* parameter,std::size_t size,flux::win::Logger& log){
    executable(process,address);void* remote=nullptr;
    if(size){
        remote=VirtualAllocEx(process,nullptr,size,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        if(!remote)throw std::runtime_error(flux::win::win32Error("allocate bootstrap buffer",GetLastError()));
        SIZE_T wrote=0;
        if(!WriteProcessMemory(process,remote,parameter,size,&wrote)||wrote!=size){const auto code=GetLastError();VirtualFreeEx(process,remote,0,MEM_RELEASE);throw std::runtime_error(flux::win::win32Error("write owned bootstrap buffer",code));}
    }
    auto entry=reinterpret_cast<LPTHREAD_START_ROUTINE>(address);
    flux::win::UniqueHandle thread(CreateRemoteThread(process,nullptr,0,entry,remote,0,nullptr));
    if(!thread){const auto code=GetLastError();if(remote)VirtualFreeEx(process,remote,0,MEM_RELEASE);throw std::runtime_error(flux::win::win32Error("CreateRemoteThread(explicit bootstrap)",code));}
    const auto result=WaitForSingleObject(thread.get(),15000);
    if(result!=WAIT_OBJECT_0){
        // The thread may still dereference its parameter. Never free or reuse
        // it after a timeout, and never forcibly terminate a game thread.
        log.write("bootstrap did not complete; temporary buffer retained until target exit; no automatic retry");
        throw std::runtime_error(result==WAIT_TIMEOUT?"remote bootstrap timed out; target may still be initializing":flux::win::win32Error("wait for bootstrap",GetLastError()));
    }
    DWORD code=0;const bool got=GetExitCodeThread(thread.get(),&code)!=FALSE;const auto error=GetLastError();
    if(remote&&!VirtualFreeEx(process,remote,0,MEM_RELEASE))log.write("bootstrap buffer release failed; allocation retained until target exit");
    if(!got)throw std::runtime_error(flux::win::win32Error("GetExitCodeThread",error));return code;
}
}
std::uint32_t exportRva(const std::filesystem::path& path,const char* name){
    const auto size=std::filesystem::file_size(path);if(size>64U*1024U*1024U||size<sizeof(IMAGE_DOS_HEADER))throw std::runtime_error("invalid DLL file size");
    std::ifstream input(path,std::ios::binary);std::vector<std::byte> bytes(static_cast<std::size_t>(size));input.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));if(!input)throw std::runtime_error("cannot read DLL export table");
    auto copy=[&]<class T>(std::size_t offset,T& value){if(offset>bytes.size()||sizeof(T)>bytes.size()-offset)throw std::runtime_error("truncated DLL PE structure");std::memcpy(&value,bytes.data()+offset,sizeof(T));};
    IMAGE_DOS_HEADER dos{};copy(0,dos);if(dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<=0)throw std::runtime_error("invalid DLL DOS header");
    IMAGE_NT_HEADERS64 nt{};copy(static_cast<std::size_t>(dos.e_lfanew),nt);
    if(nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||nt.FileHeader.NumberOfSections>96||nt.OptionalHeader.NumberOfRvaAndSizes<=IMAGE_DIRECTORY_ENTRY_EXPORT)throw std::runtime_error("DLL is not a supported PE64 image");
    std::vector<IMAGE_SECTION_HEADER> sections(nt.FileHeader.NumberOfSections);
    const auto table=static_cast<std::size_t>(dos.e_lfanew)+4+sizeof(IMAGE_FILE_HEADER)+nt.FileHeader.SizeOfOptionalHeader;
    for(std::size_t i=0;i<sections.size();++i)copy(table+i*sizeof(IMAGE_SECTION_HEADER),sections[i]);
    auto offset=[&](std::uint32_t rva,std::size_t count){
        for(const auto& s:sections)if(rva>=s.VirtualAddress&&static_cast<std::uint64_t>(rva)-s.VirtualAddress<s.SizeOfRawData){
            const auto delta=static_cast<std::uint64_t>(rva)-s.VirtualAddress;
            if(count>s.SizeOfRawData-delta)break;
            const auto fileOffset=static_cast<std::uint64_t>(s.PointerToRawData)+delta;
            if(fileOffset>bytes.size()||count>bytes.size()-fileOffset)break;return static_cast<std::size_t>(fileOffset);
        }
        throw std::runtime_error("DLL RVA is outside file-backed sections");
    };
    const auto directory=nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];IMAGE_EXPORT_DIRECTORY exports{};copy(offset(directory.VirtualAddress,sizeof(exports)),exports);
    if(exports.NumberOfNames>100000||exports.NumberOfFunctions>100000)throw std::runtime_error("DLL export count exceeds bound");
    const auto names=offset(exports.AddressOfNames,exports.NumberOfNames*4ULL),ordinals=offset(exports.AddressOfNameOrdinals,exports.NumberOfNames*2ULL),functions=offset(exports.AddressOfFunctions,exports.NumberOfFunctions*4ULL);
    for(std::size_t i=0;i<exports.NumberOfNames;++i){
        DWORD stringRva=0;copy(names+i*4,stringRva);std::string symbol;
        for(unsigned n=0;n<128;++n){char c=0;copy(offset(stringRva+n,1),c);if(!c)break;symbol+=c;}
        if(symbol!=name)continue;WORD ordinal=0;copy(ordinals+i*2,ordinal);if(ordinal>=exports.NumberOfFunctions)throw std::runtime_error("invalid export ordinal");
        DWORD rva=0;copy(functions+ordinal*4ULL,rva);
        if(!rva||rva>=nt.OptionalHeader.SizeOfImage||(rva>=directory.VirtualAddress&&static_cast<std::uint64_t>(rva)-directory.VirtualAddress<directory.Size))throw std::runtime_error("invalid or forwarded Flux export");
        return rva;
    }throw std::runtime_error(std::string("required DLL export missing: ")+name);
}
LoadedModule loadFlux(DWORD pid,const std::filesystem::path& dll,const FluxBootstrapV2& request,flux::win::Logger& log){
    if(!dll.is_absolute()||_wcsicmp(dll.filename().c_str(),L"flux.dll"))throw std::runtime_error("loader accepts only an absolute flux.dll path");
    if(module(pid,L"flux.dll").base)throw std::runtime_error("flux.dll is already loaded; restart this development target before another load");
    const auto startRva=exportRva(dll,"FluxStartV2");(void)exportRva(dll,"FluxStopV2");
    const auto expectedHash=flux::game::sha256File(dll);auto process=open(pid);
    const auto local=GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"LoadLibraryW");if(!local)throw std::runtime_error("LoadLibraryW export unavailable");
    HMODULE owner=nullptr;if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(local),&owner))throw std::runtime_error("LoadLibraryW owner unavailable");
    wchar_t path[32768]{};if(!GetModuleFileNameW(owner,path,32768))throw std::runtime_error("LoadLibraryW owner path unavailable");
    const auto remoteOwner=module(pid,std::filesystem::path(path).filename().c_str());
    const auto rva=reinterpret_cast<std::uint64_t>(local)-reinterpret_cast<std::uint64_t>(owner);
    if(!remoteOwner.base||rva>=remoteOwner.size)throw std::runtime_error("remote system loader owner/RVA mismatch");
    // Diagnostic-only change: one loader call, no automatic repeat injection.
    const auto widePath=dll.wstring();
    log.write("DLL load requested: "+flux::win::utf8(widePath));
    const DWORD loaderExit=call(process.get(),remoteOwner.base+rva,widePath.c_str(),(widePath.size()+1)*sizeof(wchar_t),log);
    // A Windows thread exit code is 32 bits, while HMODULE is 64 bits on x64.
    // This value is useful for diagnostics but is not proof of a successful load.
    log.write("LoadLibraryW thread returned 32-bit exit value="+std::to_string(loaderExit)+
        "; module snapshot and SHA-256 are the authoritative confirmation");
    const auto loaded=module(pid,L"flux.dll");
    if(!loaded.base){
        log.write("DLL confirmation FAILED: flux.dll not found in the target module list after loader thread completed");
        throw std::runtime_error("flux.dll not present in CS2 module list after load attempt; no second load attempted");
    }
    log.write("DLL confirmation: module found at "+flux::win::utf8(loaded.path.wstring())+
        " size="+std::to_string(loaded.size));
    const auto observedHash=flux::game::sha256File(loaded.path);
    if(observedHash!=expectedHash){
        log.write("DLL confirmation FAILED: SHA-256 mismatch; expected="+expectedHash+" observed="+observedHash);
        throw std::runtime_error("flux.dll module found but its file hash does not match the requested DLL");
    }
    if(startRva>=loaded.size){
        log.write("DLL confirmation FAILED: FluxStartV2 RVA="+std::to_string(startRva)+
            " exceeds loaded image size="+std::to_string(loaded.size));
        throw std::runtime_error("flux.dll loaded but FluxStartV2 entry point is outside its image");
    }
    log.write("DLL confirmation PASSED: target module found, file fingerprint matched, exported entry point within image");
    log.write("module load confirmed in cs2.exe; renderer and offsets are separate statuses");
    launcher::displayLine("Module load confirmed in cs2.exe; renderer/frame/offset statuses are separate.");
    const auto code=call(process.get(),loaded.base+startRva,&request,sizeof(request),log);
    if(code!=ERROR_SUCCESS)throw std::runtime_error(flux::win::win32Error("FluxStartV2",code));
    return {loaded.base,pid,dll};
}
void stopFlux(const LoadedModule& loaded,flux::win::Logger& log){auto process=open(loaded.pid);const auto rva=exportRva(loaded.dll,"FluxStopV2");
    const auto actual=module(loaded.pid,L"flux.dll");if(actual.base!=loaded.base||rva>=actual.size)throw std::runtime_error("loaded module identity changed before stop");
    const auto code=call(process.get(),loaded.base+rva,nullptr,0,log);if(code)throw std::runtime_error(flux::win::win32Error("FluxStopV2",code));
}
}
