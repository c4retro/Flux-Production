# FLUX v0.2.27 | Circular Choice Navigation

## Scope

Small UI navigation refinement based directly on v0.2.26. Preserve the slim menu,
white theme, initial Bone selection in UI-test mode, ungreyed testing controls,
Save/Load, NumPad-safe shutdown, DX11 integration, and three-way firing-mode exclusion.

## Changes

- **Fire Key:** cycle `NONE -> LMOUSE -> MIDMOUSE -> SHIFT -> NONE` with Right;
  Left cycles the reverse order, including `NONE -> SHIFT`.
- **Players:** cycle `ALL -> ENEMY -> TEAM -> ALL` (and reverse).
- **Visibility:** cycle `ALL -> VISIBLE -> HIDDEN -> ALL` (and reverse).
- **Theme:** retains existing circular color selection behavior.
- **FOV / Smoothing / Range / Bone:** retain their previous bounded behavior.
- **Firing-mode exclusivity:** Any active Fire Key clears Triggerbot and Auto Fire;
  setting Fire Key back to NONE does not activate either. Existing profile
  validation rejects mutually exclusive combinations.
- **Release identification:** menu and injector console banner/title updated to 0.2.27.

## Conceptual distinction

Players chooses a target team/category: ALL, ENEMY, TEAM. Visibility chooses an
occlusion filter: ALL, VISIBLE, HIDDEN. These settings are UI/persistence placeholders,
**not connected to experimental ESP rendering** in this release. Live visibility
classification does not exist yet. The Box experiment remains unchanged.

## Verification

Portable regression tests cover wraparound in both directions for all three choices,
Fire Key/Triggerbot/Auto Fire exclusivity, persistence validation, and version label.
Portable tests do not prove Windows MSVC builds or in-game rendering. Build DLL and
injector in Visual Studio Debug x64 and verify on private offline test sessions.

## Archive workflow

Copy the ZIP from Downloads to Desktop before extracting, as in the user's current
working process; leave the original versioned archive in Downloads. Windows Smart App
Control may apply trust restrictions to downloaded binaries. Do not disable security.

### Local verification results (non-Windows)

- Portable g++ C++20 build with `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror` **PASS**.
- Portable tests **76 passed, 0 failed**, including two new wraparound tests.
- `tests/verify_research.py` **PASS**; researched offsets remain unverified.
- `tests/audit_projects.py` **PARTIAL**: project XML, solution references, and configurations pass; legacy source-baseline comparison fails on the *unchanged-from-v0.2.26* `Flux_DLL/src/input/KeyGate.h` (intentional earlier changes). No source-hash baseline reset performed.
- Windows MSVC compilation and actual CS2 rendering were **not** tested here.
