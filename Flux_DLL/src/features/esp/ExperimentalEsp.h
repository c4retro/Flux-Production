#pragma once
// Experimental, read-only Box ESP for private -insecure practice.
// Process scans happen in a worker, never in the game's Present callback.
#include "Flux_DLL/src/menu/MenuLayout.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace flux {
namespace game { class WindowsReadOnlyMemory; }
class ExperimentalEsp {
public:
    explicit ExperimentalEsp(const std::filesystem::path& offsetPath) noexcept;
    ~ExperimentalEsp();
    ExperimentalEsp(const ExperimentalEsp&) = delete;
    ExperimentalEsp& operator=(const ExperimentalEsp&) = delete;
    void setEnabled(bool enabled) noexcept;
    std::vector<DrawCommand> draw(std::uint32_t width, std::uint32_t height,
                                  int playerFilter) noexcept;
private:
    struct Definitions {
        std::uint64_t localPawn=0, localController=0, list=0, matrix=0;
        std::uint64_t health=0, team=0, pawnHandle=0, scene=0, origin=0;
    } o_;
    struct Player {
        std::uint64_t pawn=0;
        std::uint8_t team=0;
        std::array<float,3> feet{};
    };
    struct Snapshot {
        std::array<float,16> matrix{};
        std::vector<Player> players;
        std::uint8_t localTeam=0;
        unsigned controllers=0, pawns=0, enemies=0, origins=0;
        std::uint64_t whenMs=0;
        std::string status="waiting for Box ESP worker";
    };
    struct SmoothRect {
        float x=0,y=0,w=0,h=0;
        std::uint64_t whenMs=0;
    };
    Snapshot sample(const game::WindowsReadOnlyMemory& memory) const;
    void run(std::stop_token stop) noexcept;
    void publish(Snapshot next) noexcept;
    std::mutex snapshotMutex_;
    Snapshot latest_;
    std::unordered_map<std::uint64_t,SmoothRect> smooth_;
    std::atomic<bool> enabled_{false};
    bool offsetReady_=false;
    int lastFilter_=-1;
    // Declared last so the jthread joins before mutex, caches or offsets die.
    std::jthread worker_;
};
}
