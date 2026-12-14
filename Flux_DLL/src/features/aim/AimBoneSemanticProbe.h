#pragma once
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "Flux_DLL/src/features/aim/AimRuntimeAcquisition.h"
#include "src/game/WindowsGameContext.h"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace flux::features::aim {

// Read-only owner-validation aid. This deliberately does not produce a trusted
// SemanticBoneBinding. It only labels plausible raw source indices for one
// visible enemy so an exact model-specific mapping can be observed locally.
class AimBoneSemanticProbe {
public:
    explicit AimBoneSemanticProbe(const std::filesystem::path& offsetPath) noexcept;
    AimBoneSemanticProbe(const AimBoneSemanticProbe&) = delete;
    AimBoneSemanticProbe& operator=(const AimBoneSemanticProbe&) = delete;

    std::vector<DrawCommand> draw(
        std::uint32_t width,
        std::uint32_t height) noexcept;

private:
    void initialize() noexcept;
    std::vector<DrawCommand> sample(
        std::uint32_t width,
        std::uint32_t height);

    game::OffsetProfile profile_;
    AimRuntimeOffsets offsets_{};
    game::GameVersion expectedVersion_;
    std::uint64_t viewMatrixOffset_ = 0;
    std::uint64_t moduleBase_ = 0;
    std::unique_ptr<game::WindowsReadOnlyMemory> memory_;

    enum class State : std::uint8_t {
        Disabled,
        Idle,
        Ready,
        Rejected
    };
    State state_ = State::Disabled;
    std::chrono::steady_clock::time_point lastSample_{};
    std::vector<DrawCommand> cache_;
};

} // namespace flux::features::aim
