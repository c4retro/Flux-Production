# Aim Players Game-Mode Policy v1

> Superseded on 2026-12-16 by `docs/AIM_GAME_MODE_POLICY_V2.md`. Kept as historical decision record.

Date: 2026-12-16

## Purpose

Define the owner-approved behavior for the production `Aim Players` selector
using runtime-proven game-mode identity instead of inferring mode from team layout,
scoreboard state, or target behavior.

This policy is intentionally three-state:

1. positively identified team mode;
2. positively identified free-for-all mode;
3. unknown/custom/unproven mode.

Unknown must never be silently treated as a team mode because a custom or future
free-for-all mode could otherwise force `ENEMY` and incorrectly reject valid targets.

## Proven runtime identities

The owner tested the F8 read-only game-mode probe on the exact supported build.

### Deathmatch

Observed in-game:

```text
MODE PROBE / CLASS=DEATHMATCH
VTABLE_RVA=0x1B04D28
RTTI=.?AVCCSGameModeRules_Deathmatch@@
```

Interpretation:

- `CCSGameModeRules_Deathmatch` is positively identified as the current
  Deathmatch / free-for-all rules object.
- This is a proven FFA identity on the supported build.

### Casual

Observed in-game:

```text
MODE PROBE / CLASS=NOOP
VTABLE_RVA=0x1B04A98
RTTI=.?AVCCSGameModeRules_Noop@@
```

Interpretation:

- `CCSGameModeRules_Noop` is positively identified as the rules object used by
  the owner's current Casual session on the supported build.
- For this exact build, `NOOP` is therefore a proven Casual/team-mode identity.
- Do not generalize `NOOP` to every future or custom team mode without runtime proof.

## Approved production policy

### Proven team mode

Current proven mapping:

- `CCSGameModeRules_Noop` / `CLASS=NOOP` => Casual.

Behavior:

- disable the `Aim Players` selector in the menu;
- force the runtime target policy to `ENEMY`;
- do not allow a saved `ALL` value to continue operating underneath the disabled UI;
- preserve the user's stored preference so it can become active again after leaving
  the proven team mode.

### Proven FFA mode

Current proven mapping:

- `CCSGameModeRules_Deathmatch` / `CLASS=DEATHMATCH` => Deathmatch / FFA.

Behavior:

- keep `Aim Players` enabled;
- allow `ENEMY` and `ALL`;
- preserve the user's selected value.

### Unknown / custom / workshop / unproven mode

Behavior:

- keep `Aim Players` enabled;
- preserve and use the user's current `ENEMY` / `ALL` selection;
- do not force `ENEMY`;
- do not silently classify the mode based on team numbers or teammate targetability.

This is deliberate. Unknown may be a free-for-all mode.

## Implementation rule

Mode policy must affect both layers:

1. **UI:** the selector must be non-selectable/visibly disabled in a proven team mode.
2. **Runtime:** the value supplied to AimAssist must be forced to `ENEMY` in that
   proven team mode even if the persisted user setting is `ALL`.

Changing only the UI is insufficient because a saved `ALL` value could otherwise
continue to affect targeting while the selector merely appears disabled.

The persisted preference should not be destroyed when entering Casual. If the owner
selected `ALL` in Deathmatch, entered Casual, and later returned to Deathmatch,
the original preference should still be available.

## Evidence and source checkpoints

Dumper mode profile:

- repository: `c4retro/Cs2Dumper`
- branch: `feature/aim-mode-profile-v1`
- commit: `d2267a22b6fa5bde3f625f8eae80a9bf74f4e638`
- strict profile size: 84 entries
- new strict field: `C_CSGameRules.m_pGameModeRules`
- profile exporter: PASS
- Windows Release x64: PASS

FLUX mode probe:

- repository: `c4retro/Flux-Production`
- branch: `feature/aim-mode-probe-v1`
- corrected probe commit: `d05cf049d1c96f4b1b61eae56e5d58900de91a03`
- source/UI integrity: PASS
- portable regression: 137/137 PASS
- Windows Release x64: PASS
- F8 probe is diagnostic only at this checkpoint.

Owner-tested aim baseline immediately before mode policy work:

- Aim visibility enforcement v7:
  `ca6a529c6ed08ced2db1add0a68367ad04a5a763`

## Scope guard

The mode policy patch must not change:

- visibility enforcement;
- v6/v7 acquisition performance;
- FOV 01..25 or acquisition-only FOV semantics;
- Head target binding;
- MMB lock behavior;
- smoothing;
- sniper crosshair;
- ESP, Skittles, Bunny Hop, No Flash, No Smoke;
- Dumper ownership of generated offsets;
- exact-build/module-fingerprint fail-closed behavior.

Future modes should be added to the proven team/FFA mapping only after runtime evidence,
not by assumption.
