#pragma once
#include <cmath>
#include <cstdint>
#include <limits>

namespace flux::features::aim {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kRadiansToDegrees = 180.0f / kPi;
inline constexpr float kAimEpsilon = 1.0e-6f;

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    bool finite() const noexcept {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }
};

struct Angles {
    float pitch = 0.0f;
    float yaw = 0.0f;

    bool finite() const noexcept {
        return std::isfinite(pitch) && std::isfinite(yaw);
    }
};

struct CandidateScore {
    float angularError = (std::numeric_limits<float>::infinity)();
    float distance = (std::numeric_limits<float>::infinity)();
    std::uint64_t stableId = (std::numeric_limits<std::uint64_t>::max)();

    bool finite() const noexcept {
        return std::isfinite(angularError) && std::isfinite(distance);
    }
};

inline float normalizeYaw(float yaw) noexcept {
    if (!std::isfinite(yaw)) return yaw;
    float normalized = std::remainder(yaw, 360.0f);
    if (normalized == -180.0f) normalized = 180.0f;
    return normalized;
}

inline bool computeAimAngles(Vec3 origin, Vec3 target, Angles& output) noexcept {
    if (!origin.finite() || !target.finite()) return false;

    const float dx = target.x - origin.x;
    const float dy = target.y - origin.y;
    const float dz = target.z - origin.z;
    const float distanceSquared = dx * dx + dy * dy + dz * dz;
    if (!std::isfinite(distanceSquared) || distanceSquared <= kAimEpsilon) return false;

    const float horizontal = std::sqrt(dx * dx + dy * dy);
    Angles next{
        -std::atan2(dz, horizontal) * kRadiansToDegrees,
        normalizeYaw(std::atan2(dy, dx) * kRadiansToDegrees)
    };
    if (!next.finite()) return false;
    output = next;
    return true;
}

inline bool angularDelta(Angles current, Angles desired, Angles& output) noexcept {
    if (!current.finite() || !desired.finite()) return false;
    Angles next{
        desired.pitch - current.pitch,
        normalizeYaw(desired.yaw - current.yaw)
    };
    if (!next.finite()) return false;
    output = next;
    return true;
}

inline bool angularDistance(Angles current, Angles desired, float& output) noexcept {
    Angles delta;
    if (!angularDelta(current, desired, delta)) return false;
    const float distance = std::hypot(delta.pitch, delta.yaw);
    if (!std::isfinite(distance)) return false;
    output = distance;
    return true;
}

inline bool withinFov(float angularError, float acquisitionFovDegrees) noexcept {
    return std::isfinite(angularError) &&
        std::isfinite(acquisitionFovDegrees) &&
        angularError >= 0.0f &&
        acquisitionFovDegrees >= 0.0f &&
        angularError <= acquisitionFovDegrees;
}

inline bool insideAimRadius(float angularError, float radiusDegrees) noexcept {
    return std::isfinite(angularError) &&
        std::isfinite(radiusDegrees) &&
        angularError >= 0.0f &&
        radiusDegrees >= 0.0f &&
        angularError <= radiusDegrees;
}

inline bool smoothAimStep(Angles current,
                          Angles desired,
                          float smoothing,
                          Angles& output) noexcept {
    if (!std::isfinite(smoothing) || smoothing < 1.0f) return false;
    Angles delta;
    if (!angularDelta(current, desired, delta)) return false;

    Angles next{
        current.pitch + delta.pitch / smoothing,
        normalizeYaw(current.yaw + delta.yaw / smoothing)
    };
    if (!next.finite()) return false;
    output = next;
    return true;
}

inline bool worldDistance(Vec3 origin, Vec3 target, float& output) noexcept {
    if (!origin.finite() || !target.finite()) return false;
    const float dx = target.x - origin.x;
    const float dy = target.y - origin.y;
    const float dz = target.z - origin.z;
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (!std::isfinite(distance)) return false;
    output = distance;
    return true;
}

inline bool scoreCandidate(Vec3 origin,
                           Angles current,
                           Vec3 target,
                           float acquisitionFovDegrees,
                           std::uint64_t stableId,
                           Angles& desired,
                           CandidateScore& score) noexcept {
    Angles nextDesired;
    if (!computeAimAngles(origin, target, nextDesired)) return false;

    float error = 0.0f;
    if (!angularDistance(current, nextDesired, error) ||
        !withinFov(error, acquisitionFovDegrees)) return false;

    float distance = 0.0f;
    if (!worldDistance(origin, target, distance)) return false;

    const CandidateScore nextScore{error, distance, stableId};
    if (!nextScore.finite()) return false;
    desired = nextDesired;
    score = nextScore;
    return true;
}

enum class CandidateRanking {
    AngleFirst,
    DistanceFirst
};

inline bool betterCandidate(const CandidateScore& candidate,
                            const CandidateScore& incumbent,
                            CandidateRanking ranking=CandidateRanking::AngleFirst) noexcept {
    if (!candidate.finite()) return false;
    if (!incumbent.finite()) return true;
    if (ranking==CandidateRanking::DistanceFirst) {
        if (candidate.distance != incumbent.distance)
            return candidate.distance < incumbent.distance;
        if (candidate.angularError != incumbent.angularError)
            return candidate.angularError < incumbent.angularError;
    } else {
        if (candidate.angularError != incumbent.angularError)
            return candidate.angularError < incumbent.angularError;
        if (candidate.distance != incumbent.distance)
            return candidate.distance < incumbent.distance;
    }
    return candidate.stableId < incumbent.stableId;
}

} // namespace flux::features::aim
