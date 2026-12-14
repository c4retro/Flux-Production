#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace flux::features {

enum class SemanticBone : std::uint8_t {
    Head,
    Neck,
    Chest,
    Pelvis,
    LeftShoulder,
    LeftElbow,
    LeftHand,
    RightShoulder,
    RightElbow,
    RightHand,
    LeftHip,
    LeftKnee,
    LeftFoot,
    RightHip,
    RightKnee,
    RightFoot,
    Count
};

inline constexpr std::size_t kSemanticBoneCount =
    static_cast<std::size_t>(SemanticBone::Count);
inline constexpr std::uint16_t kInvalidBoneIndex =
    (std::numeric_limits<std::uint16_t>::max)();

constexpr std::string_view semanticBoneName(SemanticBone bone) noexcept {
    switch (bone) {
    case SemanticBone::Head: return "head";
    case SemanticBone::Neck: return "neck";
    case SemanticBone::Chest: return "chest";
    case SemanticBone::Pelvis: return "pelvis";
    case SemanticBone::LeftShoulder: return "left_shoulder";
    case SemanticBone::LeftElbow: return "left_elbow";
    case SemanticBone::LeftHand: return "left_hand";
    case SemanticBone::RightShoulder: return "right_shoulder";
    case SemanticBone::RightElbow: return "right_elbow";
    case SemanticBone::RightHand: return "right_hand";
    case SemanticBone::LeftHip: return "left_hip";
    case SemanticBone::LeftKnee: return "left_knee";
    case SemanticBone::LeftFoot: return "left_foot";
    case SemanticBone::RightHip: return "right_hip";
    case SemanticBone::RightKnee: return "right_knee";
    case SemanticBone::RightFoot: return "right_foot";
    case SemanticBone::Count: break;
    }
    return "unknown";
}

struct SemanticVec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    bool finite() const noexcept {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }
};

struct SemanticBonePose {
    std::uint16_t sourceIndex = kInvalidBoneIndex;
    SemanticVec3 position{};
    bool present = false;
};

struct SemanticSkeleton {
    std::array<SemanticBonePose, kSemanticBoneCount> bones{};

    const SemanticBonePose* find(SemanticBone bone) const noexcept {
        const auto index = static_cast<std::size_t>(bone);
        if (index >= bones.size() || !bones[index].present) return nullptr;
        return &bones[index];
    }

    SemanticBonePose* find(SemanticBone bone) noexcept {
        const auto index = static_cast<std::size_t>(bone);
        if (index >= bones.size() || !bones[index].present) return nullptr;
        return &bones[index];
    }

    bool set(SemanticBone bone, std::uint16_t sourceIndex, SemanticVec3 position) noexcept {
        const auto index = static_cast<std::size_t>(bone);
        if (index >= bones.size() || sourceIndex == kInvalidBoneIndex || !position.finite()) return false;
        bones[index] = {sourceIndex, position, true};
        return true;
    }
};

inline bool validSemanticBone(SemanticBone bone) noexcept {
    return static_cast<std::size_t>(bone) < kSemanticBoneCount;
}

inline bool validateSemanticSkeleton(const SemanticSkeleton& skeleton) noexcept {
    for (std::size_t i = 0; i < skeleton.bones.size(); ++i) {
        const auto& bone = skeleton.bones[i];
        if (!bone.present) continue;
        if (bone.sourceIndex == kInvalidBoneIndex || !bone.position.finite()) return false;
        for (std::size_t n = i + 1; n < skeleton.bones.size(); ++n) {
            const auto& other = skeleton.bones[n];
            if (other.present && other.sourceIndex == bone.sourceIndex) return false;
        }
    }
    return true;
}


struct SemanticBoneBinding {
    std::array<std::uint16_t, kSemanticBoneCount> sourceIndices{};

    SemanticBoneBinding() noexcept { sourceIndices.fill(kInvalidBoneIndex); }

    bool bind(SemanticBone semantic, std::uint16_t sourceIndex) noexcept {
        if (!validSemanticBone(semantic) || sourceIndex == kInvalidBoneIndex) return false;
        sourceIndices[static_cast<std::size_t>(semantic)] = sourceIndex;
        return true;
    }

