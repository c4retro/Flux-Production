# Aimbot Team Select Policy v7

Date: 2026-12-16

## Owner-approved menu behavior

### Casual / proven team mode

```text
Aimbot
  Team Select
    ENEMY
    TEAM
```

- Team Select is enabled/selectable.
- ALL is not exposed in Casual.
- ENEMY is the effective fallback/default.
- A legacy persisted Aim Players value of ALL is treated as ENEMY while Casual is active.
- Switching cycles directly ENEMY <-> TEAM.

### Deathmatch / proven FFA

```text
Aimbot
  Team Select   [greyed out]
```

- Team Select is visible but disabled.
- No ENEMY / TEAM / ALL value is displayed.
- Runtime automatically uses ALL-player semantics because every valid non-local player is hostile in FFA.
- Deathmatch does not overwrite the persisted selection used outside Deathmatch.

### Unknown / custom / workshop

- Existing persisted Aim Players semantics remain available until the mode is positively classified.
- Unknown is not forced to ENEMY because it may be FFA.

## Important runtime limitation

This policy does not claim Casual TEAM targeting is fixed.

Owner proof on the current build established that the enemy-proven spotted-state visibility
signal does not distinguish visible vs occluded teammates in Casual. TEAM targeting therefore
still requires a separately proven teammate line-of-sight mechanism before production use.

The acquisition-stall hotfix remains active:

- locked tracking: 8 ms;
- failed full acquisition: 24 ms.

## Proven mode identities

- Deathmatch: `CCSGameModeRules_Deathmatch` / `CLASS=DEATHMATCH`
- Casual: `CCSGameModeRules_Noop` / `CLASS=NOOP`
