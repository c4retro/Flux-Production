#pragma once
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "Flux_DLL/src/features/aim/AimRuntimeAcquisition.h"
#include "Flux_DLL/src/features/aim/AimGameModePolicy.h"
#include "src/game/WindowsGameContext.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace flux::features::aim {

bool aimGameModeProbeEnabled() noexcept;
void setAimGameModeProbeEnabled(bool enabled) noexcept;

// Read-only exact-build mode-rules proof. F8 reports the concrete
// C_CSGameRules.m_pGameModeRules RTTI identity when available and always
// reports the client.dll-relative vtable RVA as a fallback diagnostic.
class AimGameModeProbe {
public:
    explicit AimGameModeProbe(const std::filesystem::path& offsetPath) noexcept;
    AimGameModeProbe(const AimGameModeProbe&) = delete;
    AimGameModeProbe& operator=(const AimGameModeProbe&) = delete;

    std::vector<DrawCommand> draw(
        std::uint32_t width,
        std::uint32_t height) noexcept;

    AimGameModePolicy policy() noexcept;

private:
    enum class State : std::uint8_t { Disabled, Idle, Ready, Rejected };

    void initialize() noexcept;
    void resetForToggle() noexcept;
    void poll() noexcept;
    bool refresh() noexcept;
    bool inClientImage(std::uint64_t address,std::size_t size) const noexcept;
    bool rttiNameFromVtable(std::uint64_t vtable,std::string& name) const noexcept;

    game::OffsetProfile profile_;
    game::GameVersion expectedVersion_;
    std::uint64_t gameRulesOffset_ = 0;
    std::uint64_t modeRulesOffset_ = 0;
    std::uint64_t clientBase_ = 0;
    std::uint64_t clientSize_ = 0;
    std::unique_ptr<game::WindowsReadOnlyMemory> memory_;

    State state_ = State::Disabled;
    std::uint64_t observedToggleGeneration_ = 0;
    std::chrono::steady_clock::time_point lastRefresh_{};
    AimGameModePolicy policy_ = AimGameModePolicy::Unknown;
    std::string status_;
};

} // namespace flux::features::aim
