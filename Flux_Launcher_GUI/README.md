# FLUX v0.2.54 | Consolidated native launcher

**Use `../FLUX.sln`** (Debug x64) rather than the old GUI solution; it has two
projects: `Flux_DLL` and `Flux_Launcher_GUI`. This one GUI executable also
runs a hidden `--flux-engine` backend child for the existing Launch, Probe and
Diagnosis actions. It is not a new in-game renderer or a GUI redesign.

Required output files: `FluxLauncher.exe`, `flux.dll`, `FluxLogo.png`,
`offsets.json`. `injector.exe` is no longer built or needed. Console output,
read-only report creation, stop events and existing DLL load validation remain.
See `../docs/HANDOFF_v0.2.54_TWO_PROJECT_CONSOLIDATION.md` for validation and
rollback. The following older documentation is retained for reference and
refers to the historical three-project architecture.

---

## Current v0.2.57 workflow: Scan & Probe

1. Open the root `FLUX.sln` in Visual Studio 2026 and **Rebuild Solution** under **Debug | x64**.
2. Start CS2 in a private/offline `-insecure` practice session.
3. Open `FluxLauncher.exe` and click **Console → Scan & Probe** (one button). A Diagnosis snapshot saves first. The integrated native scanner then discovers current-build offset candidates or reuses a fingerprint-matched cache.
4. **The probe stays active while you join and play.** Move, crouch, jump, respawn and use bot takeover if needed. It samples every 500 ms without a fixed end timer.
5. Click **Stop** to flush the capture. Send the one file in `bin/x64/Debug/reports/auto-recovery/build-.../recovery.json`. It includes diagnostics, offset/schema candidates, bounded early/live/late sample evidence, and candidate-validation warnings.

The Console toolbar is now **Scan & Probe | Stop | Clear | Copy**. The legacy command-line `--diagnose-cs2` / `--probe-cs2` flags remain for scripts only. The original `offsets.json` is never silently replaced; read-only candidate research does **not** re-enable ESP, Bunny Hop, or aimbot on an unverified game build. This is an experimental source release awaiting Windows/MSVC and live gameplay validation.

The remainder below documents **historical v0.2.41b behavior only** and should not be followed for the current build.

---

# FLUX v0.2.41b — compact native Windows launcher + mutually exclusive diagnostics

In v0.2.41, **Launch** and **Console** use the same existing owner-drawn button renderer as the Console window buttons, and the console scrollbars have dark tracks/thumbs. The window geometry, logo, colors outside the scrollbars, and functionality remain unchanged.

The launcher was rebuilt to match the approved **simple** screenshot, replacing the oversized v0.2.35 custom-skin interface. The original `injector.exe` still performs all CS2 detection, diagnostics, logging, and DLL loading. The GUI never invents offsets or changes the game code.

## What the user will see

- **Flux Injector**: compact native Windows window, Windows 11 light/dark-aware client background, black logo panel with a thin red border, the existing red-and-white syringe/shield FLUX artwork, rounded Fluent-style **Launch** and **Console** buttons, and `c4retro.com` at bottom right.
- **Flux Console**: another native Windows window with a black scrollable diagnostics pane, white monospaced text, a red border and horizontal red separators, fixed application/version heading and real status footer. A light/dark-aware bottom toolbar contains **Probe**, **Diagnosis**, **Stop**, **Clear**, **Copy** rounded Windows 11-style native buttons.
- The **Console window does not open on its own**. Press **Console** to reveal it. The launcher Console button is **disabled/greyed out while that window is open** and immediately re-enabled after it closes, including when diagnostics are still running. Closing the window will not close or kill the injector.
- **Launch** invokes the **existing** `injector.exe` using redirected stdout/stderr and `CREATE_NO_WINDOW`; the GUI buffers its real output even with Console closed.
- **Probe** runs `injector.exe --probe-cs2` and **Diagnosis** runs `injector.exe --diagnose-cs2`. Opening Console does not auto-run anything. While any of the three modes is running, **Launch / Probe / Diagnosis are all disabled** (greyed out) until it exits. A second process cannot start through a queued click either.
- **Stop** is enabled during Probe or Diagnosis, then disables after a single click; it signals a Win32 event inherited by the injector's existing cancellation handler. **No TerminateProcess**. The probe writes its JSONL summary on orderly stop after sampling has begun. Stop is disabled during a normal Launch session.
- **Clear** empties the displayed and buffered console output; **Copy** copies accumulated output to the Windows clipboard. Both remain usable while processing (Copy is disabled if the log is empty).
- A success state is displayed only after an actual DLL-load confirmation or renderer-ready message; researched offsets never become 'verified' merely by being printed.

