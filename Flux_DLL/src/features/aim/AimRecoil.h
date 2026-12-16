#pragma once
#include "Flux_DLL/src/features/aim/AimMath.h"
#include "src/game/Offsets.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace flux::features::aim {

inline constexpr float kAimRecoilCompensationScale = 2.0f;
inline constexpr float kMaxPlausibleAimPunchDegrees = 45.0f;

struct AimRecoilOffsets {
    std::uint64_t aimPunchServices = 0;
    std::uint64_t predictableBaseAngle = 0;

    bool complete() const noexcept {
        return aimPunchServices != 0 && predictableBaseAngle != 0;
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
    next.aimPunchServices =
        value("C_CSPlayerPawn.m_pAimPunchServices");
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

    Angles next{
        std::clamp(
            desired.pitch - punchPitch * scale,
            -89.0f,
            89.0f),
        normalizeYaw(desired.yaw - punchYaw * scale)
    };
    if (!next.finite())
        return false;

    output = next;
    return true;
}

} // namespace flux::features::aim
