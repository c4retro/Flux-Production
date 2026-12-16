# Aim Players Game-Mode Policy v3

> Superseded on 2026-12-16 by `docs/AIM_GAME_MODE_POLICY_V4.md`. Kept as historical decision record.

Date: 2026-12-16

## Owner correction

The mode-aware menu behavior is asymmetric:

- Deathmatch / proven FFA should not expose a selectable target-team policy.
- Casual / proven team mode should keep the Aim Players selector available.

This supersedes v2.

## Proven identities

- Deathmatch: `CCSGameModeRules_Deathmatch` / `CLASS=DEATHMATCH`
- Casual: `CCSGameModeRules_Noop` / `CLASS=NOOP`

These mappings were owner-proven in-game on the exact supported build.

## Approved behavior

### Deathmatch / proven FFA

- `Aim Players` stays visible.
- The displayed value is `ENEMY`.
- The row is not selectable.
- `ALL` is not shown as a menu choice.
- Runtime treats every valid non-local player as hostile, regardless of CS team number.
- Internally this maps to the existing ALL semantics so same-team-colored Deathmatch players remain valid targets.

The menu says ENEMY because in FFA every other valid player is an enemy. The internal
ALL mapping is an implementation detail needed to bypass ordinary CS team filtering.

### Casual / proven team mode

- `Aim Players` remains selectable.
- `ENEMY / ALL` remains available.
- Default remains `ENEMY`.
- Runtime honors the owner's current selection.
- Selecting ALL in a team mode may include same-team players by design.

### Unknown / custom / workshop / unproven

- `Aim Players` remains selectable.
- `ENEMY / ALL` remains available.
- Runtime honors the owner's persisted selection.

## Runtime mapping

```text
PROVEN DEATHMATCH / FFA
UI      = ENEMY (locked)
runtime = ALL semantics, because every non-local player is hostile

PROVEN CASUAL / TEAM
UI      = ENEMY / ALL selectable
runtime = selected value, default ENEMY

UNKNOWN / CUSTOM
UI      = ENEMY / ALL selectable
runtime = selected value
```

## Preference handling

The Deathmatch lock must not overwrite the persisted `aimPlayers` choice. When FLUX
leaves Deathmatch for Casual or an unknown/custom mode, the stored selection becomes
visible and selectable again.

## Scope guard

This correction must not change:

- v7 visibility enforcement;
- v6/v7 acquisition performance;
- FOV 01..25 and acquisition-only semantics;
- Head target binding;
- MMB lock behavior;
- exact-build/module-fingerprint validation;
- unrelated ESP/Misc features;
- Dumper ownership of generated offsets.
