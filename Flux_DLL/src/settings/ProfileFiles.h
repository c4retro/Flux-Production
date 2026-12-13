#pragma once
#include "Flux_DLL/src/settings/ProfileNames.h"
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace flux {
inline std::filesystem::path profileSaveDirectory(
    const std::filesystem::path& settingsPath) {
    return settingsPath.parent_path() / "saves";
}

// Refuse all user-controlled paths. Only a filename stem previously shown in
// Load Profile is allowed, and only a regular .json file may be removed.
inline bool validProfileFilenameStem(std::string_view name) noexcept {
    if (name.empty() || name.size() > kMaxProfileNameLength) return false;
    for (const char c : name) {
        const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '-';
        if (!valid) return false;
    }
    return true;
}

inline bool removeNamedProfile(const std::filesystem::path& directory,
                               std::string_view name, std::string& error) {
    if (!validProfileFilenameStem(name)) {
        error = "invalid profile name";
        return false;
    }
    try {
        const auto file = directory / (std::string(name) + ".json");
        std::error_code ec;
        const auto state = std::filesystem::symlink_status(file, ec);
        if (ec || !std::filesystem::is_regular_file(state)) {
            error = ec ? ec.message() : "profile file is not a regular file";
            return false;
        }
        if (!std::filesystem::remove(file, ec)) {
            error = ec ? ec.message() : "profile was not removed";
            return false;
        }
        error.clear();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}
} // namespace flux
