# Aim Key LMB / MMB / CTRL v1

Date: 2026-12-16

## Purpose

Make the already owner-proven AimAssist activation key selectable without changing
aim math, target acquisition, visibility enforcement, or lock semantics.

## Production behavior

The Aimbot section exposes:

`Aim Key: LMB / MMB / CTRL`

Default:

`LMB`

Persisted setting:

`aim_key`

Values:

- `0 = LMB`
- `1 = MMB`
- `2 = CTRL`

Older profiles that do not contain `aim_key` load with the new default `LMB`.

## Runtime mapping

- LMB -> `VK_LBUTTON`
- MMB -> `VK_MBUTTON`
- CTRL -> `VK_CONTROL`

The existing `Ctrl+Shift+F12` shutdown chord remains authoritative. Runtime exits
before the AimAssist tick when that chord requests shutdown.

AimAssist remains disabled while the FLUX menu is visible, so selecting LMB does not
turn menu interaction into aim movement.

## Deliberate separation from Fire Key

The historical `fire_key` profile field remains available for future Auto Fire /
Triggerbot work. It is not reused for Aim Key.

This avoids coupling aim activation to the existing three-way Auto Fire / Triggerbot /
Fire Key exclusion rules.

## Unchanged behavior

This branch does not change:

- Head semantic binding;
- FOV;
- Team Select / game-mode policy;
- enemy visibility enforcement;
- acquisition cadence or persistent lock behavior;
- ESP;
- Bunny Hop;
- Skittles;
- No Flash;
- No Smoke;
- F6/F7/F8 diagnostics;
- offset/profile flow.

## Validation required

- source/project audit;
- repository hygiene audit;
- UI lock audit;
- portable core regressions;
- Windows Release x64 build;
- exact-source package.

Owner runtime proof should verify:

1. default LMB activates AimAssist;
2. MMB activates AimAssist after selection;
3. CTRL activates AimAssist after selection;
4. opening the FLUX menu suppresses AimAssist for all three choices;
5. save/load preserves the selected Aim Key.
