#include "AutoInject.h"
#include "process/ModuleLoader.h"
#include "process/ProcessObserver.h"
#include "Shared/Windows/Support.h"
#include "Shared/Interfaces/IntegrationApi.h"
#include "src/game/WindowsGameContext.h"
#include <objbase.h>
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace injector {
namespace {
using flux::win::UniqueHandle;
struct Event {
    std::wstring name;
    UniqueHandle handle;
};
Event createEvent(const std::wstring& token, const wchar_t* suffix) {
    Event e;
    e.name = L"Local\\Flux.CS2." + token + suffix;
    e.handle.reset(CreateEventW(nullptr, TRUE, FALSE, e.name.c_str()));
    const DWORD error = GetLastError();
    if (!e.handle || error == ERROR_ALREADY_EXISTS)
        throw std::runtime_error(flux::win::win32Error("create bootstrap event", error));
    return e;
}
template<std::size_t N>
void copyWide(wchar_t (&dest)[N], const std::wstring& text) {
    if (text.size() >= N) throw std::runtime_error("bootstrap event name/path too long");
    std::copy(text.begin(), text.end(), dest);
    dest[text.size()] = 0;
}
HWND gameWindow(DWORD pid) {
    struct Search { DWORD pid; HWND best = nullptr; std::int64_t area = 0; } candidate{pid};
    EnumWindows([](HWND window, LPARAM data) -> BOOL {
        auto& result = *reinterpret_cast<Search*>(data);
        DWORD owner = 0;
        GetWindowThreadProcessId(window, &owner);
        RECT client{};
        if (owner == result.pid && IsWindowVisible(window) &&
            GetWindow(window, GW_OWNER) == nullptr && GetClientRect(window, &client)) {
            const std::int64_t area = static_cast<std::int64_t>(client.right) * client.bottom;
            if (area > result.area) { result.area = area; result.best = window; }
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&candidate));
    return candidate.best;
}
bool stopped(HANDLE event) noexcept {
    return WaitForSingleObject(event, 0) != WAIT_TIMEOUT;
}
bool waitOrStop(HANDLE event, DWORD ms) noexcept {
    return WaitForSingleObject(event, ms) != WAIT_TIMEOUT;
}
void emit(flux::win::Logger& log, const StatusSink& onStatus,
          const wchar_t* display, const char* details) {
    log.write(details);
    onStatus(display);
}
bool waitForProcessExit(DWORD pid, HANDLE stop, flux::win::Logger& log) {
    // No automatic re-injection on a failed attempt or while the same game
    // session is alive. Closing Injector never calls FluxStopV2.
    UniqueHandle game(OpenProcess(SYNCHRONIZE, FALSE, pid));
    if (game) {
        HANDLE events[2]{stop, game.get()};
        const DWORD result = WaitForMultipleObjects(2, events, FALSE, INFINITE);
        return result == WAIT_OBJECT_0 + 1;
    }
    log.write("Could not obtain CS2 lifetime handle; using bounded process-list polling");
    while (!waitOrStop(stop, 500)) {
        const auto processes = observeCs2();
        if (std::none_of(processes.begin(), processes.end(),
            [pid](const ObservedProcess& p) { return p.pid == pid; })) return true;
    }
    return false;
}
void injectOnce(DWORD pid, HANDLE stop, const std::filesystem::path& output,
                flux::win::Logger& log, const StatusSink& onStatus) {
    // A visible CS2 window can precede client/engine initialization.
    // Do not consume the sole injection attempt before the modules are ready.
    emit(log, onStatus, L"CS2 found. Waiting for DX11 modules...",
         "CS2 process/window observed; waiting for complete module inventory");
    const ULONGLONG readyStart = GetTickCount64();
    while (!stopped(stop)) {
        if (GetTickCount64() - readyStart >= 90000ULL)
            throw std::runtime_error("CS2 module readiness timed out (90 seconds)");
        try {
            const auto inventory = flux::game::inspectInstalledGame(pid);
            if (inventory.backend == "vulkan_candidate")
                throw std::runtime_error("CS2 is running Vulkan; DX11 required");
            const auto* client = inventory.version.module("client.dll");
            const auto* engine = inventory.version.module("engine2.dll");
            if (inventory.backend == "dx11_candidate" && client && engine &&
                client->base && engine->base &&
                !client->sha256.empty() && !engine->sha256.empty()) break;
        } catch (const std::exception&) {
            // Partial module inventory while the game starts is expected.
            // Never treat a transient snapshot error as permission to inject.
        }
        if (waitOrStop(stop, 750)) return;
    }
    if (stopped(stop)) return;
    HWND window = gameWindow(pid);
    if (!window) throw std::runtime_error("CS2 game window not available");
    emit(log, onStatus, L"CS2 detected. Waiting for game readiness...",
         "CS2 detected; waiting 2500ms for a stable game window");
    const ULONGLONG since = GetTickCount64();
    while (GetTickCount64() - since < 2500ULL) {
        if (waitOrStop(stop, 100)) return;
        if (!IsWindow(window) || gameWindow(pid) != window)
            throw std::runtime_error("CS2 window changed during startup");
    }
    if (stopped(stop)) return;
    GUID guid{};
    flux::win::checkHr(CoCreateGuid(&guid), "bootstrap event GUID");
    wchar_t token[40]{};
    if (!StringFromGUID2(guid, token, 40)) throw std::runtime_error("GUID text unavailable");
    auto renderer = createEvent(token, L".Renderer");
    auto frame = createEvent(token, L".Frame");
    auto ended = createEvent(token, L".Stopped");
    auto failed = createEvent(token, L".Failed");
    FluxBootstrapV2 request{};
    request.window = reinterpret_cast<std::uint64_t>(window);
    copyWide(request.settings_path, (output / L"settings.json").wstring());
    copyWide(request.renderer_event, renderer.name);
    copyWide(request.frame_event, frame.name);
    copyWide(request.stopped_event, ended.name);
    copyWide(request.failed_event, failed.name);
    emit(log, onStatus, L"CS2 ready. Loading FLUX...", "One guarded flux.dll load attempt");
    const auto loaded = launcher::loadFlux(pid, output / L"flux.dll", request, log);
    (void)loaded;
    emit(log, onStatus, L"FLUX loaded. Press Insert in CS2.",
         "flux.dll verified by module identity and SHA256; waiting for renderer confirmation");
    // Only watch startup for a bounded period; the DLL is not unloaded on GUI
    // shutdown, and this backend never repeatedly loads the same target.
    const ULONGLONG begin = GetTickCount64();
    bool rendererReady = false;
    while (!stopped(stop) && GetTickCount64() - begin < 12000ULL) {
        if (WaitForSingleObject(failed.handle.get(), 0) == WAIT_OBJECT_0)
            throw std::runtime_error("FLUX runtime reported integration failure; inspect integration log");
        if (!rendererReady && WaitForSingleObject(renderer.handle.get(), 0) == WAIT_OBJECT_0) {
            rendererReady = true;
            emit(log, onStatus, L"FLUX ready. Press Insert in CS2.", "DX11 renderer reported ready");
        }
        if (WaitForSingleObject(frame.handle.get(), 0) == WAIT_OBJECT_0) {
            emit(log, onStatus, L"FLUX active. Press Insert for menu.",
                 "Target confirmed first menu frame");
            return;
        }
        if (WaitForSingleObject(ended.handle.get(), 0) == WAIT_OBJECT_0) {
            throw std::runtime_error("FLUX runtime stopped; review integration log");
        }
        if (waitOrStop(stop, 100)) break;
    }
    if (!stopped(stop)) {
        emit(log, onStatus,
             rendererReady ? L"FLUX ready. Press Insert in CS2." : L"FLUX loaded. Check game renderer...",
             rendererReady ? "Renderer ready; overlay frame may be absent while menu and Box are hidden" :
                             "Renderer not yet confirmed within 12 seconds; no second injection attempted");
    }
}
}
AutoInjectExitReason runAutoInject(
    HANDLE shutdown,
    const std::filesystem::path& output,
    const StatusSink& onStatus) noexcept {
    flux::win::Logger log;
    try {
        log.open(output / L"logs", "injector");
        emit(log, onStatus, L"Waiting for Counter-Strike 2...", "Auto-injector started; one attempt per CS2 process lifetime");
        while (!stopped(shutdown)) {
            DWORD pid = 0;
            try {
                const auto games = observeCs2();
                if (games.size() == 1 && games.front().visibleWindow)
                    pid = games.front().pid;
                else if (games.size() > 1)
                    onStatus(L"Multiple CS2 processes. Close extras.");
            } catch (const std::exception& e) {
                log.write(e.what());
            }
            if (!pid) {
                if (waitOrStop(shutdown, 500)) break;
                continue;
            }
            try { injectOnce(pid, shutdown, output, log, onStatus); }
            catch (const std::exception& e) {
                log.write(std::string("CS2 load attempt failed: ") + e.what());
                const std::string reason = e.what();
                if (reason.find("already loaded") != std::string::npos)
                    onStatus(L"FLUX already loaded. Waiting for CS2 restart.");
                else
                    onStatus(L"Load failed. See injector logs. Waiting for restart.");
            }
            if (stopped(shutdown))
                return AutoInjectExitReason::Shutdown;

            bool gameExited = false;
            try {
                gameExited = waitForProcessExit(pid, shutdown, log);
            } catch (const std::exception& e) {
                log.write(e.what());
            }

            if (stopped(shutdown))
                return AutoInjectExitReason::Shutdown;

            if (gameExited) {
                log.write("CS2 session ended; injector closing");
                return AutoInjectExitReason::GameExited;
            }
        }

        return AutoInjectExitReason::Shutdown;
    } catch (const std::exception& e) {
        log.write(e.what());
        onStatus(L"Injector error. See logs.");
        return AutoInjectExitReason::FatalError;
    }
}
} // namespace injector
