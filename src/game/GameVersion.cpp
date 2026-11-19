#include "GameVersion.h"
#include <algorithm>

namespace flux::game {
const ModuleInfo* GameVersion::module(std::string_view name) const noexcept {
    for (const auto& m : modules) if (m.name == name) return &m;
    return nullptr;
}
std::string GameVersion::identity() const {
    std::string result = game + ":" + platform + ":" + steamBuildId + ":" + instanceId;
    std::vector<std::string> keys;
    for (const auto& m : modules) keys.push_back(m.name + ":" + m.sha256 + ":" + std::to_string(m.base) + ":" + std::to_string(m.imageSize));
    std::sort(keys.begin(), keys.end());
    for (const auto& key : keys) result += "|" + key;
    return result;
}
bool validSha256(std::string_view text) noexcept {
    if (text.size() != 64) return false;
    for (const char c : text) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
Compatibility compareVersions(const GameVersion& expected, const GameVersion& actual, std::string& reason) {
    if (expected.game != "cs2" || actual.game != "cs2" || expected.platform != "windows-x64" || actual.platform != expected.platform) {
        reason = "unsupported game/platform"; return Compatibility::Unsupported;
    }
    if (expected.steamBuildId.empty()) { reason = "research profile is not bound to a verified installed Steam build"; return Compatibility::Unbound; }
    if (actual.steamBuildId.empty()) { reason = "installed Steam build ID is unavailable"; return Compatibility::Unsupported; }
    if (actual.steamBuildId != expected.steamBuildId) { reason = "Steam build ID mismatch"; return Compatibility::Stale; }
    for (const auto* name : {"client.dll", "engine2.dll"}) {
        const auto* e = expected.module(name); const auto* a = actual.module(name);
        if (!e || !validSha256(e->sha256)) { reason = std::string(name) + " lacks an expected SHA256"; return Compatibility::Unbound; }
        if (!a || !validSha256(a->sha256)) { reason = std::string(name) + " fingerprint unavailable"; return Compatibility::Unsupported; }
        if (a->sha256 != e->sha256 || (e->peTimestamp && e->peTimestamp != a->peTimestamp) || (e->imageSize && e->imageSize != a->imageSize)) {
            reason = std::string(name) + " fingerprint mismatch"; return Compatibility::Stale;
        }
    }
    reason = "Steam build and required module fingerprints match"; return Compatibility::Exact;
}
}
