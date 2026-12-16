# No Recoil + No Spread v1

Date: 2026-12-16

## Scope

Private/offline/LAN CS2 research only, launched with `-insecure`.
No anti-cheat bypass, evasion, concealment, or public-matchmaking support.

Base candidate:

`d281ed19baab4a8f6641e5417fc647465d5201a1`

The existing spatial-pruned, closest-first Head aim path is preserved.

## Menu

Two existing Aimbot rows become live production controls:

- `No Spread: 0 / 1`
- `No Recoil: 0 / 1`

Both default OFF and retain the existing settings/profile keys.

Bone, Auto Fire, Triggerbot, and Smoothing remain unavailable.

## No Recoil

No Recoil is implemented as aim-angle compensation, not by zeroing or patching
engine recoil state.

Strict-profile dependencies:

- `C_CSPlayerPawn.m_pAimPunchServices`
- `CCSPlayer_AimPunchServices.m_predictableBaseAngle`

The current predictable punch pitch/yaw is validated as finite and bounded, then
the active Head solution applies:

`desired - punch * 2.0`

Pitch remains clamped to the existing [-89, 89] write boundary and yaw remains
normalized.

If the AimPunch dependency or live read fails, base AimAssist continues
uncompensated. No Recoil fails closed rather than disabling the proven aim path.

No Recoil only changes the final AimAssist solution while the selected Aim Key is
active. It does not patch camera recoil globally.

## No Spread

For private/offline testing, FLUX uses CS2's engine-owned
`weapon_accuracy_nospread` Boolean instead of attempting per-shot random-seed
prediction.

The controller:

1. verifies the strict generated FLUX profile matches the installed build;
2. resolves `tier0.dll!CreateInterface`;
3. resolves `VEngineCvar007`;
4. uses the current ICvar ABI to find `weapon_accuracy_nospread`;
5. validates the exact name, Boolean type, and replicated flag;
6. uses ICvar's queued setter to request ON/OFF;
7. preserves the value that existed before FLUX enabled the feature;
8. restores that prior value on toggle OFF and integration shutdown.

No console keystrokes or command-string injection are used.

The raw ABI mapping is deliberately guarded and fail-closed:

- ICvar FindConVar slot: 11
- ICvar GetConVarData slot: 41
- ICvar QueueThreadSetValue slot: 45

These slots match the current CS2 Source 2 SDK inheritance layout where ICvar
extends IAppSystem.

## Independence

No Spread is independent of the Aimbot master switch.

No Recoil belongs to the AimAssist solution and therefore only affects active aim.

This allows four useful owner-test states:

- both OFF: baseline;
- No Recoil only: recoil compensation with normal spread;
- No Spread only: engine no-spread with normal recoil;
- both ON: combined accuracy test.

## Required owner runtime proof

In a private/offline `-insecure` session:

1. confirm both rows are selectable and default 0;
2. toggle No Spread ON and compare a fixed-position wall burst;
3. toggle No Spread OFF and verify normal spread returns;
4. hold Aim Key on a visible Head with No Recoil OFF and observe baseline spray;
5. enable No Recoil and repeat, confirming the aim solution counters vertical/yaw punch;
6. test both ON together;
7. disable both and confirm ordinary behavior returns;
8. exit FLUX with No Spread ON, relaunch, and confirm no-spread was restored rather
   than left forced by FLUX;
9. recheck ESP, Bunny Hop, Skittles, No Flash, No Smoke, Aim Key, FOV,
   visibility, closest-first targeting, and Aimbot 1/0.
