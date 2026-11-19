#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace flux::game {
struct ModuleInfo {
    std::string name;
    std::uint64_t base = 0, imageSize = 0;
    std::uint32_t peTimestamp = 0;
    std::string sha256;
};
struct GameVersion {
    std::string game = "cs2", platform = "windows-x64", steamBuildId;
    std::string instanceId; // PID + process creation time for runtime proofs.
    std::vector<ModuleInfo> modules;
    const ModuleInfo* module(std::string_view name) const noexcept;
    std::string identity() const;
};
enum class Compatibility { Exact, Unbound, Stale, Unsupported };
bool validSha256(std::string_view text) noexcept;
Compatibility compareVersions(const GameVersion& expected, const GameVersion& observed, std::string& reason);
}
