# Player Mode Policy v5

Date: 2026-12-16

## Owner-approved final behavior

FLUX applies the proven game-mode identity to both target selectors.

### Deathmatch / proven FFA

Runtime identity:

- `CCSGameModeRules_Deathmatch`
- F8 label: `CLASS=DEATHMATCH`

Menu behavior:

- `Aim Players = ALL`
- `Aim Players` is greyed / non-selectable.
- `ESP > Players = ALL`
- `ESP > Players` is greyed / non-selectable.

Runtime behavior:

- Aim uses ALL semantics.
- ESP uses ALL semantics.
- Every valid non-local player may be included regardless of ordinary CT/T team number.
- The owner's stored Casual/custom selections are not overwritten by the Deathmatch lock.

### Casual / proven team mode

Runtime identity:

- `CCSGameModeRules_Noop`
- F8 label: `CLASS=NOOP`
- This mapping is owner-proven for Casual on the current exact supported build.

Menu behavior:

- `Aim Players` is selectable with `ALL / TEAM / ENEMY`.
- `ESP > Players` is selectable with `ALL / TEAM / ENEMY`.
- Default for both remains `ENEMY`.

Runtime behavior:

- Aim honors the selected three-way policy.
- ESP honors the selected three-way policy.

### Unknown / custom / workshop / unproven

- Both selectors remain selectable.
- Both expose `ALL / TEAM / ENEMY`.
- Stored user selections are honored.
- No team/FFA assumption is made.

## Persisted values and compatibility

Aim Players preserves historical values:

- `0 = ENEMY`
- `1 = ALL`
- `2 = TEAM` (new in v5)

ESP Players retains its existing values:

- `0 = ALL`
- `1 = ENEMY`
- `2 = TEAM`

Old Aim profiles using 0 or 1 therefore remain valid and unchanged.

## Display cycle

Both selectors present the user-facing cycle:

```text
ALL -> TEAM -> ENEMY -> ALL
```

The persisted numeric encodings remain stable even though their stored ordering differs.

## Deathmatch override and preference restoration

The Deathmatch lock is an effective runtime/UI override only.

Example:

1. In Casual the owner chooses Aim `TEAM` and ESP `ENEMY`.
2. Enter Deathmatch.
3. Both rows display locked grey `ALL`; runtime uses ALL for both.
4. Return to Casual.
5. Aim returns to `TEAM`; ESP returns to `ENEMY`.

No persisted preference is rewritten just because Deathmatch was entered.

## Aim TEAM semantics

TEAM is a real runtime filter, not a menu-only state.

- ENEMY: target team differs from local team.
- ALL: any valid non-local player.
- TEAM: target team equals local team.
- Local pawn remains excluded in every mode.
- Existing visibility enforcement remains required.
- Existing persistent MMB lock is dropped if its target no longer matches the selected player relation.

## Scope guard

This change must not alter:

- v7 visibility enforcement;
- v6/v7 acquisition performance;
- FOV 01..25 and acquisition-only semantics;
- Head target binding;
- MMB lock behavior apart from the requested player relation filter;
- exact-build/module-fingerprint fail-closed validation;
- unrelated ESP visual drawing behavior;
- Bunny Hop, Skittles, No Flash, No Smoke;
- Dumper ownership of generated offsets.

## Proven source inputs

- Game-mode profile remains the existing 84-entry Dumper profile.
- No Dumper change is required for this policy revision.
- Owner-proven game-mode identities remain Deathmatch=`DEATHMATCH`, Casual=`NOOP`.
