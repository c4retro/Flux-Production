# Aim Players Game-Mode Policy v2

> Superseded on 2026-12-16 by `docs/AIM_GAME_MODE_POLICY_V3.md`. Kept as historical decision record.

Date: 2026-12-16

## Owner correction

The manual `ENEMY / ALL` choice is unnecessary when FLUX has positively identified
the game mode. The menu should present one semantic state, `ENEMY`, and should not
ask the owner to choose a target-team policy that the mode already defines.

## Proven identities

- Deathmatch: `CCSGameModeRules_Deathmatch` / `CLASS=DEATHMATCH`
- Casual: `CCSGameModeRules_Noop` / `CLASS=NOOP`

These mappings are owner-proven on the current exact supported build.

## Approved behavior

### Deathmatch / proven FFA

- `Aim Players` stays visible but is not selectable.
- The displayed value is `ENEMY` only.
- Runtime treats every valid non-local player as hostile, regardless of CS team number.
- Internally this maps to the existing `ALL` target policy so same-team-colored
  Deathmatch players are not incorrectly rejected.
- The word `ALL` is not exposed as a selectable menu choice in a known Deathmatch session.

### Casual / proven team mode

- `Aim Players` stays visible but is not selectable.
- The displayed value is `ENEMY`.
- Runtime uses enemy-team-only targeting.
- Teammates remain excluded.

### Unknown / custom / workshop / unproven

- `Aim Players` remains selectable.
- `ENEMY / ALL` remains available.
- The user's persisted selection is honored because unknown may be a free-for-all mode.

## Preference handling

Known-mode locking must not overwrite the persisted `aimPlayers` preference.
That stored value exists only for unknown/custom modes once a known mode is detected.

Example:

- user has stored `ALL`;
- enters Deathmatch: menu shows locked `ENEMY`, runtime treats all non-local players as hostile;
- enters Casual: menu shows locked `ENEMY`, runtime targets enemy team only;
- enters an unknown custom mode: selector unlocks and the stored `ALL` preference reappears.

## Runtime mapping

```text
PROVEN DEATHMATCH / FFA
UI      = ENEMY (locked)
runtime = ALL semantics, because every non-local player is hostile

PROVEN CASUAL / TEAM
UI      = ENEMY (locked)
runtime = ENEMY-team semantics

UNKNOWN / CUSTOM
UI      = ENEMY / ALL selectable
runtime = stored user selection
```

## Scope guard

This policy change must not alter:

- v7 visibility enforcement;
- v6/v7 acquisition performance;
- FOV 01..25 and acquisition-only semantics;
- Head target binding;
- MMB lock behavior;
- exact-build/module-fingerprint validation;
- unrelated ESP/Misc features;
- Dumper ownership of generated offsets.

