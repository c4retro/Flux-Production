#pragma once
// Windows-only experimental SPACE input adapter. Reads game state and
// emits one keyboard release/press pair per observed landing. No wheel events,
// extra bindings, or game-memory writes. OS input delivery is not proof that
// CS2 consumed the key edges.
#include "Flux_DLL/src/features/misc/BunnyHopDecision.h"
#include "src/game/WindowsGameContext.h"
#include "Shared/Windows/Support.h"
#include <cstdint>
#include <memory>
#include <string>

namespace flux {
class BunnyHopRuntime {
public:
    BunnyHopRuntime() = default;
    ~BunnyHopRuntime();
    BunnyHopRuntime(const BunnyHopRuntime&) = delete;
    BunnyHopRuntime& operator=(const BunnyHopRuntime&) = delete;
    void tick(bool enabled, bool focused, bool menuVisible, bool spaceHeld,
              std::uint64_t nowMs, win::Logger& log) noexcept;
    void reset() noexcept { decision_.reset(); awaitingHop_ = false; }
private:
    bool readGrounded(std::uint64_t& pawn, bool& grounded, const char*& failure) noexcept;
    void initialize(win::Logger& log) noexcept;
    features::BunnyHopDecision decision_;
    std::unique_ptr<game::WindowsReadOnlyMemory> memory_;
    std::uint64_t moduleBase_ = 0;
    bool checked_ = false;
    bool permitted_ = false;
    bool loggedFirstPulse_ = false;
    std::uint64_t pulses_ = 0;
    std::uint64_t successfulHops_ = 0;
    std::uint32_t consecutiveMisses_ = 0;
    std::uint64_t pendingPawn_ = 0;
    std::uint64_t pendingSinceMs_ = 0;
    bool awaitingHop_ = false;
    std::string lastFailure_;
    unsigned diagnosticsLogged_ = 0;
};
}
