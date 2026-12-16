# Aim Recovery + Recoil v2

Date: 2026-12-16

## Owner observations that triggered this fix

- No Spread v1 froze the game when selected.
- No Recoil v1 showed no obvious effect.
- Aim lock had become slow to recover after the user moved the mouse.

## No Spread

The v1 VEngineCvar007 path is no longer exposed in production.

- No Spread remains persisted in settings for continuity.
- The production row is non-interactive.
- Runtime forces the No Spread request OFF.
- This build cannot call the unproven engine CVar setter during normal use.

The freeze is treated as a failed runtime experiment, not something to retry.

## Recoil v2

The old implementation used only:

`CCSPlayer_AimPunchServices.m_predictableBaseAngle`

The v2 source preference is:

1. `CPlayer_CameraServices.m_vecCsViewPunchAngle`
2. `CCSPlayer_AimPunchServices.m_unpredictableBaseAngle`
3. `CCSPlayer_AimPunchServices.m_predictableBaseAngle`

The first plausible non-zero sample is used. Zero samples remain valid as a
no-recoil state. Compensation remains bounded at 2.0x and only alters the final
AimAssist angle.

## Lock recovery v11

The owner-observed slowdown came from retained locks being destroyed on a single
spotted-mask miss.

Active-lock visibility now has hysteresis:

- if visibility is confirmed, the lock timestamp refreshes;
- for the first 200 ms after a visibility miss, the already-validated target may
  continue receiving angle correction;
- after 200 ms, writes are suppressed but the same target addresses are retained;
- the retained target is kept for up to 1000 ms;
- if visibility returns during that retention window, tracking resumes immediately
  without a new 64-slot acquisition scan;
- after 1000 ms without visibility, the lock is discarded and normal reacquisition
  resumes.

Warm/key-up targeting remains strict. The hysteresis only applies to an already-active
Aim Key lock.

## Unchanged

- closest-first target ranking;
- 4096-unit acquisition/tracking cap;
- +/-45 degree coarse acquisition yaw gate;
- 1 ms active locked scheduler;
- Head semantic target;
- owner-proven enemy visibility for acquisition;
- LMB/MMB/CTRL Aim Key;
- Aimbot 1/0;
- private/offline -insecure scope.
