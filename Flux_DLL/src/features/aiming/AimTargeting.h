#pragma once
#include "Flux_DLL/src/features/aiming/AimMath.h"
#include "Flux_DLL/src/features/esp/SemanticBones.h"
#include <cstdint>
#include <limits>
#include <span>

namespace flux::features::aim {

// A runtime acquisition layer may populate these records from any read-only
// source. Semantic skeleton positions supplied here must already be world-space.
struct TargetCandidate {
    std::uint64_t stableId = (std::numeric_limits<std::uint64_t>::max)();
    const flux::features::SemanticSkeleton* skeleton = nullptr;
    bool alive = false;
    bool enemy = false;
    bool visible = false;
};

struct TargetSelectionPolicy {
    flux::features::SemanticBone bone = flux::features::SemanticBone::Head;
    float acquisitionFovDegrees = 30.0f;
    bool enemyOnly = true;
    bool visibilityCheck = true;
    bool teamOnly = false;
    CandidateRanking ranking = CandidateRanking::AngleFirst;
};

struct TargetSelection {
    std::uint64_t stableId = (std::numeric_limits<std::uint64_t>::max)();
    flux::features::SemanticBone bone = flux::features::SemanticBone::Head;
    Vec3 position{};
    Angles desired{};
    CandidateScore score{};
};

inline bool validTargetPolicy(const TargetSelectionPolicy& policy) noexcept {
    return flux::features::validSemanticBone(policy.bone) &&
        std::isfinite(policy.acquisitionFovDegrees) &&
        policy.acquisitionFovDegrees >= 0.0f &&
        !(policy.enemyOnly && policy.teamOnly);
}

inline bool eligibleTarget(const TargetCandidate& candidate,
                           const TargetSelectionPolicy& policy) noexcept {
    const bool relationOkay =
        policy.enemyOnly ? candidate.enemy :
        policy.teamOnly ? !candidate.enemy :
        true;
    return candidate.skeleton &&
        candidate.alive &&
        relationOkay &&
        (!policy.visibilityCheck || candidate.visible);
}

inline bool semanticTargetPosition(const TargetCandidate& candidate,
                                   flux::features::SemanticBone bone,
                                   Vec3& output) noexcept {
    if (!candidate.skeleton || !flux::features::validSemanticBone(bone))
        return false;

    const auto* pose = candidate.skeleton->find(bone);
    if (!pose || !pose->position.finite())
        return false;

    const Vec3 next{pose->position.x, pose->position.y, pose->position.z};
    if (!next.finite())
        return false;

    output = next;
    return true;
}

// Pure selection only. This function does not read process memory, write view
// angles, synthesize input, or retain a target across frames.
inline bool selectBestTarget(Vec3 origin,
                             Angles current,
                             std::span<const TargetCandidate> candidates,
                             const TargetSelectionPolicy& policy,
                             TargetSelection& output) noexcept {
    if (!origin.finite() || !current.finite() || !validTargetPolicy(policy))
        return false;

    bool found = false;
    TargetSelection best{};

    for (const auto& candidate : candidates) {
        if (!eligibleTarget(candidate, policy))
            continue;

        Vec3 position;
        if (!semanticTargetPosition(candidate, policy.bone, position))
            continue;

        Angles desired;
        CandidateScore score;
        if (!scoreCandidate(
                origin,
                current,
                position,
                policy.acquisitionFovDegrees,
                candidate.stableId,
                desired,
                score))
            continue;

        if (!found || betterCandidate(score, best.score, policy.ranking)) {
            best.stableId = candidate.stableId;
            best.bone = policy.bone;
            best.position = position;
            best.desired = desired;
            best.score = score;
            found = true;
        }
    }

    if (!found)
        return false;

    output = best;
    return true;
}

} // namespace flux::features::aim
