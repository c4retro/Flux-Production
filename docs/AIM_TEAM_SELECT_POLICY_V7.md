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


## Exact candidate and validation

Repository:

`c4retro/Flux-Production`

Branch:

`feature/aim-team-select-policy-v7`

Exact commit:

`9a204f510edf0ec2d53c9daaa8946ed658d0184a`

Exact source ZIP:

`FLUX-aim-team-select-policy-v7-9a204f510edf0ec2d53c9daaa8946ed658d0184a.zip`

SHA-256:

`e6feb7d401398bc86f8bd224f2d09bc2d93ae0d57a64e090922c07ccda5f849c`

Validation:

- source/repository integrity: PASS;
- UI lock: PASS;
- portable regression: 142/142 PASS;
- game tests: 37/37 PASS;
- Windows Release x64: PASS;
- package provenance: PASS;
- ZIP integrity: PASS.

Matching strict Dumper profile:

- repository: `c4retro/Cs2Dumper`;
- commit: `d2267a22b6fa5bde3f625f8eae80a9bf74f4e638`;
- profile entries: 84.

For the complete decision/evidence history, read:

`docs/HANDOFF_2026-12-16_AIM_MODE_TEAM_SELECT.md`