## Windows build and run

1. Copy the versioned ZIP from Downloads to Desktop, then extract it there, following the user's tested workflow.
2. Open `Flux_DLL/Flux_DLL.sln` in Visual Studio 2026; **Build / Rebuild** under **Debug | x64**.
3. Open `Flux_Launcher_GUI/Flux_Launcher_GUI.sln`; **Build / Rebuild** under **Debug | x64**. This GUI solution includes `Injector_EXE` as a project reference, so it builds the diagnostic engine too.
4. Confirm the output folder `bin/x64/Debug/` contains `FluxLauncher.exe`, `FluxLogo.png`, `injector.exe`, `flux.dll`, and `offsets.json`.
5. Launch `FluxLauncher.exe`. Press **Launch** to run the existing injector in a private offline `-insecure` development session. Press **Console** for the read-only diagnostic controls.
6. With Console open, choose **Probe** or **Diagnosis**. Both become greyed out until the current run completes or you press **Stop** and it exits. The status line shows which action is running. When Probe stops after sampling, inspect `bin/x64/Debug/reports/probe-*.jsonl`.
7. Use **Clear** to reset the buffer and **Copy** to capture the current text.

The separate `Injector_EXE/Injector_EXE.sln` is retained and can also be run from a traditional console.

## Important scope and limitations

- The screenshot's sample game names, PIDs, module addresses, and success text are **not hard-coded**. The actual console shows genuine injector messages, including `UNVERIFIED` when offsets remain unverified. Red separator lines belong to the console frame, not to fabricated diagnostic output.
- The top-level window frame and active/inactive title bars remain fully OS-rendered. DWM controls dark captions and rounded window corners. Only owner-drawn buttons use a matching Windows 11 Fluent-style client palette, with hover, pressed, keyboard-focus, and disabled states. It does not require WinUI 3 or change any launcher layout coordinates.
- No Smart App Control or antivirus bypass was implemented.
- No DLL, game offset, menu setting, or ESP behavior was changed. The injector `main.cpp` and `diagnostics/Console.h` have only a small optional inherited-cancellation-handle bridge for orderly GUI Stop; standalone flags/Q/Esc/console Ctrl+C remain supported.
- The two noisy duplicate macro definitions in GUI main.cpp are removed, since `Flux.Common.props` already defines `WIN32_LEAN_AND_MEAN` and `NOMINMAX`.
- The new portable button-state tests run using `python3 tests/run_console_controls.py`. The Windows launcher must still be compiled and visually tested with the user's MSVC toolchain.
- The portable test suite was run in Linux, but the Windows-specific launcher still needs an actual MSVC build and live UI check.
- If the launcher exits while the engine is running, a warning prevents accidental loss of the console buffer. Start a new session only after the previous injector finishes.

## v0.2.41b initial dark-scrollbar paint hotfix

The custom dark scrollbars now restack and paint **after** the EDIT control draws its native non-client scrollbars on window creation, activation, size/theme changes and native scrollbar repaint. This addresses white scrollbars remaining visible until clicked. No changes to dimensions, styles, geometry, artwork, color values, buttons, console data, DLL or injector. Windows runtime verification is still required.
