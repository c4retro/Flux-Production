# FLUX v0.2.29 | Bone Choice Circular Navigation

**Date:** 2026-11-17  
**Base:** v0.2.28 Players-Only ESP Menu ZIP  
**Scope:** Small UI-only adjustment, no feature/offset/renderer changes.

## Change

- **Bone** now cycles continuously in both directions: `Head -> Body -> Dick -> Feet -> Head` with Right and reverse order with Left.
- Unlike FOV, Smoothing, and Range, Bone is a fixed choice list rather than a numeric range.
- Bone's persisted integer values (0-3), names, settings schema, and saved-profile meanings are unchanged.
- Menu/console release labels are v0.2.29.
- Fire Key, Triggerbot, and Auto Fire exclusivity, Players ALL/TEAM/ENEMY choice and legacy value mapping, Save/Load, colors, current slim menu, and other UI-test controls are preserved.
- Gameplay functions associated with the ungreyed menu controls are not newly implemented by this change.

## Test coverage

- Existing Bone expectation changed from upper clamp to wrap.
- New focused test cycles Bone twelve times each way, validates every label, verifies bidirectional wrap and settings validation.
- Strict-warning C++20 portable tests: **79 passed, 0 failed** with `g++ -std=c++20 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -O0`..
- Offset provenance/research validation: **PASS**, 65 offsets remain unverified in the installed game.
- Project/solution mapping audit checks: **PASS**, but the full legacy audit still fails on unchanged `Flux_DLL/src/input/KeyGate.h` baseline hash.
- Windows/Visual Studio Debug x64 and CS2 runtime **not verified** in the Linux development environment.
- Known historical project-audit baseline hash mismatch may remain; do not treat as a new source regression.

## User workflow

Copy downloaded archive to Desktop, extract, and build both Visual Studio solutions Debug x64. Verify Bone wraps with Left/Right while other controls remain unchanged.
