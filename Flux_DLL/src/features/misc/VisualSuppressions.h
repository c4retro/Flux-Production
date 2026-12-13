#pragma once
#include "Shared/Windows/Support.h"
#include "src/game/GameVersion.h"

#include <cstdint>
#include <filesystem>

namespace flux::features {

// Private/offline visual suppression only. Build-specific field locations come
// exclusively from the generated FLUX profile. No generic memory-write or
// arbitrary console-command surface is exposed.
class VisualSuppressions {
public:
    explicit VisualSuppressions(const std::filesystem::path& offsetPath) noexcept;
    ~VisualSuppressions();

    VisualSuppressions(const VisualSuppressions&) = delete;
    VisualSuppressions& operator=(const VisualSuppressions&) = delete;

    void tick(bool noFlash, bool noSmoke, flux::win::Logger& log) noexcept;
    void reset() noexcept;

private:
    struct Definitions {
        std::uint64_t localPawn = 0;
        std::uint64_t health = 0;
        std::uint64_t lifeState = 0;

        std::uint64_t flashScreenshotAlpha = 0;
        std::uint64_t flashOverlayAlpha = 0;
        std::uint64_t flashMaxAlpha = 0;
        std::uint64_t flashDuration = 0;

        std::uint64_t smokeOverlayAlpha = 0;
        std::uint64_t smokeAge = 0;

        // Presence/provenance gate only. Runtime obtains the named interface
        // from engine2's exported CreateInterface and verifies this candidate
        // resolves to the same object (directly or through one pointer).
        std::uint64_t engineClientCandidate = 0;
    } o_;

    bool initialize(flux::win::Logger& log) noexcept;
    bool readLocalPawn(std::uint64_t& pawn) noexcept;

    void applyNoFlash(std::uint64_t pawn, flux::win::Logger& log) noexcept;
    void restoreFlashMaxAlpha() noexcept;
    void applyNoSmokeOverlay(std::uint64_t pawn, flux::win::Logger& log) noexcept;

    bool resolveSmokeCommand(flux::win::Logger& log) noexcept;
    bool setSmokeVolumeHidden(bool hidden, flux::win::Logger* log) noexcept;

    game::GameVersion expectedVersion_;
    bool profileLoaded_ = false;
    bool flashDefinitionsReady_ = false;
    bool smokeDefinitionsReady_ = false;

    bool initialized_ = false;
    bool buildApproved_ = false;
    std::uint64_t clientBase_ = 0;
    std::uint64_t engineBase_ = 0;

    bool flashRequested_ = false;
    bool smokeRequested_ = false;
    bool flashUnavailableLogged_ = false;
    bool smokeUnavailableLogged_ = false;
    bool flashFaultLogged_ = false;
    bool smokeFaultLogged_ = false;
    bool flashAppliedLogged_ = false;
    bool smokeAppliedLogged_ = false;

    std::uint64_t flashPawn_ = 0;
    float savedFlashMaxAlpha_ = 0.0f;
    bool haveFlashMaxSnapshot_ = false;

    void* engineClient_ = nullptr;
    void* executeClientCmd_ = nullptr;
    bool smokeVolumeCommandQueued_ = false;
    std::uint64_t nextSmokeResolveMs_ = 0;
};

} // namespace flux::features
