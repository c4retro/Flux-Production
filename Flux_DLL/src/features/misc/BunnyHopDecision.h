#pragma once
// Portable, deterministic decision logic. No Windows APIs or game writes.
#include <cstdint>

namespace flux::features {
struct BunnyHopSample {
    bool enabled = false;
    bool focused = false;
    bool menuVisible = false;
    bool spaceHeld = false;
    bool validLocalPlayer = false;
    bool onGround = false;
    std::uint64_t pawn = 0;
    std::uint64_t nowMs = 0;
};
class BunnyHopDecision {
public:
    void reset() noexcept { armed_ = false; lastPawn_ = 0; lastJumpMs_ = 0; }
    // Recovery after a real airborne-to-grounded jump attempt whose effect
    // could not be observed. Caller must impose a timeout and retry cap.
    // Never permit an artificial first jump or retry across pawn changes.
    void rearmAfterUnobservedHop(std::uint64_t pawn) noexcept {
        if (pawn && lastPawn_ == pawn && lastJumpMs_) armed_ = true;
    }
    bool step(const BunnyHopSample& s) noexcept {
        // Never emit while menu is open, unfocused, not held, or player data is stale.
        if (!s.enabled || !s.focused || s.menuVisible || !s.spaceHeld ||
            !s.validLocalPlayer || !s.pawn) { reset(); return false; }
        // Never generate an artificial first jump: the actual Space press
        // begins the jump. Arm only after observing a stable airborne pawn.
        // On a pawn change, first observe the replacement airborne before
        // attempting any landing pulse.
        if (lastPawn_ && s.pawn != lastPawn_) {
            lastPawn_ = s.pawn; armed_ = false; return false;
        }
        if (!lastPawn_) lastPawn_ = s.pawn;
        if (!s.onGround) { armed_ = true; return false; }
        if (!armed_) return false;
        // A bounded interval avoids duplicate jump requests when samples jitter.
        if (lastJumpMs_ != 0 && s.nowMs - lastJumpMs_ < 90U) return false;
        armed_ = false;
        lastJumpMs_ = s.nowMs;
        return true;
    }
private:
    bool armed_ = false;
    std::uint64_t lastPawn_ = 0;
    std::uint64_t lastJumpMs_ = 0;
};
}
