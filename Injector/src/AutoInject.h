#pragma once
// Injector-only runtime. The Research project never links this interface.
#include <windows.h>
#include <filesystem>
#include <functional>
#include <string>

namespace injector {
using StatusSink = std::function<void(const std::wstring&)>;
enum class AutoInjectExitReason {
    Shutdown,
    GameExited,
    FatalError
};

// Waits for one visible CS2 session, loads exactly once for that process
// lifetime, observes bootstrap status, and returns when that tracked CS2
// session exits. It never re-arms for a second CS2 process.
AutoInjectExitReason runAutoInject(
    HANDLE shutdown,
    const std::filesystem::path& outputDirectory,
    const StatusSink& status) noexcept;
}
