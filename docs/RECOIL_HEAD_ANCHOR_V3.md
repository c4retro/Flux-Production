# Recoil Head Anchor v3

Date: 2026-12-16

## Owner observations

- Aim recovery v2 improved lock behavior.
- Recoil needed slightly more strength.
- With recoil enabled, the applied aim appeared to bias toward chest rather than Head.

## Diagnosis

The semantic Head binding itself remains unchanged and owner-proven at source index 7.

The v2 recoil path preferred `m_vecCsViewPunchAngle` from camera services before the
AimPunch service angles. Camera view punch is a visual/camera signal and is not treated
as interchangeable with AimPunch for direct view-angle steering on this build.

Using the camera signal with the same subtraction math could bias the final applied
pitch below the raw Head solution.

## v3 behavior

Recoil source priority for direct steering is now:

1. `CCSPlayer_AimPunchServices.m_unpredictableBaseAngle`
2. `CCSPlayer_AimPunchServices.m_predictableBaseAngle`

Camera view punch is still readable for diagnostics but is not used as the direct
steering source.

Compensation strength is increased:

`2.00 -> 2.25`

Vertical recoil compensation is Head-anchored:

- the raw semantic Head solution is computed first;
- vertical recoil correction may only move the pitch upward from that solution;
- a sign-flipped recoil sample cannot move the applied pitch below Head toward chest;
- yaw compensation remains bidirectional and normalized.

## Unchanged

- Aim Lock v11 visibility hysteresis and fast re-lock behavior;
- 1 ms active locked tracking;
- closest-first target ranking;
- 4096-unit distance cap;
- +/-45 degree coarse acquisition cone;
- LMB/MMB/CTRL Aim Key;
- Aimbot 1/0;
- No Spread remains fail-closed/non-interactive;
- private/offline -insecure scope.
