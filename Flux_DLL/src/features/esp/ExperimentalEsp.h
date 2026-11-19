#pragma once
// Experimental, read-only box-ESP drawing for private -insecure practice.
// Does not write to game memory. All candidates remain research-only.
#include "Flux_DLL/src/menu/MenuLayout.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace flux {
namespace game { class WindowsReadOnlyMemory; }
class ExperimentalEsp {
public:
    explicit ExperimentalEsp(const std::filesystem::path& offsetPath) noexcept;
    ~ExperimentalEsp();
    ExperimentalEsp(const ExperimentalEsp&) = delete;
    ExperimentalEsp& operator=(const ExperimentalEsp&) = delete;
    std::vector<DrawCommand> draw(std::uint32_t width, std::uint32_t height) noexcept;
private:
    struct Definitions {
        std::uint64_t localPawn=0, localController=0, list=0, matrix=0;
        std::uint64_t health=0, team=0, pawnHandle=0, scene=0, origin=0;
    } o_;
    std::unique_ptr<game::WindowsReadOnlyMemory> memory_;
    std::string status_;
    std::vector<DrawCommand> cached_;
    std::uint64_t lastSample_=0;
    std::uint32_t lastWidth_=0, lastHeight_=0;
    void sample(std::uint32_t width, std::uint32_t height);
};
}
