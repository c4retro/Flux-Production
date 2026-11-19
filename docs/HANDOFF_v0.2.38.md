# FLUX v0.2.38 — Compact Console Actions and Mutual Exclusion

Date: 2026-11-18

## Baseline and scope

Direct continuation of `Flux_v0.2.37_EXISTING_PROBE_DIAGNOSTICS_SOURCE.zip`. **Do not rebuild FLUX from scratch.** Keep the approved compact v0.2.36 Windows-native launcher and existing probe v0.2.37. DLL, menu, ESP, settings, profiles, `offsets.json`, signature inventory, research masks, process observation, and probe evidence logic are byte-identical to v0.2.37.

## User-visible design

- Main launcher: **unchanged**, native Windows silver/white background, red-bordered black FLUX logo, Launch and Console, c4retro.com footer, 398 x 436 client area.
- Console: native Windows window (568 x 480 starting client size), thin red frame, black output, Consolas text, red separator lines and status footer. **Probe | Diagnosis | Stop | Clear | Copy** along the bottom, same Windows-native buttons as the main launcher. Resizable with a minimum width so button labels stay readable.
- Probe: existing `injector.exe --probe-cs2`, redirected stdout and stderr.
- Diagnosis: existing `injector.exe --diagnose-cs2`, redirected stdout and stderr.
- **Mutual exclusion:** Launch, Probe, Diagnosis are all disabled while any of the three runs. A separate `gRunning.exchange(true)` prevents a second start even from stale/queued button events. At exit, restore all start buttons. Console may be closed and reopened without losing output or starting a new task.
- Stop: enabled **only** for an active Probe or Diagnosis; after click it disables itself and remains disabled until process completion. Stop requests cancellation, does not terminate the child. Probe writes the JSONL summary if sampling started; stopping before readiness does not synthesize an empty report.
- Clear: discard displayed/buffered output; new output continues normally. Copy: clipboard operation for real buffered output only, disabled when empty.
- Starting an action adds a truthful local action label; messages, memory addresses, offsets, and errors are **always forwarded from the real injector**. No fake example values or success indications.

## Source changes

1. `Flux_Launcher_GUI/src/main.cpp`: native controls, console bottom toolbar, real command routing, single-process lock and button states, clipboard, buffered output and child-exit reporting, custom event Stop and source macro redefinition warning cleanup; retains graphics and output handling.
2. `Flux_Launcher_GUI/src/ConsoleControlState.h` (new): portable testable UI control-state policy, including explicit grey-out conditions for each mode.
3. `Flux_Launcher_GUI/Flux_Launcher_GUI.vcxproj` and `.filters`: register the new header.
4. `Injector_EXE/src/main.cpp`: accept internal `--flux-cancel-handle=<integer>` for an inherited cancellation event; **normal CLI usage unchanged**.
5. `Injector_EXE/src/diagnostics/Console.h`: optional inherited event on the original `Cancellation` class, still responds to Q/Esc/Ctrl+C in console sessions. Banner version updated.
6. `Flux_Launcher_GUI/README.md`, this handoff, and new `tests/console_controls_tests.cpp` + `tests/run_console_controls.py`.

## Cancellation implementation

The GUI creates a **manual-reset inheritable Win32 event** for the read-only modes, passes its handle as an argument to the same child whose stdout/stderr it captures, and clears inheritability in the parent immediately after `CreateProcessW`. The existing `Cancellation` object takes ownership of the *child's inherited handle*. GUI Stop calls `SetEvent`. `probeCs2` sees the event in its existing polling/waits, exits its sampling loop, flushes its final JSONL summary, and closes normally. Parent closes its own handle after the child finishes. No forced termination, anti-cheat bypass or new game memory operation.

The main Launch workflow deliberately does not expose Stop, preserving its existing DLL unloading semantics.

## Tests performed

- `python3 tests/run_portable.py release`: **86 passed, 0 failed**. Covers the unchanged menu/game/offset core, not the Windows GUI.
- `python3 tests/run_console_controls.py`: **8 portable control tests passed** plus static wiring checks for action flags, button disable logic, inherited Stop signaling, and removal of duplicate GUI macro definitions.
- `python3 tests/verify_research.py`: PASS provenance guard; still **not** validation of live offsets.
- Source-preservation comparison against original v0.2.37 ZIP: modifications limited to five existing files plus new header/tests/docs. No prior files removed.
- GUI MSVC x64 **not available in the Linux authoring environment**: no claim of an actual Windows build or live GUI/child test. Require Windows Debug x64 rebuild and live button/exiting behavior verification.
- Existing `tests/audit_projects.py` expects two solutions, while the preserved repository has three; do not claim it passes.

## Windows verification sequence

1. Copy ZIP from Downloads to Desktop, then extract it (the user's established workflow).
2. Rebuild `Flux_DLL/Flux_DLL.sln` and `Flux_Launcher_GUI/Flux_Launcher_GUI.sln` in Visual Studio 2026 Debug | x64. GUI solution builds Injector_EXE too.
3. Run `bin/x64/Debug/FluxLauncher.exe`, click Console. Ensure all five buttons appear with readable labels.
4. Click Probe in a private `-insecure` bot session on the **guarded matching CS2 build**. Verify Probe, Diagnosis, and main Launch grey out, Stop enables, console updates. Click Stop once; wait for report save and all start buttons to re-enable. Check JSONL `summary` record when sampling occurred.
5. Click Diagnosis. Verify Probe greys out; inspect console for real diagnostic output and actual exit status; should re-enable afterwards. Test Clear, Copy, close/reopen Console, and ensure normal Launch still works.
6. If compiler errors appear, capture **Build Only** first compiler error rather than cascading IntelliSense warnings. Do not delete the supported build+fingerprint guard to make probing run on an unknown version.
