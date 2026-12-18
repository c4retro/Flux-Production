#pragma once
#include "Flux_DLL/src/features/aiming/AimSemanticProofBinding.h"
#include "src/game/Offsets.h"
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace flux::features::aim {

// Owner-observed on the exact generated profile/build during the 2026-12-15
// F6 semantic-probe pass. Only unambiguous semantic observations are promoted
// here. Chest/upper-leg observations remain notebook evidence until their
// semantic labels are deliberately resolved.
inline constexpr std::uint64_t kOwnerObservedAimSourceBuild = 14201;
inline constexpr std::string_view kOwnerObservedAimSteamBuild = "27215354";
inline constexpr std::string_view kPhoenixModel =
    "agents/models/tm_phoenix/tm_phoenix.vmdl";
inline constexpr std::string_view kSasModel =
    "agents/models/ctm_sas/ctm_sas.vmdl";

inline bool buildOwnerObservedAimBindings(
    const flux::game::OffsetProfile& profile,
    std::array<RuntimeModelBinding,2>& output,
    std::string& error) noexcept {

    if (!profile.sourceBuildNumber ||
        *profile.sourceBuildNumber != kOwnerObservedAimSourceBuild) {
        error = "owner-observed aim binding source-build mismatch";
        return false;
    }
    if (profile.expectedVersion.steamBuildId != kOwnerObservedAimSteamBuild) {
        error = "owner-observed aim binding Steam-build mismatch";
        return false;
    }

    std::array<RuntimeModelBinding,2> next{};
    next[0].modelName = std::string(kPhoenixModel);
    next[1].modelName = std::string(kSasModel);

    for (auto& model : next) {
        // Exact owner observations shared by both validated models.
        if (!model.binding.bind(SemanticBone::Head,7) ||
            !model.binding.bind(SemanticBone::Neck,12) ||
            !model.binding.bind(SemanticBone::Pelvis,20) ||
            !validateSemanticBinding(model.binding)) {
            error = "owner-observed aim binding construction failed";
            return false;
        }
    }

    output = std::move(next);
    error.clear();
    return true;
}

} // namespace flux::features::aim
