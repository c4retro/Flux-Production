# FLUX v0.2.59 — Injector and Research applications

**Status: Windows/MSVC and live CS2 testing required.** Branch is experimental and starts from the owner-confirmed v0.2.58 gameplay baseline, CS2 build 26798866. The protected in-game Box ESP, Bunny Hop, player filters, bot takeover ownership code, DX11 renderer, and menu files are unchanged.

## One Visual Studio solution, three projects

Open root `FLUX.sln`, select **Debug | x64**, then **Rebuild Solution**. Projects:

| Solution project | Build result | Responsibility |
| --- | --- | --- |
| `Flux_DLL` | `flux.dll` | Existing in-game ESP/Bunny Hop/menu, unchanged |
| `Injector` | `FluxInjector.exe` | Existing-branding GUI, waits for `cs2.exe`, loads `flux.dll` automatically once per game process, shows compact status, no Launch button or console |
| `FLUX_Research` | `FluxResearch.exe` | Dedicated Scan & Probe GUI, automatic update detection, embedded read-only Dumper, live gameplay sampling, compatibility/diagnostic reports |

All build products are copied to the shared `bin/x64/Debug/` (or Release) folder together with `offsets.json` and `FluxLogo.png`. Keep the three artifacts together. Neither launcher executable is a replacement for the other. Do not run both old and new Injector applications simultaneously.

## Injector: automatic game wait, no buttons

1. Build the solution and start `FluxInjector.exe`.
2. Its compact GUI displays **Waiting for Counter-Strike 2...** when the game is absent.
3. Start CS2 in your private/offline `-insecure` DX11 practice session. Injector waits for a visible game window, fully loaded client/engine modules, and a stable window, then tries **one** `flux.dll` load per process lifetime.
4. On success, press **Insert** in the CS2 window to show the existing FLUX menu. The GUI displays the load/render status. It does **not** open a console or ask you to click Launch.
5. Close Injector whenever desired; it does not call `FluxStopV2` on close. If the game exits while Injector remains open, it returns to waiting. If an attempt fails, it records details in `bin/x64/Debug/logs/injector-*.log`, and **does not retry repeatedly against the same running game**. Restart CS2 for another load attempt.

The `Injector` project alone compiles the remote DLL bootstrap (`Injector/src/process/ModuleLoader.cpp`). It has no Dumper, Probe, diagnosis, or scan code.

## FLUX Research: all diagnostics in one place

1. Start `FluxResearch.exe` directly. The separate Research GUI opens into **Scan & Probe**, **Stop**, **Clear**, and **Copy** controls. The former two-window launcher is not displayed.
2. Click **Scan & Probe**, join a private practice match, and play normally. The initial Diagnosis snapshot is saved first, auto-discovery extracts and compares current-build candidates as needed, and gameplay sampling runs **until you click Stop** or CS2 exits.
3. Look under `bin/x64/Debug/reports/auto-recovery/build-.../recovery.json` for the consolidated JSON report. Raw diagnostics, logs and JSONL files remain in `bin/x64/Debug/reports/`.

Research compiles no remote DLL loader and its CLI explicitly rejects `--cs2`. Research findings **do not** automatically enable offsets or gameplay features. New build fingerprints, candidates, ground-state, velocity, skeleton/model-state hypotheses, and angle/target-geometry dry-runs remain read-only pending validation. Bone-array identification and aimbot automation remain incomplete.

## Recovery, tests and known limitations

- The previous live-confirmed v0.2.58 branch remains intact and can be built independently if the new GUI or automatic-loader flow fails.
- Portable core, UI control, solution structural checks, and source-only tests can run with `python3 tests/run_portable.py release`, `python3 tests/run_console_controls.py`, `python3 tests/audit_projects.py`, and `python3 tests/test_split_v0_2_59.py`.
- **Windows/MSVC compilation, app startup, injection, and live CS2 behavior have not been tested here.** Inspect the *first* actual MSVC compiler/link error before changing other code. There is no anti-cheat bypass; test only in your private `-insecure` environment.
- The user-facing design retains the familiar Injector logo/red border/Windows light/dark styling but removes both lower buttons and closes their space. Research retains the approved console controls and dark scrollbars in its own GUI.
- This is an application separation release, **not** the full future automatic self-repair engine. Existing Scan & Probe discovery is preserved unchanged, and offsets are not silently deployed.
