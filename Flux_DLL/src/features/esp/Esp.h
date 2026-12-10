#pragma once
// Experimental read-only Box ESP: current-frame positions only.
// DX11 renders geometry; it does not supply CS2 player/entity state.
// Expensive disk/module fingerprint validation happens once off the render thread.
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "src/game/GameVersion.h"
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <thread>
#include <vector>

namespace flux {
class Esp {
public:
    explicit Esp(const std::filesystem::path& offsetPath) noexcept;
    ~Esp();
    Esp(const Esp&) = delete;
    Esp& operator=(const Esp&) = delete;
    std::vector<DrawCommand> draw(std::uint32_t width, std::uint32_t height,
                                  int playerFilter) noexcept;
private:
    struct Definitions {
        std::uint64_t localPawn=0, localController=0, list=0, matrix=0;
        std::uint64_t health=0, team=0, pawnHandle=0;
        std::uint64_t controllingBot=0, controllerAlive=0, originalController=0;
        std::uint64_t scene=0, origin=0;
    } o_;
    game::GameVersion expectedVersion_;
    enum class Init : std::uint8_t { NoOffsets, Idle, Starting, Ready, Rejected };
    void initialize() noexcept;
    std::vector<DrawCommand> drawLive(std::uint32_t width, std::uint32_t height,
                                      int playerFilter) const;
    // Readers may use moduleBase_ only after observing Ready with acquire.
    std::uint64_t moduleBase_=0;
    std::atomic<Init> init_{Init::NoOffsets};
    std::jthread initWorker_; // initialized last; joined before init state/offsets die
};
}
