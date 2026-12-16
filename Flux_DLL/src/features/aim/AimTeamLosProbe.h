#pragma once
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "Flux_DLL/src/features/aim/AimRuntimeAcquisition.h"
#include "src/game/WindowsGameContext.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace flux::features::aim {

bool aimTeamLosProbeEnabled() noexcept;
void setAimTeamLosProbeEnabled(bool enabled) noexcept;

// Read-only exact-build teammate line-of-sight proof. F9 locks one living
// same-team player near the crosshair and reports a Source 2 client trace.
// It never feeds AimAssist or changes targeting behavior.
class AimTeamLosProbe {
public:
    explicit AimTeamLosProbe(const std::filesystem::path& offsetPath) noexcept;
    AimTeamLosProbe(const AimTeamLosProbe&) = delete;
    AimTeamLosProbe& operator=(const AimTeamLosProbe&) = delete;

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
    game::GameVersion expectedVersion_;
    std::uint64_t viewMatrixOffset_=0;
    std::uint64_t traceShapeRva_=0;
    std::uint64_t initTraceFilterRva_=0;
    std::uint64_t traceManagerRva_=0;
    std::uint64_t moduleBase_=0;
    std::uint64_t moduleSize_=0;
    std::unique_ptr<game::WindowsReadOnlyMemory> memory_;

    State state_=State::Disabled;
    std::uint64_t observedToggleGeneration_=0;
    std::uint64_t lockedPawn_=0;
    std::uint32_t lockedControllerSlot_=0;
    std::chrono::steady_clock::time_point lastRefresh_{};
    std::string status_;
};

} // namespace flux::features::aim
