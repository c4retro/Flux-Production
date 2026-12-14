#pragma once
#include "Shared/Windows/Support.h"
#include "src/game/GameVersion.h"

#include <cstdint>
#include <filesystem>

namespace flux::features {

// Private/offline visual suppression only. Build-specific locations come
// exclusively from the generated FLUX profile. No generic memory-write,
// arbitrary command, or generic hook surface is exposed.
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

        std::uint64_t flashMaxAlpha = 0;
        std::uint64_t smokeOverlayAlpha = 0;

        std::uint64_t drawSceneData = 0;
        std::uint64_t smokeSceneDescVtable = 0;
        std::uint64_t sceneDataSceneObject = 0;
        std::uint64_t sceneObjectDesc = 0;
    } o_;

    bool initialize(flux::win::Logger& log) noexcept;
    bool readLocalPawn(std::uint64_t& pawn) noexcept;

    void applyNoFlash(std::uint64_t pawn, flux::win::Logger& log) noexcept;
    void restoreFlashMaxAlpha() noexcept;

    void applyNoSmokeOverlay(std::uint64_t pawn, flux::win::Logger& log) noexcept;
    bool ensureSmokeSceneHook(flux::win::Logger& log) noexcept;
    void setSmokeSuppressed(bool suppressed, flux::win::Logger* log) noexcept;

    game::GameVersion expectedVersion_;
    bool profileLoaded_ = false;
    bool flashDefinitionsReady_ = false;
    bool smokeDefinitionsReady_ = false;

    bool initialized_ = false;
    bool buildApproved_ = false;
    bool sceneSystemApproved_ = false;
    std::uint64_t clientBase_ = 0;
    std::uint64_t sceneSystemBase_ = 0;

    bool flashRequested_ = false;
    bool smokeRequested_ = false;
    bool flashUnavailableLogged_ = false;
    bool smokeUnavailableLogged_ = false;
    bool flashFaultLogged_ = false;
    bool smokeFaultLogged_ = false;
    bool smokeOverlayFaultLogged_ = false;
    bool flashAppliedLogged_ = false;
    bool smokeAppliedLogged_ = false;

    std::uint64_t flashPawn_ = 0;
    float savedFlashMaxAlpha_ = 0.0f;
    bool haveFlashMaxSnapshot_ = false;
};

} // namespace flux::features
