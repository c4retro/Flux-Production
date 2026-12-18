#pragma once
#include "Flux_DLL/src/features/aiming/AimMath.h"
#include "src/game/Offsets.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace flux::features::aim {

inline constexpr float kAimRecoilCompensationScale = 2.35f;
inline constexpr float kMaxPlausibleAimPunchDegrees = 10.0f;
inline constexpr float kMaxAppliedVerticalRecoilDegrees = 4.0f;
inline constexpr float kMaxAppliedYawRecoilDegrees = 4.0f;

enum class AimRecoilSampleSource {
    None,
    CameraViewPunch,
    UnpredictableBaseAngle,
    PredictableBaseAngle
};

struct AimRecoilOffsets {
    std::uint64_t cameraServices = 0;
    std::uint64_t cameraViewPunch = 0;
    std::uint64_t aimPunchServices = 0;
    std::uint64_t unpredictableBaseAngle = 0;
    std::uint64_t predictableBaseAngle = 0;

    bool complete() const noexcept {
        const bool camera =
            cameraServices != 0 && cameraViewPunch != 0;
        const bool aimPunch =
            aimPunchServices != 0 &&
            (unpredictableBaseAngle != 0 ||
             predictableBaseAngle != 0);
        return camera || aimPunch;
    }
};

inline bool extractAimRecoilOffsets(
    const flux::game::OffsetProfile& profile,
    AimRecoilOffsets& output,
    std::string& error) noexcept {

    const auto value=[&](std::string_view name)->std::uint64_t {
        for (const auto& entry : profile.offsets) {
            if (entry.name == name &&
                entry.kind == flux::game::OffsetKind::FieldOffset &&
                entry.value)
                return *entry.value;
        }
        return 0;
    };

    AimRecoilOffsets next;
    next.cameraServices =
        value("C_BasePlayerPawn.m_pCameraServices");
    next.cameraViewPunch =
        value("CPlayer_CameraServices.m_vecCsViewPunchAngle");
    next.aimPunchServices =
        value("C_CSPlayerPawn.m_pAimPunchServices");
    next.unpredictableBaseAngle =
        value("CCSPlayer_AimPunchServices.m_unpredictableBaseAngle");
    next.predictableBaseAngle =
        value("CCSPlayer_AimPunchServices.m_predictableBaseAngle");

    if (!next.complete()) {
        error = "aim-recoil profile dependencies are incomplete";
        return false;
    }

    output = next;
    error.clear();
    return true;
}

inline bool plausibleAimPunch(
    float pitch,float yaw) noexcept {
    return std::isfinite(pitch) &&
        std::isfinite(yaw) &&
        std::abs(pitch) <= kMaxPlausibleAimPunchDegrees &&
        std::abs(yaw) <= kMaxPlausibleAimPunchDegrees;
}

inline bool nonzeroAimPunch(
    float pitch,float yaw) noexcept {
    return plausibleAimPunch(pitch,yaw) &&
        (std::abs(pitch) > 0.00001f ||
         std::abs(yaw) > 0.00001f);
}

inline bool selectAimRecoilSample(
    float cameraPitch,float cameraYaw,
    float unpredictablePitch,float unpredictableYaw,
    float predictablePitch,float predictableYaw,
    float& pitch,float& yaw,
    AimRecoilSampleSource& source) noexcept {

    // Direct view-angle compensation must prefer AimPunch service
    // angles. Camera view-punch is a visual/camera signal and is retained only
    // as a diagnostic fallback indicator; using it as the primary steering
    // source caused owner-observed downward/chest bias on this build.
    if (nonzeroAimPunch(unpredictablePitch,unpredictableYaw)) {
        pitch=unpredictablePitch;
        yaw=unpredictableYaw;
        source=AimRecoilSampleSource::UnpredictableBaseAngle;
        return true;
    }
    if (nonzeroAimPunch(predictablePitch,predictableYaw)) {
        pitch=predictablePitch;
        yaw=predictableYaw;
        source=AimRecoilSampleSource::PredictableBaseAngle;
        return true;
    }

    if (plausibleAimPunch(unpredictablePitch,unpredictableYaw) ||
        plausibleAimPunch(predictablePitch,predictableYaw) ||
        plausibleAimPunch(cameraPitch,cameraYaw)) {
        pitch=0.0f;
        yaw=0.0f;
        source=AimRecoilSampleSource::None;
        return true;
    }

    return false;
}

inline bool compensateAimRecoil(
    Angles desired,
    float punchPitch,
    float punchYaw,
    Angles& output,
    float scale = kAimRecoilCompensationScale) noexcept {

    if (!desired.finite() ||
        !std::isfinite(punchPitch) ||
        !std::isfinite(punchYaw) ||
        !std::isfinite(scale) ||
        scale < 0.0f || scale > 4.0f ||
        std::abs(punchPitch) > kMaxPlausibleAimPunchDegrees ||
        std::abs(punchYaw) > kMaxPlausibleAimPunchDegrees)
        return false;

    // Positive AimPunch pitch is the only vertical signal we apply.
    // Negative/noisy pitch is ignored rather than mirrored upward. Both axes
    // are hard-capped so a bad-but-plausible sample cannot launch view angles
    // toward the sky.
    const float verticalCorrection=std::clamp(
        punchPitch>0.0f ? punchPitch*scale : 0.0f,
        0.0f,
        kMaxAppliedVerticalRecoilDegrees);
    const float yawCorrection=std::clamp(
        punchYaw*scale,
        -kMaxAppliedYawRecoilDegrees,
        kMaxAppliedYawRecoilDegrees);

    Angles next{
        std::clamp(
            desired.pitch - verticalCorrection,
            -89.0f,
            desired.pitch),
        normalizeYaw(desired.yaw - yawCorrection)
    };
    if (!next.finite())
        return false;

    output = next;
    return true;
}

} // namespace flux::features::aim
