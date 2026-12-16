#pragma once
#include "Shared/Types/Settings.h"
#include <cstdint>
#include <string_view>

namespace flux::features::aim {

enum class AimGameModePolicy : std::uint8_t {
    Unknown,
    Team,
    FreeForAll
};

inline constexpr AimGameModePolicy classifyAimGameModeRtti(
    std::string_view rtti) noexcept {
    if (rtti.find("CCSGameModeRules_Deathmatch") != std::string_view::npos)
        return AimGameModePolicy::FreeForAll;
    if (rtti.find("CCSGameModeRules_Noop") != std::string_view::npos)
        return AimGameModePolicy::Team;
    return AimGameModePolicy::Unknown;
}

inline constexpr bool aimPlayersSelectorLocked(
    AimGameModePolicy policy) noexcept {
    return policy != AimGameModePolicy::Unknown;
}

inline constexpr int effectiveAimPlayers(
    AimGameModePolicy policy,
    int persistedSelection) noexcept {
    if (policy == AimGameModePolicy::Team)
        return flux::kMinAimPlayers;
    if (policy == AimGameModePolicy::FreeForAll)
        return flux::kMaxAimPlayers;
    return flux::normalizeAimPlayers(persistedSelection);
}

} // namespace flux::features::aim
