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
int wmain(int argc, wchar_t** argv) {
    flux::win::Logger log;
    try {
        bool observer = false, cs2 = false, diagnose = false, probe = false, scan = false;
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
            else if (arg == L"--cs2") cs2 = true;
            else if (arg == L"--diagnose-cs2") diagnose = true;
            else if (arg == L"--probe-cs2") probe = true;
            else if (arg == L"--scan-signatures") scan = true;
            else if (arg == L"--help") {
                std::cout << "injector.exe [--cs2] [--scan-signatures]\n"
                    "injector.exe --watch-cs2\n"
                    "injector.exe --diagnose-cs2 [--scan-signatures]\n"
                    "injector.exe --probe-cs2 (read-only event log + detailed JSONL; build guarded)\n"
                    "Default: wait for CS2, check DX11 compatibility, and load Flux automatically.\n"
                    "Only use with a private -insecure CS2 session.\n"
                    "Research-only offsets require local gameplay validation.\n";
                return 0;
            } else throw std::runtime_error("unknown launcher argument; use --help");
        }
        // Plain double-click keeps the already-verified normal CS2 workflow.
        if (!observer && !diagnose && !probe) cs2 = true;
        if ((cs2 && (observer || diagnose || probe)) ||
            (diagnose && (observer || probe)) || (observer && probe))
            throw std::runtime_error("select one CS2, diagnostics, observer, or probe mode");
        if (scan && !cs2 && !diagnose)
            throw std::runtime_error("--scan-signatures requires CS2 or diagnostics mode");
        launcher::ConsoleView::configure();
        launcher::banner();
        log.open(flux::win::appDirectory() / L"logs", "injector");
        launcher::Cancellation cancel(guiCancelHandle);
        if (probe) return launcher::probeCs2(log, cancel);
        if (cs2 || diagnose) {
            if (cs2) launcher::status(log, "[i] Waiting for CS2. Private -insecure DX11 sessions only. Q/Esc to cancel.", launcher::Tone::Muted);
            return launcher::cs2Development(cs2, scan, log, cancel);
        }
        return watch(log, cancel);
    } catch (const std::exception& e) { log.write(e.what()); std::cerr << e.what() << std::endl; return 2; }
}
