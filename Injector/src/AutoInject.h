#pragma once
// Injector-only runtime. The Research project never links this interface.
#include <windows.h>
#include <filesystem>
#include <functional>
#include <string>

namespace injector {
using StatusSink = std::function<void(const std::wstring&)>;
// Waits for one visible CS2 session, loads exactly once per process lifetime,
// observes bootstrap status, and returns to waiting after CS2 exits.
void runAutoInject(HANDLE shutdown, const std::filesystem::path& outputDirectory,
                   const StatusSink& status) noexcept;
}
