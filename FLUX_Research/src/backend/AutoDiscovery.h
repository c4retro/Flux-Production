#pragma once
#include "diagnostics/Console.h"
#include "src/game/Offsets.h"
#include "src/game/WindowsGameContext.h"
#include <filesystem>
#include <string>

namespace launcher {
struct AutoDiscoveryResult {
    std::string status = "not_started";
    std::filesystem::path directory;
    std::filesystem::path summaryPath;
    std::string detail;
    bool candidatesWritten = false;
    bool reused = false;
    std::size_t offsetCandidateCount = 0;
};

// Called inside FLUX's hidden GUI worker. This is the native Dumper's read-only
// acquisition code, NOT a helper executable. Never modifies active offsets.json.
// Discovery results are evidence for manual or separate live validation only.
AutoDiscoveryResult autoDiscoverCandidateData(
    DWORD pid, const flux::game::InstalledGame& installed,
    const flux::game::OffsetProfile* existing,
    flux::win::Logger& log, Cancellation& cancel,
    bool interactiveProbe = false);
}
