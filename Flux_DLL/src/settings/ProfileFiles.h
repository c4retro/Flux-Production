#pragma once
#include "Flux_DLL/src/settings/ProfileNames.h"
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace flux {
inline bool reservedProfileFilenameStem(std::string_view name) noexcept {
    auto equalsInsensitive = [](std::string_view left, std::string_view right) noexcept {
        if (left.size() != right.size()) return false;
        for (std::size_t i = 0; i < left.size(); ++i)
            if (lowercaseAscii(left[i]) != lowercaseAscii(right[i])) return false;
        return true;
    };
    return equalsInsensitive(name, "settings") || equalsInsensitive(name, "offsets");
}

// Named menu profiles live beside the DLL/Injector, so reserved production
// JSON filenames must never be accepted as profile names.
inline bool validProfileFilenameStem(std::string_view name) noexcept {
    if (name.empty() || name.size() > kMaxProfileNameLength ||
        reservedProfileFilenameStem(name)) return false;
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
