#pragma once
// FLUX bot-control candidates: original build 26772654; same schema fields
// independently observed in the user's 26798866 read-only schema dump.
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
// its direct pawn must match the pawn owned by the original bot controller. Remaining in-game checks independently
// require health, team consistency, and a valid entity-list pawn.
constexpr ControlledPawnSelection chooseControlledPawn(
    std::uint64_t directPawn,
    std::uint64_t controllerPawn,
    std::uint64_t originalBotControllerPawn,
    std::uint8_t controllingBot,
    std::uint8_t controllerReportsAlive,
    bool originalBotControllerLinked) noexcept {
    if (!controllerPawn || controllingBot > 1 || controllerReportsAlive > 1) return {};
    if (controllingBot == 1) {
        // Probe 7824 (2026-11-19): after takeover, dwLocalPlayerPawn follows
        // the living bot, while localController->m_hPlayerPawn still refers to
        // the *dead original human* pawn. Do NOT select controllerPawn here.
        // Match the direct pawn to the separate original bot controller's
        // indexed pawn before accepting it; never use an arbitrary observer.
        if (!originalBotControllerLinked || !directPawn ||
            !originalBotControllerPawn || directPawn != originalBotControllerPawn)
            return {};
        return {directPawn, ControlledPawnMode::BotTakeover};
    }
    if (controllerReportsAlive == 1 && directPawn != 0 && directPawn == controllerPawn)
        return {controllerPawn, ControlledPawnMode::OwnPawn};
    return {};
}
} // namespace flux::features
