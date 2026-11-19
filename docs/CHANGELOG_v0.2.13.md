# Flux v0.2.13 — sezzyaep/CS2-OFFSETS snapshot integration

## Scope

- Updated `offsets.json` with **all 31 decimal offsets supplied on 2026-11-16**, converted exactly into `0x`-prefixed hexadecimal strings. There are 65 definitions: 63 present candidates and 2 explicitly missing pre-existing definitions.
- Retained all 42 previous profile entries including the local-player field/schema offsets used by the probe. Added 23 global entries across `client.dll`, `engine2.dll`, `inputsystem.dll`, `matchmaking.dll`, and `soundsystem.dll`.
- Classified nine nested structure member offsets as `field_offset`, not module RVAs. Their `structure` names and `data_type` fields are research annotations, not independently validated.
- The bundled Nov 13 upstream snapshot agrees with **30 of 31** supplied globals. The exception is `client.dll/dwGameRules`: supplied **29017480 (`0x1BAC588`)**, bundled snapshot **39139304 (`0x25537E8`)**. The supplied value is installed as requested and linked to **sezzyaep/CS2-OFFSETS**; it remains unverified against the local game build.
- Added `docs/research/user-supplied-global-offsets-2026-11-16.json` to retain the original decimal input and source URL, so future diffs are reproducible.
- Recorded the public repository file URL on all 31 entries, with revision `main-snapshot-2026-11-16-unpinned`. This is **not** an immutable Git commit. The offset parser still requires HTTPS URLs, and the offsets remain `unverified`.
- Fixed both MSBuild projects' `CopyInitialOffsetProfile` step to refresh `bin/x64/<Config>/offsets.json` whenever the source profile changes. This is necessary so a rebuild uses these values even if a previous output copy exists. Note: building now replaces user-edited offset profiles in the output directory; edit the source profile instead.
- Updated active probe metadata and console version strings to v0.2.13.

## Source and provenance

- Original source identified by the user: https://github.com/sezzyaep/CS2-OFFSETS/tree/main
- Checked the public `offsets.json` via its raw endpoint on 2026-11-16; all **31 supplied decimals matched** the visible repository content.
- `main` is a moving branch; we deliberately use a dated, **unpinned** reference rather than claiming a known Git SHA or that a published offset is runtime-verified.
- Values can diverge from the older research archive. `dwGameRules` is the sole divergent value in this particular comparison.

## Intentionally unchanged

- Entity-list chunk/stride/handle traversal and current failure tracing, DX11 renderer, working menu, DLL lifecycle, injector process loading, settings, and reports-folder behavior.
- Existing research-only profile remains **unbound** (`steam_build_id=null` and no official module hashes). Offset values are **not** VERIFIED solely by inclusion in this package.
- `--probe-cs2` retains its conservative Steam build `26598758` and observed `client.dll` SHA-256 gate. Supplying offsets does not authorize bypassing game-version compatibility checks.
- This is not a working box ESP. In the previous v0.2.11 live session all 184 entity scans returned zero player candidates; v0.2.12 diagnostics have not yet been evaluated live.

## Next validation

1. Extract v0.2.13 into a fresh folder, keeping v0.2.12 as a rollback.
2. Open both VS 2026 solutions, Clean/Rebuild Debug x64, and confirm `bin/x64/Debug/offsets.json` contains the new 65-entry profile.
3. Start CS2 in private `-insecure` practice. Use `./injector.exe --probe-cs2` (PowerShell: `.\injector.exe --probe-cs2`) to inspect rejection stages **only if needed**; otherwise exercise the normal DLL menu baseline first.
4. Do not interpret a successful compilation or a published offset match as verified player enumeration/projection.

## Quality gates

- Run `python tests/verify_research.py` to reproduce 31 conversions, check the named-source metadata and the single disagreement with the older bundled reference. The suite is not a network freshness check.
- Run `python tests/audit_projects.py` for Visual Studio solution/ref integrity.
- Run `python tests/run_portable.py release` and optionally `sanitized`; these do not replace an MSVC or in-game test.
