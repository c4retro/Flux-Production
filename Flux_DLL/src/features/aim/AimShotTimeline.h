#pragma once
#include "src/game/Offsets.h"
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace flux::features::aim {

struct AimShotTimelineOffsets {
    std::uint64_t cameraServices=0;
    std::uint64_t cameraViewPunch=0;
    std::uint64_t weaponServices=0;
    std::uint64_t activeWeapon=0;
    std::uint64_t clip1=0;
    std::uint64_t recoilIndex=0;
    std::uint64_t shotsFired=0;
    std::uint64_t interpolatedInaccuracy=0;
    std::uint64_t accuracyPenalty=0;
    std::uint64_t aimPunchServices=0;
    std::uint64_t predictableBaseAngle=0;
    std::uint64_t unpredictableBaseAngle=0;
    std::uint64_t predictableBaseTick=0;
    std::uint64_t predictableBaseTickInterpAmount=0;

    bool complete() const noexcept {
        return cameraServices && cameraViewPunch &&
            weaponServices && activeWeapon && clip1 && recoilIndex &&
            shotsFired && interpolatedInaccuracy && accuracyPenalty &&
            aimPunchServices && predictableBaseAngle && unpredictableBaseAngle &&
            predictableBaseTick &&
            predictableBaseTickInterpAmount;
    }
};

inline bool extractAimShotTimelineOffsets(
    const flux::game::OffsetProfile& profile,
    AimShotTimelineOffsets& output,
    std::string& error) noexcept {

    const auto value=[&](std::string_view name)->std::uint64_t {
        for (const auto& entry:profile.offsets)
            if (entry.name==name &&
                entry.kind==flux::game::OffsetKind::FieldOffset &&
                entry.value)
                return *entry.value;
        return 0;
    };

    AimShotTimelineOffsets next;
    next.cameraServices=value("C_BasePlayerPawn.m_pCameraServices");
    next.cameraViewPunch=value("CPlayer_CameraServices.m_vecCsViewPunchAngle");
    next.weaponServices=value("C_BasePlayerPawn.m_pWeaponServices");
    next.activeWeapon=value("CPlayer_WeaponServices.m_hActiveWeapon");
    next.clip1=value("C_BasePlayerWeapon.m_iClip1");
    next.recoilIndex=value("C_CSWeaponBase.m_flRecoilIndex");
    next.shotsFired=value("C_CSPlayerPawn.m_iShotsFired");
    next.interpolatedInaccuracy=
        value("C_CSPlayerPawn.m_flInterpolatedInaccuracy");
    next.accuracyPenalty=value("C_CSWeaponBase.m_fAccuracyPenalty");
    next.aimPunchServices=value("C_CSPlayerPawn.m_pAimPunchServices");
    next.predictableBaseAngle=
        value("CCSPlayer_AimPunchServices.m_predictableBaseAngle");
    next.unpredictableBaseAngle=
        value("CCSPlayer_AimPunchServices.m_unpredictableBaseAngle");
    next.predictableBaseTick=
        value("CCSPlayer_AimPunchServices.m_predictableBaseTick");
    next.predictableBaseTickInterpAmount=
        value("CCSPlayer_AimPunchServices.m_predictableBaseTickInterpAmount");

    if (!next.complete()) {
        error="shot-timeline profile requires the 89-entry diagnostic profile";
        return false;
    }

    output=next;
    error.clear();
    return true;
}

struct AimShotState {
    bool valid=false;
    std::uint64_t weapon=0;
    std::int32_t shotsFired=0;
    std::int32_t clip=0;
    float recoilIndex=0.0f;
    float interpolatedInaccuracy=0.0f;
    float accuracyPenalty=0.0f;
    float cameraPunchPitch=0.0f;
    float cameraPunchYaw=0.0f;
    float predictablePunchPitch=0.0f;
    float predictablePunchYaw=0.0f;
    float unpredictablePunchPitch=0.0f;
    float unpredictablePunchYaw=0.0f;
    std::int32_t predictableBaseTick=0;
    float predictableBaseTickInterpAmount=0.0f;

    bool plausible() const noexcept {
        return valid && shotsFired>=0 && shotsFired<1000 &&
            clip>=-1 && clip<1000 &&
            std::isfinite(recoilIndex) && recoilIndex>=0.0f && recoilIndex<1000.0f &&
            std::isfinite(interpolatedInaccuracy) &&
            std::abs(interpolatedInaccuracy)<1000.0f &&
            std::isfinite(accuracyPenalty) &&
            std::abs(accuracyPenalty)<1000.0f &&
            std::isfinite(cameraPunchPitch) && std::abs(cameraPunchPitch)<90.0f &&
            std::isfinite(cameraPunchYaw) && std::abs(cameraPunchYaw)<90.0f &&
            std::isfinite(predictablePunchPitch) && std::abs(predictablePunchPitch)<90.0f &&
            std::isfinite(predictablePunchYaw) && std::abs(predictablePunchYaw)<90.0f &&
            std::isfinite(unpredictablePunchPitch) && std::abs(unpredictablePunchPitch)<90.0f &&
            std::isfinite(unpredictablePunchYaw) && std::abs(unpredictablePunchYaw)<90.0f &&
            predictableBaseTick>=-1 &&
            std::isfinite(predictableBaseTickInterpAmount) &&
            predictableBaseTickInterpAmount>=-1.0f &&
            predictableBaseTickInterpAmount<=2.0f;
    }
};

struct AimShotDelta {
    bool shotCounterChanged=false;
    bool clipChanged=false;
    bool recoilIndexChanged=false;
    bool inaccuracyChanged=false;
    bool accuracyPenaltyChanged=false;

    bool shotEvidence() const noexcept {
        return shotCounterChanged || clipChanged || recoilIndexChanged;
    }
};

inline AimShotDelta compareAimShotState(
    const AimShotState& before,
    const AimShotState& after,
    float epsilon=0.0001f) noexcept {

    AimShotDelta delta;
    if (!before.plausible() || !after.plausible())
        return delta;
    delta.shotCounterChanged=before.shotsFired!=after.shotsFired;
    delta.clipChanged=before.clip!=after.clip;
    delta.recoilIndexChanged=
        std::abs(before.recoilIndex-after.recoilIndex)>epsilon;
    delta.inaccuracyChanged=
        std::abs(before.interpolatedInaccuracy-after.interpolatedInaccuracy)>epsilon;
    delta.accuracyPenaltyChanged=
        std::abs(before.accuracyPenalty-after.accuracyPenalty)>epsilon;
    return delta;
}

} // namespace flux::features::aim
