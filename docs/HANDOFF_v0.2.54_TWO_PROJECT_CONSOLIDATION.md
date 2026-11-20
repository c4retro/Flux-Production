# FLUX v0.2.54 | Two-project source consolidation (experimental)

## Purpose and safety baseline

The owner's November 19 direction was to reduce the overlapping native FLUX build
projects to two while preserving the *approved* launcher appearance, in-game menu,
DX11 renderer, ESP filters, bot takeover recovery, Bunny Hop and read-only probe.
This is an architecture cleanup, **not** a feature rewrite. The known-good
gameplay branch is `fix/v0.2.52-bot-pawn-ownership` (commit
`2561c3c82f6e2a6a0e63c5406f5d32edaa0961e3`). This change starts at the
v0.2.53 menu-greyout branch `ui/v0.2.53-grey-unimplemented` (commit
`633930d7a3012204d519f2c98fc2b7599959aa0e`). The separate `c4retro/Cs2Dumper`
repository is untouched.

## Exactly two Visual Studio projects

- `FLUX.sln` at repository root is the sole active solution, `Debug|x64` and
  `Release|x64`, VS 2026 / MSVC v145 / C++20.
- `Flux_DLL/Flux_DLL.vcxproj` generates `flux.dll`, with all game overlay,
  Bunny Hop, and ESP implementation intact.
- `Flux_Launcher_GUI/Flux_Launcher_GUI.vcxproj` generates `FluxLauncher.exe`.
  It now compiles the formerly separate backend/loader/probe sources under
  `Flux_Launcher_GUI/src/backend/` plus their required shared CS2 context code.
- Core tests remain in `tests/` and run through portable scripts, not as a third
  `.vcxproj`. Archived previous project definitions are recoverable through Git
  and the prior v0.2.53 handoff ZIP.

There is NO separate `injector.exe` executable. The GUI launches a hidden
**second instance of itself** with an explicit internal `--flux-engine` option
and inherited stdout/stderr and cancellation handle. This avoids moving the
loader onto the GUI message thread, retains process isolation, preserves the
existing logging/Stop plumbing and keeps the user-visible interface unchanged.
This hidden backend is a separate process but not a separate binary or project.
Direct command syntax for troubleshooting:

```
FluxLauncher.exe --flux-engine --help
FluxLauncher.exe --flux-engine --probe-cs2
FluxLauncher.exe --flux-engine --diagnose-cs2
```

The normal double-click or Visual Studio F5 launches the regular GUI only.
The original backend's guard, module hashing, source offsets, report naming,
DLL load verification and no-automatic-retry semantics are unchanged. The
read-only Probe remains read-only. Launch still requires a private `-insecure`
local CS2 session. No bypass or new memory-write capability has been added.

## Exact build and Windows test

1. Keep the successful v0.2.52 and v0.2.53 source/binary directories intact.
2. Download/extract this branch in a **new** directory. Open root `FLUX.sln`.
3. Build **Debug | x64**. The output directory `bin/x64/Debug/` must contain
   `FluxLauncher.exe`, `flux.dll`, `FluxLogo.png`, and `offsets.json`; clean
   builds must not require or create `injector.exe`.
4. Double-click `FluxLauncher.exe`: inspect that the owner-approved logo,
   colors, fonts, window dimensions, dark scrollbar and controls are unchanged.
5. Use Console > Diagnosis. Confirm read-only `cs2-<PID>.json` in `reports/`;
   Stop and verify the GUI returns to an idle state.
6. Run Console > Probe in a private `-insecure` bot session: confirm read-only
   JSONL samples in `reports/probe-<PID>-<tick>.jsonl`; use Stop to flush and
   finalize report; verify normal shutdown without hangs.
7. Run Launch in the same session. Confirm the existing module-fingerprint
   gate and `flux.dll` loading event. Check Box ESP and ALL/ENEMY/TEAM,
   death -> spectate -> bot takeover -> next spawn, and Bunny Hop (menu closed).
8. Confirm previously unimplemented menu rows are grey and unselectable,
   while Box, Players, Bunny Hop, Theme and Save/Load still work.
9. Test GUI close while backend runs (it must warn and preserve diagnostics).
10. Compare `PERF DX11` timings against the verified v0.2.52 baseline; verify
   the game's visuals and menu are unchanged. Repeat Debug/Release builds.

## Automated checks and limits

- `python tools/check_ui_lock.py` verifies protected visuals' file hashes.
  The GUI main.cpp fingerprint changed only to add self-backend dispatch and
  child command wiring. `docs/UI_LOCK_AUDIT_v0.2.54.json` preserves the old
  and new SHA-256; the other seven locked files remain unchanged. Passing a
  source lock cannot substitute for a Windows pixel/appearance check.
- `python tests/audit_projects.py` verifies exactly two `.vcxproj` files, one
  solution, necessary source inclusions, original read-only probe and loader
  boundaries, and no orphan `injector.exe` dependency.
- `python tests/run_console_controls.py` and `python tests/run_portable.py
  release` run portable C++ tests, not native Windows GUI behavior.
- `powershell -File tests/run_windows.ps1 -Configuration Debug` builds the root
  solution using local MSBuild and probes only the self-hosted `--help` path.
  Native live game and full GUI regressions **remain unverified** until the
  owner performs them on Windows.

## Recovery

- Last live-confirmed gameplay: `fix/v0.2.52-bot-pawn-ownership` at
  `2561c3c82f6e2a6a0e63c5406f5d32edaa0961e3`.
- Last pre-cleanup source: `ui/v0.2.53-grey-unimplemented` at
  `633930d7a3012204d519f2c98fc2b7599959aa0e`.
- Original Bunny Hop archival tag: `v0.2.48-bhop-working`, peeled commit
  `410d29b72d289e1e6764d81088c17275675daeb7`.
- If MSVC or the live test fails, **do not merge or rewrite recovery refs**.
  Return to the last successful folder and report the exact compiler messages
  or probe/GUI output. Do not modify game code to cover for a build-refactor bug.

**No claim of successful MSVC compilation or live CS2 testing is made here.**
