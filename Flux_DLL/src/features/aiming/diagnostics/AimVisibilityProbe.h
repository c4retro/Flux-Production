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

bool aimVisibilityProbeEnabled() noexcept;
void setAimVisibilityProbeEnabled(bool enabled) noexcept;

// Read-only exact-build visibility proof. It deliberately does not feed aim
// selection. F7 locks one living player near the crosshair and reports the
// generated spotted-state fields plus the local-controller mask bit candidates.
class AimVisibilityProbe {
public:
    explicit AimVisibilityProbe(const std::filesystem::path& offsetPath) noexcept;
    AimVisibilityProbe(const AimVisibilityProbe&) = delete;
    AimVisibilityProbe& operator=(const AimVisibilityProbe&) = delete;

    std::vector<DrawCommand> draw(
        std::uint32_t width,
        std::uint32_t height) noexcept;

private:
    enum class State : std::uint8_t { Disabled, Idle, Ready, Rejected };

    void initialize() noexcept;
    void resetForToggle() noexcept;
    bool refresh(
        const std::array<float,16>& matrix,
        std::uint32_t width,
        std::uint32_t height) noexcept;

    game::OffsetProfile profile_;
    AimRuntimeOffsets offsets_{};
    AimVisibilityOffsets visibility_{};
    game::GameVersion expectedVersion_;
    std::uint64_t viewMatrixOffset_ = 0;
    std::uint64_t moduleBase_ = 0;
    std::unique_ptr<game::WindowsReadOnlyMemory> memory_;

    State state_ = State::Disabled;
    std::uint64_t observedToggleGeneration_ = 0;
    std::uint64_t lockedPawn_ = 0;
    std::uint32_t lockedControllerSlot_ = 0;
    std::chrono::steady_clock::time_point lastRefresh_{};
    std::string status_;
};

} // namespace flux::features::aim
