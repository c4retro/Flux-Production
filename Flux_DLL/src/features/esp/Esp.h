#pragma once
// Read-only ESP visualizer. Game data is acquired once per frame into a bounded
// snapshot; slower-changing labels use small per-slot caches to protect Present.
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "src/game/GameVersion.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace flux {

struct EspDisplayOptions {
    int playerFilter = 1;
    bool box = false;
    bool health = false;
    bool armor = false;
    bool playerName = false;
    bool weapon = false;
    bool any() const noexcept { return box || health || armor || playerName || weapon; }
};

class Esp {
public:
    explicit Esp(const std::filesystem::path& offsetPath) noexcept;
    ~Esp();
    Esp(const Esp&) = delete;
    Esp& operator=(const Esp&) = delete;
    std::vector<DrawCommand> draw(std::uint32_t width,std::uint32_t height,
                                  const EspDisplayOptions& options) noexcept;
private:
    struct Definitions {
        std::uint64_t localPawn=0,localController=0,list=0,matrix=0;
        std::uint64_t health=0,team=0,pawnHandle=0;
        std::uint64_t controllingBot=0,controllerAlive=0,originalController=0;
        std::uint64_t scene=0,origin=0;
        std::uint64_t armor=0,playerName=0;
        std::uint64_t weaponServices=0,activeWeapon=0;
        std::uint64_t attributeManager=0,item=0,itemDefinition=0;
    } o_;
    struct CacheEntry {
        std::uint64_t controller=0,pawn=0;
        std::string name;
        std::string_view weapon="UNKNOWN";
        std::uint16_t weaponDefinition=0;
        std::chrono::steady_clock::time_point nameAt{};
        std::chrono::steady_clock::time_point weaponAt{};
    };
    game::GameVersion expectedVersion_;
    enum class Init : std::uint8_t { NoOffsets, InvalidProfile, Idle, Starting, Ready, Rejected };
    void initialize() noexcept;
    std::vector<DrawCommand> drawLive(std::uint32_t width,std::uint32_t height,
                                      const EspDisplayOptions& options);
    std::uint64_t moduleBase_=0;
    std::array<CacheEntry,65> cache_{};
    std::atomic<Init> init_{Init::NoOffsets};
    std::jthread initWorker_;
};

} // namespace flux
