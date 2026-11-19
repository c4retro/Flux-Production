# Flux v0.2.8 handoff

## What was implemented

- Separate structural RVA bounds preflight, compiled into the launcher and portable test project.
- Build binding status and diagnostics JSON summary; no automatic promotion of offset values to verified.
- Three focused regression tests.

## Not modified

- `flux.dll` source, DirectX renderer, menu, Save and settings.
- `ModuleLoader.cpp`, injector automatic loading sequence, game window readiness logic.
- `offsets.json` values and original pinned research provenance.

## Windows test (not executed here)

1. Preserve your backed-up v0.2.7. Extract v0.2.8 in a separate folder.
2. Build `Injector_EXE.sln` Debug x64; build `Flux_DLL.sln` only if needed to restore binaries.
3. With private CS2 -insecure running, run `injector.exe --diagnose-cs2` (no DLL load) and review offset summary.
4. Inspect the JSON report under `%LOCALAPPDATA%\Flux\reports` for per-entry `structural_preflight`.
5. Then test normal automatic launcher; verify game/menu remain stable.

A value fitting in a module is **not** verified. `STALE` is reserved for a known mismatch with an identified build; this research profile is `UNBOUND` until valid target-build provenance exists.
