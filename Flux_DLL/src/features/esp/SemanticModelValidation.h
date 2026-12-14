#pragma once
#include "Flux_DLL/src/features/esp/SemanticBones.h"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace flux::features {

struct ModelBoneMetadata {
    std::string_view name{};
    std::int32_t parentIndex = -1;
};

struct SemanticBoneRule {
    SemanticBone semantic = SemanticBone::Count;
    std::span<const std::string_view> acceptedNames{};
    bool required = true;
};

struct SemanticParentConstraint {
    SemanticBone child = SemanticBone::Count;
    SemanticBone ancestor = SemanticBone::Count;
    std::uint16_t maxHops = 1;
};

struct ModelHitboxMetadata {
    std::uint16_t id = 0;
    std::uint16_t boneIndex = kInvalidBoneIndex;
    HitboxShape shape = HitboxShape::Box;
    SemanticVec3 min{};
    SemanticVec3 max{};
    float radius = 0.0f;
};

enum class ModelValidationStatus : std::uint8_t {
    Valid,
    EmptySkeleton,
    TooManyBones,
    EmptyBoneName,
    DuplicateBoneName,
    InvalidParent,
    ParentCycle,
    InvalidRule,
    DuplicateSemanticRule,
    MissingSemantic,
    AmbiguousSemantic,
    DuplicateSemanticSource,
    InvalidConstraint,
    ConstraintFailed,
    InvalidHitbox,
    HitboxCapacity
};

struct ModelValidationReport {
    ModelValidationStatus status = ModelValidationStatus::Valid;
    SemanticBone semantic = SemanticBone::Count;
    std::size_t recordIndex = (std::numeric_limits<std::size_t>::max)();
    std::uint16_t sourceIndex = kInvalidBoneIndex;

    bool valid() const noexcept { return status == ModelValidationStatus::Valid; }
};

inline void setModelValidationFailure(ModelValidationReport& report,
                                      ModelValidationStatus status,
                                      SemanticBone semantic = SemanticBone::Count,
                                      std::size_t recordIndex =
                                          (std::numeric_limits<std::size_t>::max)(),
                                      std::uint16_t sourceIndex = kInvalidBoneIndex) noexcept {
    report = {status, semantic, recordIndex, sourceIndex};
}

inline bool validateModelSkeletonMetadata(std::span<const ModelBoneMetadata> bones,
                                          ModelValidationReport& report) noexcept {
    report = {};
    if (bones.empty()) {
        setModelValidationFailure(report, ModelValidationStatus::EmptySkeleton);
        return false;
    }
    if (bones.size() > static_cast<std::size_t>(kInvalidBoneIndex)) {
        setModelValidationFailure(report, ModelValidationStatus::TooManyBones);
        return false;
    }

    for (std::size_t i = 0; i < bones.size(); ++i) {
        const auto& bone = bones[i];
        if (bone.name.empty()) {
            setModelValidationFailure(report, ModelValidationStatus::EmptyBoneName,
                                      SemanticBone::Count, i);
            return false;
        }
        for (std::size_t n = i + 1; n < bones.size(); ++n) {
            if (bones[n].name == bone.name) {
                setModelValidationFailure(report, ModelValidationStatus::DuplicateBoneName,
                                          SemanticBone::Count, n,
                                          static_cast<std::uint16_t>(n));
                return false;
            }
        }

        if (bone.parentIndex < -1 ||
            (bone.parentIndex >= 0 &&
             static_cast<std::size_t>(bone.parentIndex) >= bones.size()) ||
            bone.parentIndex == static_cast<std::int32_t>(i)) {
            setModelValidationFailure(report, ModelValidationStatus::InvalidParent,
                                      SemanticBone::Count, i,
                                      static_cast<std::uint16_t>(i));
            return false;
        }
    }

    for (std::size_t i = 0; i < bones.size(); ++i) {
        std::int32_t current = static_cast<std::int32_t>(i);
        for (std::size_t steps = 0; steps <= bones.size(); ++steps) {
            if (current < 0) break;
            if (steps == bones.size()) {
                setModelValidationFailure(report, ModelValidationStatus::ParentCycle,
                                          SemanticBone::Count, i,
                                          static_cast<std::uint16_t>(i));
                return false;
            }
            current = bones[static_cast<std::size_t>(current)].parentIndex;
        }
    }
    return true;
}

inline bool ruleMatchesBone(const SemanticBoneRule& rule,
                            std::string_view boneName) noexcept {
    for (const auto alias : rule.acceptedNames)
        if (!alias.empty() && alias == boneName) return true;
    return false;
}

inline bool isSemanticAncestor(std::span<const ModelBoneMetadata> bones,
                               std::uint16_t childIndex,
                               std::uint16_t ancestorIndex,
                               std::uint16_t maxHops) noexcept {
    if (maxHops == 0 ||
        static_cast<std::size_t>(childIndex) >= bones.size() ||
        static_cast<std::size_t>(ancestorIndex) >= bones.size()) return false;

    std::int32_t current = static_cast<std::int32_t>(childIndex);
    for (std::uint16_t hop = 0; hop < maxHops; ++hop) {
        current = bones[static_cast<std::size_t>(current)].parentIndex;
        if (current < 0) return false;
        if (current == static_cast<std::int32_t>(ancestorIndex)) return true;
    }
    return false;
}

