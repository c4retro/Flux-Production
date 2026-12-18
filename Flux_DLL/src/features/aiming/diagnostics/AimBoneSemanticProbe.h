#pragma once
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "Flux_DLL/src/features/aiming/AimRuntimeAcquisition.h"
#include "src/game/WindowsGameContext.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace flux::features::aim {

bool aimBoneSemanticProbeEnabled() noexcept;
void setAimBoneSemanticProbeEnabled(bool enabled) noexcept;

// Read-only owner-validation aid. This deliberately does not produce a trusted
// SemanticBoneBinding. It locks one enemy and reports only the raw source index
// nearest the screen center so semantic positions can be observed locally
// without flooding the renderer with per-bone text.
class AimBoneSemanticProbe {
public:
    explicit AimBoneSemanticProbe(const std::filesystem::path& offsetPath) noexcept;
    AimBoneSemanticProbe(const AimBoneSemanticProbe&) = delete;
    AimBoneSemanticProbe& operator=(const AimBoneSemanticProbe&) = delete;

    std::vector<DrawCommand> draw(
        std::uint32_t width,
        std::uint32_t height) noexcept;

private:
    struct ProbePoint {
        std::uint16_t index = 0;
        SemanticVec3 world{};
    };

    static constexpr std::size_t kProbeBoneCount = 128;

    void initialize() noexcept;
    void resetForToggle() noexcept;
    bool refreshWorldSnapshot(
        const std::array<float,16>& matrix,
        std::uint32_t width,
        std::uint32_t height) noexcept;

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

    std::uint64_t observedToggleGeneration_ = 0;
    std::uint64_t lockedPawn_ = 0;
    std::uint64_t lockedScene_ = 0;
    std::string lockedModelName_;

    std::chrono::steady_clock::time_point lastSnapshot_{};
    std::array<ProbePoint,kProbeBoneCount> points_{};
    std::size_t pointCount_ = 0;
    std::string status_;
};

} // namespace flux::features::aim
