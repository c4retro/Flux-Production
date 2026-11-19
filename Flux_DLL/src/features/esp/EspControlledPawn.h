#pragma once
// FLUX v0.2.51 candidate for pinned CS2 build 26772654 only.
// The client CCSPlayerController schema separates current player control from
// direct local pawn identity during a bot takeover. These are research field
// candidates, not offsets validated across game builds.
#include <cstdint>

namespace flux::features {
inline constexpr std::uint64_t kControllingBotFieldCandidate = 0x920;
inline constexpr std::uint64_t kControllerPawnAliveFieldCandidate = 0x934;
inline constexpr std::uint64_t kOriginalBotControllerFieldCandidate = 0x950;

enum class ControlledPawnMode : std::uint8_t { Unavailable, OwnPawn, BotTakeover };
struct ControlledPawnSelection {
    std::uint64_t pawn = 0;
    ControlledPawnMode mode = ControlledPawnMode::Unavailable;
};

// No implicit observer-camera or spectator fallback. An ordinary controller
// must match dwLocalPlayerPawn; a takeover must be explicitly flagged and
// linked to the original bot controller. Remaining in-game checks independently
// require health, team consistency, and a valid entity-list pawn.
constexpr ControlledPawnSelection chooseControlledPawn(
    std::uint64_t directPawn,
    std::uint64_t controllerPawn,
    std::uint8_t controllingBot,
    std::uint8_t controllerReportsAlive,
    bool originalBotControllerLinked) noexcept {
    if (!controllerPawn || controllingBot > 1 || controllerReportsAlive > 1) return {};
    if (controllingBot == 1) {
        if (!originalBotControllerLinked) return {};
        return {controllerPawn, ControlledPawnMode::BotTakeover};
    }
    if (controllerReportsAlive == 1 && directPawn != 0 && directPawn == controllerPawn)
        return {controllerPawn, ControlledPawnMode::OwnPawn};
    return {};
}
} // namespace flux::features