    std::uint16_t sourceIndex(SemanticBone semantic) const noexcept {
        if (!validSemanticBone(semantic)) return kInvalidBoneIndex;
        return sourceIndices[static_cast<std::size_t>(semantic)];
    }
};

inline bool validateSemanticBinding(const SemanticBoneBinding& binding) noexcept {
    for (std::size_t i = 0; i < binding.sourceIndices.size(); ++i) {
        const auto source = binding.sourceIndices[i];
        if (source == kInvalidBoneIndex) continue;
        for (std::size_t n = i + 1; n < binding.sourceIndices.size(); ++n)
            if (binding.sourceIndices[n] == source) return false;
    }
    return true;
}

inline bool materializeSemanticSkeleton(const SemanticBoneBinding& binding,
                                        std::span<const SemanticVec3> sourcePositions,
                                        SemanticSkeleton& output) noexcept {
    if (!validateSemanticBinding(binding)) return false;
    SemanticSkeleton next;
    for (std::size_t i = 0; i < binding.sourceIndices.size(); ++i) {
        const auto source = binding.sourceIndices[i];
        if (source == kInvalidBoneIndex) continue;
        const auto sourceIndex = static_cast<std::size_t>(source);
        if (sourceIndex >= sourcePositions.size()) return false;
        if (!next.set(static_cast<SemanticBone>(i), source, sourcePositions[sourceIndex])) return false;
    }
    if (!validateSemanticSkeleton(next)) return false;
    output = next;
    return true;
}

enum class HitboxShape : std::uint8_t {
    Box,
    Capsule
};

struct SemanticHitbox {
    std::uint16_t id = 0;
    std::uint16_t boneIndex = kInvalidBoneIndex;
    SemanticBone semantic = SemanticBone::Chest;
    HitboxShape shape = HitboxShape::Box;
    SemanticVec3 min{};
    SemanticVec3 max{};
    float radius = 0.0f;
};

inline bool validateSemanticHitbox(const SemanticHitbox& hitbox) noexcept {
    if (!validSemanticBone(hitbox.semantic) || hitbox.boneIndex == kInvalidBoneIndex ||
        !hitbox.min.finite() || !hitbox.max.finite() ||
        !std::isfinite(hitbox.radius) || hitbox.radius < 0.0f) return false;
    if (hitbox.min.x > hitbox.max.x || hitbox.min.y > hitbox.max.y || hitbox.min.z > hitbox.max.z)
        return false;
    if (hitbox.shape == HitboxShape::Box && hitbox.radius != 0.0f) return false;
    return true;
}


inline bool hitboxMatchesBinding(const SemanticHitbox& hitbox,
                                 const SemanticBoneBinding& binding) noexcept {
    return validateSemanticHitbox(hitbox) && validateSemanticBinding(binding) &&
        binding.sourceIndex(hitbox.semantic) == hitbox.boneIndex;
}

inline SemanticVec3 hitboxCenterLocal(const SemanticHitbox& hitbox) noexcept {
    return {
        (hitbox.min.x + hitbox.max.x) * 0.5f,
        (hitbox.min.y + hitbox.max.y) * 0.5f,
        (hitbox.min.z + hitbox.max.z) * 0.5f
    };
}

template <std::size_t Capacity>
struct SemanticHitboxSet {
    std::array<SemanticHitbox, Capacity> hitboxes{};
    std::size_t count = 0;

    bool push(const SemanticHitbox& hitbox) noexcept {
        if (count >= hitboxes.size() || !validateSemanticHitbox(hitbox)) return false;
        for (std::size_t i = 0; i < count; ++i)
            if (hitboxes[i].id == hitbox.id) return false;
        hitboxes[count++] = hitbox;
        return true;
    }

    const SemanticHitbox* findById(std::uint16_t id) const noexcept {
        for (std::size_t i = 0; i < count; ++i)
            if (hitboxes[i].id == id) return &hitboxes[i];
        return nullptr;
    }

    const SemanticHitbox* findFirst(SemanticBone semantic) const noexcept {
        for (std::size_t i = 0; i < count; ++i)
            if (hitboxes[i].semantic == semantic) return &hitboxes[i];
        return nullptr;
    }
};

} // namespace flux::features
