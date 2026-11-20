#pragma once
#include "diagnostics/Console.h"
#include "src/game/WindowsGameContext.h"
#include <filesystem>
#include <string>
#include <cstddef>
namespace launcher {
struct CandidateLiveSummary {
    std::string status="not_started";
    std::filesystem::path jsonl;
    std::size_t samples=0, pawnSamples=0, groundSamples=0, geometrySamples=0, skeletonCandidates=0, bonePointerCandidates=0, boneSearchSnapshots=0;
};
// Read-only, narrowly bounded hypothesis sampling; never certifies or activates offsets.
CandidateLiveSummary captureCandidateResearch(DWORD pid,
    const flux::game::InstalledGame& installed,const std::filesystem::path& candidateDirectory,
    Cancellation& cancel,flux::win::Logger& log,
    bool interactiveProbe = false);
}
