# Player Filter Game-Mode Policy v5

> **Historical/current split:** superseded for Aimbot Team Select by `docs/AIM_TEAM_SELECT_POLICY_V7.md`. The ESP policy in this document remains applicable unless a later ESP-specific policy supersedes it.

Date: 2026-12-16

## Owner-approved final behavior

Both player filters are mode-aware.

### Deathmatch / proven FFA

```text
Aim Players = ALL     locked / greyed out
ESP Players = ALL     locked / greyed out
```

Runtime behavior:

- Aim targets every valid non-local player.
- ESP includes every valid non-local player.
- Neither Deathmatch override overwrites the persisted selection used outside Deathmatch.

### Casual / proven team mode

```text
Aim Players = ALL / TEAM / ENEMY     selectable
ESP Players = ALL / TEAM / ENEMY     selectable
```

Defaults:

- Aim Players defaults to ENEMY.
- ESP Players defaults to ENEMY.

Runtime behavior:

- ALL includes all valid non-local players.
- TEAM includes only same-team players, still excluding the local pawn.
- ENEMY includes only opposing-team players.

### Unknown / custom / workshop / unproven

Both selectors remain selectable with ALL / TEAM / ENEMY and the persisted owner
selection is honored. Unknown is never silently forced to ENEMY because it may be FFA.

## Stored-value compatibility

Aim Players keeps existing profile meanings:

- 0 = ENEMY
- 1 = ALL
- 2 = TEAM (new)

ESP Players keeps its existing meanings:

- 0 = ALL
- 1 = ENEMY
- 2 = TEAM

Existing Aim profiles therefore do not change meaning when TEAM is added.

## Proven mode identities

- Deathmatch: `CCSGameModeRules_Deathmatch` / `CLASS=DEATHMATCH`
- Casual: `CCSGameModeRules_Noop` / `CLASS=NOOP`

These identities were owner-proven in-game on the exact supported build.

## Scope guard

This policy must not alter:

- v7 visibility enforcement;
- v6/v7 acquisition performance;
- FOV 01..25 and acquisition-only semantics;
- Head target binding;
- MMB lock behavior;
- exact-build/module-fingerprint validation;
- unrelated ESP/Misc behavior;
- Dumper ownership of generated offsets.
