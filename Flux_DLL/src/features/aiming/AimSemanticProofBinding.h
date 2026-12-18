#pragma once
#include "Flux_DLL/src/features/esp/SemanticProof.h"
#include "src/game/Offsets.h"
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <span>
#include <utility>

namespace flux::features::aim {

// Converts capture-validated semantic evidence into a binding usable by the
// read-only aim acquisition layer. This does NOT grant runtime validation.
// Exact build and exact observed model identity are mandatory.
inline bool buildReadOnlySemanticBinding(
    const SemanticProofReport& proof,
    const flux::game::OffsetProfile& profile,
    std::string_view observedModelName,
    SemanticBoneBinding& output,
    std::string& error) noexcept {

    if (!profile.sourceBuildNumber ||
        *profile.sourceBuildNumber >
            static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()) ||
        proof.sourceBuildNumber != static_cast<std::int64_t>(*profile.sourceBuildNumber)) {
        error = "semantic proof source-build mismatch";
        return false;
    }

    if (profile.expectedVersion.steamBuildId.empty() ||
        proof.steamBuildId != profile.expectedVersion.steamBuildId) {
        error = "semantic proof Steam-build mismatch";
        return false;
    }

    if (observedModelName.empty() ||
        proof.modelName.empty() ||
        proof.modelName != observedModelName) {
        error = "semantic proof model identity mismatch";
        return false;
    }

    SemanticBoneBinding next;
    std::array<bool, kSemanticBoneCount> seen{};
    bool any = false;

    for (const auto& record : proof.bindings) {
        if (!validSemanticBone(record.semantic)) {
            error = "semantic proof contains invalid semantic label";
            return false;
        }
        const auto semanticIndex = static_cast<std::size_t>(record.semantic);
        if (seen[semanticIndex]) {
            error = "semantic proof contains duplicate semantic binding";
            return false;
        }
        seen[semanticIndex] = true;

        if (record.required && !record.bound) {
            error = "required semantic proof binding is missing";
            return false;
        }
        if (!record.bound)
            continue;

        if (record.sourceIndex == kInvalidBoneIndex ||
            record.sourceName.empty() ||
            !next.bind(record.semantic, record.sourceIndex)) {
            error = "semantic proof contains invalid source binding";
            return false;
        }
        any = true;
    }

    if (!any || !validateSemanticBinding(next)) {
        error = "semantic proof produced no valid unique runtime binding";
        return false;
    }

    output = next;
    error.clear();
    return true;
}

struct RuntimeModelBinding {
    std::string modelName;
    SemanticBoneBinding binding{};
};

inline bool buildReadOnlyModelBinding(
    const SemanticProofReport& proof,
    const flux::game::OffsetProfile& profile,
    RuntimeModelBinding& output,
    std::string& error) noexcept {
    SemanticBoneBinding binding;
    if (!buildReadOnlySemanticBinding(
            proof, profile, proof.modelName, binding, error))
        return false;
    RuntimeModelBinding next;
    next.modelName = proof.modelName;
    next.binding = binding;
    output = std::move(next);
    error.clear();
    return true;
}

inline const SemanticBoneBinding* findRuntimeModelBinding(
    std::span<const RuntimeModelBinding> bindings,
    std::string_view modelName) noexcept {
    if (modelName.empty()) return nullptr;
    const SemanticBoneBinding* match = nullptr;
    for (const auto& candidate : bindings) {
        if (candidate.modelName != modelName) continue;
        if (match != nullptr) return nullptr; // duplicate model evidence is ambiguous.
        if (!validateSemanticBinding(candidate.binding)) return nullptr;
        match = &candidate.binding;
    }
    return match;
}

} // namespace flux::features::aim
