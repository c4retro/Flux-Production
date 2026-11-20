#pragma once
// Portable, read-only geometry for research reports. Never controls view angles,
// mouse input, game memory or firing. Estimated positions are NOT bone coordinates.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>

namespace flux::game::research {
struct ProbeAimGeometry {
    double distanceUnits=0;
    double pitchDegrees=0;
    double yawDegrees=0;
    double deltaPitchDegrees=0;
    double deltaYawDegrees=0;
    double angularErrorDegrees=0;
    bool withinDiagnosticFov=false;
};
inline double wrapYaw(double yaw) noexcept {
    return std::remainder(yaw,360.0);
}
inline std::optional<ProbeAimGeometry> probeAimGeometry(
        const std::array<float,3>& from,
        const std::array<float,3>& target,
        const std::array<float,3>& currentAngles,
        double diagnosticFovDegrees=5.0) noexcept {
    for(float value:from) if(!std::isfinite(value)) return std::nullopt;
    for(float value:target) if(!std::isfinite(value)) return std::nullopt;
    for(float value:currentAngles) if(!std::isfinite(value)) return std::nullopt;
    if(!std::isfinite(diagnosticFovDegrees)||diagnosticFovDegrees<=0||diagnosticFovDegrees>180)
        return std::nullopt;
    const double dx=static_cast<double>(target[0])-from[0];
    const double dy=static_cast<double>(target[1])-from[1];
    const double dz=static_cast<double>(target[2])-from[2];
    const double planar=std::hypot(dx,dy),length=std::hypot(planar,dz);
    if(!std::isfinite(length)||length<0.001||length>200000.0) return std::nullopt;
    constexpr double kDeg=180.0/std::numbers::pi_v<double>;
    const double pitch=-std::atan2(dz,planar)*kDeg;
    const double yaw=std::atan2(dy,dx)*kDeg;
    const double deltaPitch=pitch-currentAngles[0];
    const double deltaYaw=wrapYaw(yaw-currentAngles[1]);
    if(!std::isfinite(deltaPitch)||!std::isfinite(deltaYaw)||
       std::abs(currentAngles[0])>360||std::abs(currentAngles[1])>36000) return std::nullopt;
    // This angular error is a diagnostic heuristic, not game FOV/aim behavior.
    const double angle=std::hypot(deltaPitch,deltaYaw);
    return ProbeAimGeometry{length,pitch,yaw,deltaPitch,deltaYaw,angle,angle<=diagnosticFovDegrees};
}
// Conservative plausibility check only. A sampled transform may still be
// model-local, stale, unrelated, or semantically incorrect.
inline bool plausibleBoneCandidate(const std::array<float,3>& xyz) noexcept {
    return std::all_of(xyz.begin(),xyz.end(),[](float f){return std::isfinite(f)&&std::abs(f)<100000.0f;});
}
} // namespace flux::game::research