inline bool resolveSemanticBoneBinding(
    std::span<const ModelBoneMetadata> bones,
    std::span<const SemanticBoneRule> rules,
    std::span<const SemanticParentConstraint> constraints,
    SemanticBoneBinding& output,
    ModelValidationReport& report) noexcept {

    if (!validateModelSkeletonMetadata(bones, report)) return false;

    SemanticBoneBinding next;
    for (std::size_t r = 0; r < rules.size(); ++r) {
        const auto& rule = rules[r];
        if (!validSemanticBone(rule.semantic) || rule.acceptedNames.empty()) {
            setModelValidationFailure(report, ModelValidationStatus::InvalidRule,
                                      rule.semantic, r);
            return false;
        }
        for (const auto alias : rule.acceptedNames) {
            if (alias.empty()) {
                setModelValidationFailure(report, ModelValidationStatus::InvalidRule,
                                          rule.semantic, r);
                return false;
            }
        }
        for (std::size_t n = 0; n < r; ++n) {
            if (rules[n].semantic == rule.semantic) {
                setModelValidationFailure(report, ModelValidationStatus::DuplicateSemanticRule,
                                          rule.semantic, r);
                return false;
            }
        }

        std::size_t matchCount = 0;
        std::uint16_t matched = kInvalidBoneIndex;
        for (std::size_t i = 0; i < bones.size(); ++i) {
            if (!ruleMatchesBone(rule, bones[i].name)) continue;
            ++matchCount;
            matched = static_cast<std::uint16_t>(i);
        }

        if (matchCount == 0) {
            if (rule.required) {
                setModelValidationFailure(report, ModelValidationStatus::MissingSemantic,
                                          rule.semantic, r);
                return false;
            }
            continue;
        }
        if (matchCount != 1) {
            setModelValidationFailure(report, ModelValidationStatus::AmbiguousSemantic,
                                      rule.semantic, r);
            return false;
        }
        if (!next.bind(rule.semantic, matched)) {
            setModelValidationFailure(report, ModelValidationStatus::InvalidRule,
                                      rule.semantic, r, matched);
            return false;
        }
    }

    if (!validateSemanticBinding(next)) {
        setModelValidationFailure(report, ModelValidationStatus::DuplicateSemanticSource);
        return false;
    }

    for (std::size_t i = 0; i < constraints.size(); ++i) {
        const auto& constraint = constraints[i];
        if (!validSemanticBone(constraint.child) ||
            !validSemanticBone(constraint.ancestor) ||
            constraint.child == constraint.ancestor ||
            constraint.maxHops == 0) {
            setModelValidationFailure(report, ModelValidationStatus::InvalidConstraint,
                                      constraint.child, i);
            return false;
        }
        const auto child = next.sourceIndex(constraint.child);
        const auto ancestor = next.sourceIndex(constraint.ancestor);
        if (child == kInvalidBoneIndex || ancestor == kInvalidBoneIndex) {
            setModelValidationFailure(report, ModelValidationStatus::InvalidConstraint,
                                      constraint.child, i);
            return false;
        }
        if (!isSemanticAncestor(bones, child, ancestor, constraint.maxHops)) {
            setModelValidationFailure(report, ModelValidationStatus::ConstraintFailed,
                                      constraint.child, i, child);
            return false;
        }
    }

    output = next;
    report = {};
    return true;
}

inline SemanticBone semanticForSourceIndex(const SemanticBoneBinding& binding,
                                           std::uint16_t sourceIndex) noexcept {
    for (std::size_t i = 0; i < binding.sourceIndices.size(); ++i)
        if (binding.sourceIndices[i] == sourceIndex)
            return static_cast<SemanticBone>(i);
    return SemanticBone::Count;
}

inline bool validateModelHitboxMetadata(const ModelHitboxMetadata& hitbox,
                                        std::size_t boneCount) noexcept {
    if (hitbox.boneIndex == kInvalidBoneIndex ||
        static_cast<std::size_t>(hitbox.boneIndex) >= boneCount ||
        !hitbox.min.finite() || !hitbox.max.finite() ||
        !std::isfinite(hitbox.radius) || hitbox.radius < 0.0f) return false;
    if (hitbox.min.x > hitbox.max.x ||
        hitbox.min.y > hitbox.max.y ||
        hitbox.min.z > hitbox.max.z) return false;
    if (hitbox.shape == HitboxShape::Box && hitbox.radius != 0.0f) return false;
    return true;
}

template <std::size_t Capacity>
inline bool collectSemanticHitboxes(
    const SemanticBoneBinding& binding,
    std::span<const ModelHitboxMetadata> hitboxes,
    std::size_t boneCount,
    SemanticHitboxSet<Capacity>& output,
    ModelValidationReport& report) noexcept {

    if (!validateSemanticBinding(binding)) {
        setModelValidationFailure(report, ModelValidationStatus::DuplicateSemanticSource);
        return false;
    }

    SemanticHitboxSet<Capacity> next;
    for (std::size_t i = 0; i < hitboxes.size(); ++i) {
        const auto& source = hitboxes[i];
        if (!validateModelHitboxMetadata(source, boneCount)) {
            setModelValidationFailure(report, ModelValidationStatus::InvalidHitbox,
                                      SemanticBone::Count, i, source.boneIndex);
            return false;
        }

        const auto semantic = semanticForSourceIndex(binding, source.boneIndex);
        if (!validSemanticBone(semantic)) continue;

        const SemanticHitbox resolved{
            source.id,
            source.boneIndex,
            semantic,
            source.shape,
            source.min,
            source.max,
            source.radius
        };
        if (!next.push(resolved)) {
            setModelValidationFailure(report, ModelValidationStatus::HitboxCapacity,
                                      semantic, i, source.boneIndex);
            return false;
        }
    }

    output = next;
    report = {};
    return true;
}

} // namespace flux::features
