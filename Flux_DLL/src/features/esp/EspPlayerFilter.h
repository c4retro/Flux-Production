#pragma once
// Portable policy for the existing persisted Players selection.
#include <cstdint>
namespace flux::features {
// Stored profile values: 0=ALL, 1=ENEMY, 2=TEAM. Never draw the local pawn.
constexpr bool espPlayerIncluded(int mode, std::uint8_t localTeam, std::uint8_t otherTeam) noexcept {
    if ((localTeam != 2 && localTeam != 3) || (otherTeam != 2 && otherTeam != 3)) return false;
    if (mode == 0) return true;
    if (mode == 1) return otherTeam != localTeam;
    if (mode == 2) return otherTeam == localTeam;
    return false; // invalid profiles fail closed
}
}
