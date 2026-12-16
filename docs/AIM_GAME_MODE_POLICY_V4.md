# Aim Players Game-Mode Policy v4

> Superseded on 2026-12-16 by `docs/PLAYER_FILTER_MODE_POLICY_V5.md`. Kept as historical decision record.

Date: 2026-12-16

## Final owner clarification

The menu should describe the actual target pool directly.

### Deathmatch / proven FFA

- `Aim Players` stays visible.
- The displayed value is `ALL`.
- The row is locked/non-selectable.
- Runtime uses ALL semantics, so every valid non-local player can be targeted regardless of CS team number.

This is both the UI meaning and runtime meaning for Deathmatch. No hidden translation is needed.

### Casual / proven team mode

- `Aim Players` remains selectable.
- Both `ENEMY` and `ALL` are available.
- Default remains `ENEMY`.
- Runtime honors the current selection.

### Unknown / custom / workshop / unproven

- `Aim Players` remains selectable.
- Both `ENEMY` and `ALL` are available.
- Runtime honors the persisted selection.

## Proven identities

- Deathmatch: `CCSGameModeRules_Deathmatch` / `CLASS=DEATHMATCH`
- Casual: `CCSGameModeRules_Noop` / `CLASS=NOOP`

## Runtime mapping

```text
DEATHMATCH
UI      = ALL (locked)
runtime = ALL

CASUAL
UI      = ENEMY / ALL selectable
runtime = selected value, default ENEMY

UNKNOWN / CUSTOM
UI      = ENEMY / ALL selectable
runtime = selected value
```

## Preference handling

The Deathmatch lock must not overwrite the persisted `aimPlayers` choice. When leaving
Deathmatch for Casual or an unknown/custom mode, the stored selection becomes visible
and selectable again.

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
