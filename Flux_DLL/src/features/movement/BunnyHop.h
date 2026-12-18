#pragma once
// Windows-only experimental SPACE input adapter. Reads game state and
// emits one keyboard release/press pair per observed landing. No wheel events,
// extra bindings, or game-memory writes. OS input delivery is not proof that
// CS2 consumed the key edges.
#include "Flux_DLL/src/features/movement/BunnyHopDecision.h"
#include "src/game/WindowsGameContext.h"
#include "src/game/GameVersion.h"
#include <filesystem>
#include "Shared/Windows/Support.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>
#include <memory>
#include <string>

namespace flux {
class BunnyHop {
public:
    explicit BunnyHop(const std::filesystem::path& offsetPath) noexcept;
    ~BunnyHop();
    BunnyHop(const BunnyHop&) = delete;
    BunnyHop& operator=(const BunnyHop&) = delete;
    void tick(bool enabled, bool focused, bool menuVisible, bool spaceHeld,
              std::uint64_t nowMs, win::Logger& log) noexcept;
    void reset() noexcept { wantSample_.store(false); decision_.reset(); awaitingHop_ = false;
                            consecutiveMisses_ = 0; suspendedUntilSpaceRelease_ = false; }
private:
    struct Definitions {
        std::uint64_t localPawn=0, localController=0, entityList=0;
        std::uint64_t pawnHandle=0, health=0, lifeState=0, flags=0;
    } o_;
    game::GameVersion expectedVersion_;
    bool profileReady_ = false;
    bool readGrounded(std::uint64_t& pawn, bool& grounded, const char*& failure) noexcept;
    void initialize(win::Logger& log) noexcept;
    void sampleLoop(std::stop_token stop, win::Logger& log) noexcept;
    struct GroundSample {
        bool valid=false, grounded=false;
        std::uint64_t pawn=0, whenMs=0;
        const char* failure="ground sample starting";
    };
    features::BunnyHopDecision decision_;
    std::unique_ptr<game::WindowsReadOnlyMemory> memory_;
    std::uint64_t moduleBase_ = 0;
    bool checked_ = false;
    std::atomic<bool> permitted_{false};
    bool loggedFirstPulse_ = false;
    std::uint64_t pulses_ = 0;
    std::uint64_t successfulHops_ = 0;
    std::uint32_t consecutiveMisses_ = 0;
    std::uint64_t pendingPawn_ = 0;
    std::uint64_t pendingSinceMs_ = 0;
    bool awaitingHop_ = false;
    bool suspendedUntilSpaceRelease_ = false;
    std::string lastFailure_;
    unsigned diagnosticsLogged_ = 0;
    std::atomic<bool> wantSample_{false};
    std::mutex groundMutex_;
    GroundSample latestGround_;
    // Join before destroying memory, cached data or the logger owner.
    std::jthread sampler_;
};
}
