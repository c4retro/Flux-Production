#include "BackendMain.h"
#include "Shared/Windows/Support.h"
#include "process/ProcessObserver.h"
#include "diagnostics/Console.h"
#include "Cs2Development.h"

namespace {
int watch(flux::win::Logger& log, launcher::Cancellation& cancel) {
    launcher::status(log, "CS2 observer only. Q/Esc or Ctrl+C exits.");
    std::string last;
    while (!cancel.requested()) {
        const auto processes = observeCs2();
        std::string current;
        if (processes.empty()) current = "Waiting for cs2.exe (read-only observation).";
        for (const auto& process : processes) {
            if (!current.empty()) current += " | ";
            current += "cs2.exe observed, PID " + std::to_string(process.pid) +
                (process.visibleWindow ? "; game window observed" : "; no visible game window observed");
        }
        if (current != last) { launcher::status(log, current); last = std::move(current); }
        const DWORD result = WaitForSingleObject(cancel.handle(), 250);
        if (result == WAIT_FAILED) throw std::runtime_error(flux::win::win32Error("WaitForSingleObject(observer)", GetLastError()));
    }
    launcher::status(log, "CS2 observation cancelled."); return 0;
}
}
int fluxRunBackend(int argc, wchar_t** argv) {
    flux::win::Logger log;
    try {
        bool observer = false, diagnose = false, probe = false, scanProbe = false, scan = false;
        HANDLE guiCancelHandle = nullptr;
        for (int i = 1; i < argc; ++i) {
            const std::wstring arg = argv[i];
            if (arg.starts_with(L"--flux-cancel-handle=")) {
                // Internal GUI-to-child inherited event; no standalone mode change.
                const std::wstring number = arg.substr(sizeof(L"--flux-cancel-handle=") / sizeof(wchar_t) - 1);
                std::size_t consumed = 0;
                const auto value = std::stoull(number, &consumed, 10);
                if (!value || consumed != number.size()) throw std::runtime_error("invalid GUI cancellation handle");
                guiCancelHandle = reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(value));
            }
            else if (arg == L"--watch-cs2") observer = true;
            else if (arg == L"--cs2") throw std::runtime_error("FLUX Research cannot inject DLLs; use FluxInjector.exe");
            else if (arg == L"--diagnose-cs2") diagnose = true;
            else if (arg == L"--probe-cs2") probe = true;
            else if (arg == L"--scan-probe-cs2") scanProbe = true;
            else if (arg == L"--scan-signatures") scan = true;
            else if (arg == L"--help") {
                launcher::displayLine("FluxResearch.exe --flux-engine --scan-probe-cs2");
                launcher::displayLine("FLUX Research: read-only scans, offsets, and diagnostics only.");
                return 0;
            } else throw std::runtime_error("unknown launcher argument; use --help");
        }
        // Never expose or dispatch a loader mode from the Research executable.
        if (!observer && !diagnose && !probe && !scanProbe) scanProbe = true;
        if ((diagnose && (observer || probe || scanProbe)) ||
            (observer && (probe || scanProbe)) || (probe && scanProbe))
            throw std::runtime_error("select one research mode");
        if (scan && !diagnose) throw std::runtime_error("--scan-signatures requires diagnosis mode");
        launcher::ConsoleView::configure();
        launcher::banner();
        log.open(flux::win::appDirectory() / L"logs", "research");
        launcher::Cancellation cancel(guiCancelHandle);
        if (scanProbe) {
            launcher::status(log,"[i] Scan & Probe: first saving Diagnosis snapshot, then scanning and observing until Stop.",launcher::Tone::Muted);
            const int diagnosis=launcher::cs2Development(false,false,log,cancel,false);
            if(diagnosis!=0 || cancel.requested())return diagnosis;
            return launcher::probeCs2(log,cancel,true);
        }
        if (probe) return launcher::probeCs2(log, cancel);
        if (diagnose) return launcher::cs2Development(false, scan, log, cancel);
        return watch(log, cancel);
    } catch (const std::exception& e) { log.write(e.what()); std::cerr << e.what() << std::endl; return 2; }
}
