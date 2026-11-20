#include "Cs2Development.h"
#include "AutoDiscovery.h"
#include "process/ProcessObserver.h"
#include "process/ModuleLoader.h"
#include "src/game/WindowsGameContext.h"
#include "src/game/OffsetManager.h"
#include "src/game/OffsetPreflight.h"
#include <nlohmann/json.hpp>
#include <objbase.h>
#include <fstream>
#include <array>
#include <cmath>
#include <span>
#include <sstream>
#include <iomanip>

namespace launcher {
namespace {
using flux::win::UniqueHandle;
struct Event{std::wstring name;UniqueHandle handle;};
Event event(const std::wstring& token,const wchar_t* suffix){
    Event e;e.name=L"Local\\Flux.CS2."+token+suffix;e.handle.reset(CreateEventW(nullptr,TRUE,FALSE,e.name.c_str()));
    const auto code=GetLastError();if(!e.handle||code==ERROR_ALREADY_EXISTS)throw std::runtime_error(flux::win::win32Error("create development event",code));return e;
}
HWND gameWindow(DWORD pid){
    struct Search{DWORD pid;HWND window=nullptr;LONG64 area=0;} search{pid};
    EnumWindows([](HWND window,LPARAM data)->BOOL{
        auto& s=*reinterpret_cast<Search*>(data);DWORD owner=0;GetWindowThreadProcessId(window,&owner);
        RECT rect{};if(owner==s.pid&&IsWindowVisible(window)&&GetWindow(window,GW_OWNER)==nullptr&&GetClientRect(window,&rect)){
            const auto area=static_cast<LONG64>(rect.right)*rect.bottom;if(area>s.area){s.area=area;s.window=window;}
        }return TRUE;
    },reinterpret_cast<LPARAM>(&search));return search.window;
}
template<std::size_t N>void copy(wchar_t(&out)[N],const std::wstring& text){if(text.size()>=N)throw std::runtime_error("bootstrap string too long");std::copy(text.begin(),text.end(),out);out[text.size()]=0;}
}
int cs2Development(bool allowLoad,bool scanSignatures,flux::win::Logger& log,Cancellation& cancel,bool autoDiscoverOnMismatch){
    using namespace flux::game;
    DWORD pid=0;HWND window=nullptr;bool waiting=false;
    for(;;){
        if(cancel.requested()){status(log,"CS2 wait cancelled.");return 0;}
        const auto games=observeCs2();if(games.size()>1)throw std::runtime_error("multiple cs2.exe processes observed; close the extra development session");
        if(games.size()==1){pid=games.front().pid;window=gameWindow(pid);if(window)break;}
        if(!waiting){status(log,"Waiting for cs2.exe and its visible game window. Q/Esc/Ctrl+C cancels.");waiting=true;}
        WaitForSingleObject(cancel.handle(),250);
    }
    status(log,"[+] CS2 detected: PID "+std::to_string(pid),Tone::Success);status(log,"[+] Game window ready",Tone::Success);
    // Diagnosis may start when the game window exists but client.dll is still
    // loading. Retry a complete, read-only inventory before evaluating offsets.
    // The normal Launch path remains unchanged, including its timing.
    InstalledGame installed{};
    bool moduleInventoryReady = allowLoad;
    unsigned moduleInventoryAttempts = 0;
    std::string moduleInventoryIssue;
    ULONGLONG moduleInventoryElapsedMs = 0;
    if (allowLoad) {
        installed = inspectInstalledGame(pid);
    } else {
        constexpr ULONGLONG maxModuleWaitMs = 30000;
        const ULONGLONG started = GetTickCount64();
        status(log,"[i] Waiting for client.dll and engine2.dll module fingerprints (up to 30 seconds)...",Tone::Muted);
        for (;;) {
            if (cancel.requested()) {status(log,"Diagnosis cancelled during module readiness wait.");return 0;}
            ++moduleInventoryAttempts;
            try {
                auto snapshot = inspectInstalledGame(pid);
                installed = std::move(snapshot);
                const auto* client = installed.version.module("client.dll");
                const auto* engine = installed.version.module("engine2.dll");
                if (!client) moduleInventoryIssue = "client.dll not observed in game module snapshot";
                else if (!engine) moduleInventoryIssue = "engine2.dll not observed in game module snapshot";
                else if (!client->base || !client->imageSize || !validSha256(client->sha256))
                    moduleInventoryIssue = "client.dll base, image size or SHA256 unavailable";
                else if (!engine->base || !engine->imageSize || !validSha256(engine->sha256))
                    moduleInventoryIssue = "engine2.dll base, image size or SHA256 unavailable";
                else if (installed.version.steamBuildId.empty())
                    moduleInventoryIssue = "Steam build ID not found in local app manifest";
                else {moduleInventoryReady = true; moduleInventoryIssue.clear(); break;}
            } catch (const std::exception& e) {
                moduleInventoryIssue = std::string("module inventory failed: ") + e.what();
            }
            moduleInventoryElapsedMs = GetTickCount64() - started;
            if (moduleInventoryElapsedMs >= maxModuleWaitMs) break;
            if (moduleInventoryAttempts % 5 == 1)
                status(log,"[i] Module inventory not ready: "+moduleInventoryIssue,Tone::Muted);
            const DWORD waited = WaitForSingleObject(cancel.handle(),1000);
            if (waited == WAIT_FAILED)
                throw std::runtime_error(flux::win::win32Error("WaitForSingleObject(diagnostic modules)",GetLastError()));
            if (waited == WAIT_OBJECT_0) {status(log,"Diagnosis cancelled during module readiness wait.");return 0;}
        }
        moduleInventoryElapsedMs = GetTickCount64() - started;
        if (moduleInventoryReady)
            status(log,"[+] Required game modules and SHA256 fingerprints observed.",Tone::Success);
        else
            status(log,"[!] Module inventory incomplete after 30 seconds: "+moduleInventoryIssue+
                ". Offsets cannot be verified from this snapshot.",Tone::Warning);
    }
    status(log,"[i] Steam build: "+(installed.version.steamBuildId.empty()?std::string("UNKNOWN"):installed.version.steamBuildId),Tone::Muted);
    status(log,"[i] Graphics backend: "+installed.backend+"; "+installed.reason,Tone::Muted);
    nlohmann::json report={{"pid",pid},{"steam_build_id",installed.version.steamBuildId},{"backend",installed.backend},{"in_game_rendering_verified",false},{"modules",nlohmann::json::array()},{"offsets",nlohmann::json::array()},{"signatures",nlohmann::json::array()},
        {"diagnostic_module_readiness",{{"status",allowLoad ? "not_applicable_to_launch" : (moduleInventoryReady ? "ready" : "timeout_or_incomplete")},
            {"attempts",moduleInventoryAttempts},{"elapsed_ms",moduleInventoryElapsedMs},
            {"last_issue",moduleInventoryIssue},{"requires",{"client.dll","engine2.dll"}}}}};
    for(const auto& m:installed.version.modules){
        log.write("Module discovered: "+m.name+" size="+std::to_string(m.imageSize)+" sha256="+m.sha256);
        report["modules"].push_back({{"name",m.name},{"base",m.base},{"image_size",m.imageSize},{"pe_timestamp",m.peTimestamp},{"sha256",m.sha256}});
        if (!allowLoad && (m.name=="client.dll" || m.name=="engine2.dll"))
            status(log,"[i] "+m.name+" SHA256: "+m.sha256,Tone::Muted);
    }
    const auto directory=flux::win::moduleDirectory();OffsetProfile profile;std::string why;
    bool legacyProfileMismatch=false;
    WindowsReadOnlyMemory memory(pid);const GameContext context{installed.version,&memory};
    if(loadOffsets(directory/L"offsets.json",profile,why)){
        status(log,"[i] Offset profile: "+profile.profileId,Tone::Warning);
        std::string versionReason;
        const auto compatibility=compareVersions(profile.expectedVersion,installed.version,versionReason);
        const char* compatibilityLabel="UNBOUND";
        if(compatibility==Compatibility::Exact) compatibilityLabel="BUILD MATCH";
        else if(compatibility==Compatibility::Stale) compatibilityLabel="STALE BUILD";
        else if(compatibility==Compatibility::Unsupported) compatibilityLabel="UNKNOWN BUILD";
        status(log,"[i] Profile compatibility: "+std::string(compatibilityLabel)+" ("+versionReason+")",
            compatibility==Compatibility::Exact?Tone::Success:Tone::Warning);
        report["profile"]={{"id",profile.profileId},{"expected_steam_build_id",profile.expectedVersion.steamBuildId},
            {"compatibility",compatibilityLabel},{"compatibility_reason",versionReason},
            {"warning","RVA bounds and matching fingerprints do not prove offset semantics"}};
        OffsetManager manager(std::move(profile));
        offsetHeading();
        std::array<std::size_t,6> counts{};
        std::array<std::size_t,6> structuralCounts{};
        for (const auto& d : manager.profile().offsets) {
            const auto preflight=preflightOffset(d,installed.version);
            ++structuralCounts[static_cast<std::size_t>(preflight.status)];
            const auto r = manager.inspect(d.name, context);
            ++counts[static_cast<std::size_t>(r.status)];
            const char* displayState = "UNVERIFIED";
            Tone tone = Tone::Warning;
            switch (r.status) {
            case OffsetStatus::Verified: displayState="VERIFIED"; tone=Tone::Success; break;
            case OffsetStatus::AvailableUnverified: displayState="UNVERIFIED"; break;
            case OffsetStatus::Missing: displayState="MISSING"; tone=Tone::Error; break;
            case OffsetStatus::Stale: displayState="STALE"; tone=Tone::Error; break;
            case OffsetStatus::InvalidAddress: displayState="INVALID"; tone=Tone::Error; break;
            case OffsetStatus::UnsupportedVersion: displayState="INCOMPATIBLE"; tone=Tone::Error; break;
            }
            const auto value = d.value ? hexValue(*d.value) : std::string("-");
            offsetRow(d.name, value, d.module, displayState, tone);
            report["offsets"].push_back({{"name",d.name},{"module",d.module},{"value",value},
                {"status",statusName(r.status)},{"reason",r.reason},
                {"structural_preflight",{{"status",preflightName(preflight.status)},
                    {"reason",preflight.detail}}}});
            log.write("offset "+d.name+" ("+value+"): "+statusName(r.status)+
                "; structural="+preflightName(preflight.status)+"; "+r.reason);
        }
        colored("  -----------------------------------------------------------------------------",Tone::Muted);
        status(log,"[i] Offset summary: "+std::to_string(counts[static_cast<std::size_t>(OffsetStatus::Verified)])+" verified, "+
            std::to_string(counts[static_cast<std::size_t>(OffsetStatus::AvailableUnverified)])+" unverified, "+
            std::to_string(counts[static_cast<std::size_t>(OffsetStatus::Stale)])+" stale, "+
            std::to_string(counts[static_cast<std::size_t>(OffsetStatus::Missing)])+" missing, "+
            std::to_string(counts[static_cast<std::size_t>(OffsetStatus::InvalidAddress)])+" invalid, "+
            std::to_string(counts[static_cast<std::size_t>(OffsetStatus::UnsupportedVersion)])+" incompatible.",Tone::Muted);
        report["structural_preflight_summary"]={{"missing_value",structuralCounts[0]},
            {"module_not_observed",structuralCounts[1]},
            {"image_size_unknown",structuralCounts[2]},
            {"rva_in_image_unverified",structuralCounts[3]},
            {"rva_outside_image",structuralCounts[4]},
            {"field_instance_required",structuralCounts[5]}};
        status(log,"[i] RVA precheck: "+std::to_string(structuralCounts[3])+" in-image (NOT verified), "+
            std::to_string(structuralCounts[4])+" out-of-image, "+
            std::to_string(structuralCounts[5])+" fields requiring instances, "+
            std::to_string(structuralCounts[1]+structuralCounts[2])+" module data unavailable.",
            structuralCounts[4]?Tone::Error:Tone::Muted);
        if(compatibility!=Compatibility::Exact) {
            legacyProfileMismatch=true;
            status(log,"[!] Offset addresses remain unverified for this installed Steam build; do not use for features.",Tone::Warning);
        }
        if(scanSignatures)for(const auto& s:manager.profile().signatures){
            const auto* module=installed.version.module(s.module);std::vector<std::byte> bytes;std::uint64_t base=0;ScanResult result{ScanStatus::Missing,0,"module or pattern missing"};
            if(module&&!s.pattern.empty()){if(snapshotSection(memory,*module,s.section,bytes,base,why))result=resolveSignature(bytes,base,s,{module->base,module->imageSize});else result={ScanStatus::InvalidResolution,0,why};}
            report["signatures"].push_back({{"name",s.name},{"status",static_cast<int>(result.status)},{"candidate_address",result.address},{"reason",result.reason},{"verified",false}});
            log.write("signature "+s.name+": "+result.reason);
        }
    }else{status(log,"[!] Offset configuration unavailable/rejected: "+why+". No offset will be used.",Tone::Error);report["offset_error"]=why;legacyProfileMismatch=true;}
    const auto reportDirectory=flux::win::moduleDirectory()/L"reports";std::filesystem::create_directories(reportDirectory);
    // Diagnosis is now a single-step recovery workflow. Leave Launch unchanged.
    if(!allowLoad && autoDiscoverOnMismatch && moduleInventoryReady && legacyProfileMismatch) {
        OffsetProfile prior;std::string priorWhy;
        const auto* old=loadOffsets(directory/L"offsets.json",prior,priorWhy)?&prior:nullptr;
        const auto recovery=autoDiscoverCandidateData(pid,installed,old,log,cancel);
        report["auto_discovery"]={{"status",recovery.status},{"cached",recovery.reused},
            {"candidate_count",recovery.offsetCandidateCount},
            {"report_path",recovery.summaryPath.empty()?nlohmann::json(nullptr):
                nlohmann::json(flux::win::utf8(recovery.summaryPath.wstring()))},
            {"gameplay_offsets_updated",false}};
    }
    const auto reportPath=reportDirectory/(L"cs2-"+std::to_wstring(pid)+L".json");
    {std::ofstream out(reportPath,std::ios::binary|std::ios::trunc);out<<report.dump(2)<<'\n';if(!out)throw std::runtime_error("cannot save read-only diagnostics report");}
    status(log,"[i] Diagnostic JSON: "+flux::win::utf8(reportPath.wstring()),Tone::Muted);
    if(!allowLoad)return moduleInventoryReady ? 0 : 3;
    if(installed.backend!="dx11_candidate")throw std::runtime_error("DX11 integration is unavailable for this observed backend; nothing loaded");
    // The user explicitly enters the GUI Launch backend mode. No secondary
    // launcher key press or owned-host graphics preflight is required.
    // The DLL still rejects targets that are not cs2.exe in -insecure DX11 mode.
    status(log,"CS2 detected with a DX11 candidate. Waiting briefly for game initialization before loading Flux.");
    const ULONGLONG stableSince=GetTickCount64();
    while(GetTickCount64()-stableSince<2500){
        if(cancel.requested()){status(log,"CS2 automatic load cancelled.");return 0;}
        if(!IsWindow(window))throw std::runtime_error("CS2 window disappeared during initialization; nothing loaded");
        DWORD owner=0;GetWindowThreadProcessId(window,&owner);
        if(owner!=pid)throw std::runtime_error("CS2 window ownership changed; nothing loaded");
        if(WaitForSingleObject(cancel.handle(),100)==WAIT_FAILED)
            throw std::runtime_error(flux::win::win32Error("WaitForSingleObject(CS2 initialization)",GetLastError()));
    }
    if(cancel.requested())return 0;
    if(!IsWindow(window)||gameWindow(pid)!=window)
        throw std::runtime_error("CS2 game window changed before loading; nothing loaded");
    status(log,"Game window stable. Automatically loading flux.dll (private -insecure sessions only).");
    GUID guid{};flux::win::checkHr(CoCreateGuid(&guid),"development event GUID");wchar_t token[40]{};
    if(!StringFromGUID2(guid,token,40))throw std::runtime_error("cannot format development event GUID");
    auto renderer=event(token,L".Renderer"),frame=event(token,L".Frame"),stopped=event(token,L".Stopped"),failed=event(token,L".Failed");
    FluxBootstrapV2 request;request.window=reinterpret_cast<std::uint64_t>(window);copy(request.settings_path,(directory/L"settings.json").wstring());
    copy(request.renderer_event,renderer.name);copy(request.frame_event,frame.name);copy(request.stopped_event,stopped.name);copy(request.failed_event,failed.name);
    const auto loaded=loadFlux(pid,directory/L"flux.dll",request,log);status(log,"[+] flux.dll loaded",Tone::Success);status(log,"Menu starts hidden; press Insert in CS2 to show it.");
    UniqueHandle game(OpenProcess(SYNCHRONIZE,FALSE,pid));if(!game)throw std::runtime_error(flux::win::win32Error("observe loaded target lifetime",GetLastError()));
    bool sawRenderer=false,sawFrame=false,stopRequested=false;ULONGLONG stopTime=0;
    for(;;){
        if(WaitForSingleObject(game.get(),0)==WAIT_OBJECT_0){status(log,"CS2 process exited; no compatibility claim inferred.");return 0;}
        if(!sawRenderer&&WaitForSingleObject(renderer.handle.get(),0)==WAIT_OBJECT_0){sawRenderer=true;status(log,"[+] DX11 renderer ready. Press INSERT in CS2 to show Flux.",Tone::Success);}
        if(!sawFrame&&WaitForSingleObject(frame.handle.get(),0)==WAIT_OBJECT_0){sawFrame=true;status(log,"First successful menu frame reported by target. Inspect visibility and input manually.");}
        if(WaitForSingleObject(failed.handle.get(),0)==WAIT_OBJECT_0){status(log,"Integration failure reported; inspect integration-<PID>.log. Game compatibility remains unverified.");return 1;}
        if(WaitForSingleObject(stopped.handle.get(),0)==WAIT_OBJECT_0){status(log,"Integration stopped; hooks disabled and GPU/menu resources released. DLL code remains until game exit.");return 0;}
        if(!stopRequested&&cancel.requested()){stopFlux(loaded,log);stopRequested=true;stopTime=GetTickCount64();status(log,"Menu stop requested; game is not closed.");}
        if(stopRequested&&GetTickCount64()-stopTime>7000){status(log,"Cleanup not confirmed; keep the DLL loaded and inspect logs.");return 3;}
        Sleep(50);
    }
}


} // namespace launcher
