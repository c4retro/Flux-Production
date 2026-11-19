# FLUX v0.2.17 staged menu update — 2026-11-17

## Basis
Source derived from uploaded Flux_v0.2.16(1).zip. Original preserved unchanged. The user has live-verified v0.2.16 injector/DX11 menu, but confirmed Save/Load rows do not provide the requested profile experience.

## Implemented in this staged revision
- Expanded menu to 29 rows: Triggerbot, X-Ray, Range, Players, Visibility added as **disabled research/UI placeholders**; existing Aimbot/ESP/Tools/Misc rows retained.
- Removed Branding row and the separate screen-corner watermark drawing. `c4retro.com` remains within the visible menu only.
- Retained deprecated `branding` JSON field for backwards-compatible loading of old settings; it has no rendering effect.
- Larger, repositioned rounded menu and white-theme presentation as a first pass toward the approved v0.2.18 screenshot. Version display and console title changed to v0.2.17.
- Added serialization and validation for new inert menu fields.
- Preserved injector, DX11 renderer implementation, experimental Box ESP, read-only probe, and offset foundation.

## Explicitly NOT implemented
- The mockup's Save Profile / Load Profile popup and named profile storage. Existing Save/Load action paths remain and may write/read default settings.json, but the user has confirmed they do not deliver the desired profile UI. Do not call profile management functional.
- Pixel-perfect visual match, Windows MSVC compilation, and CS2 runtime validation. These require testing on the user's Windows gaming machine.
- Any of the newly listed gameplay features. They are inert placeholders.

## Tests
- Portable C++ core/game suite: 64/64 passed on Linux, GCC C++20 -Wall -Wextra -Wpedantic -Werror -O0.
- tests/audit_projects.py: PASS.
- tests/verify_research.py: PASS.
- MSVC Debug/Release x64 and in-game screenshot comparison: PENDING.

## Next checkpoint
Implement named profiles and Save/Load modal UI with real text input, while preserving the Flux API and config compatibility. Test on Windows; compare against the exact approved v0.2.18 reference. Keep this staged source separate from v0.2.16.
