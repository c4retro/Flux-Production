# FLUX v0.2.38a — disable main Console button while console window is open

Base: FLUX v0.2.38 (unchanged injector, DLL, menu, offsets, report logic).

## Change

- Main window Console button is disabled while the separate console exists.
- Closing the console immediately enables the main Console button again, including if Probe or Diagnosis is still running.
- Reopening the console displays the retained output and continues live updates.
- Console button is not disabled if creating the console window fails.
- The existing Launch/Probe/Diagnosis mutual-exclusion and Stop/Clear/Copy logic is preserved.
- Added two portable policy tests and updated source-wiring check. The `v0.2.38a` version applies to GUI display only.

## Verify on Windows

1. Open `Flux_Launcher_GUI/Flux_Launcher_GUI.sln`, Rebuild Debug x64.
2. Open launcher, click Console, confirm main Console button turns grey and cannot open a second window.
3. Close the console using X. Confirm main Console button is clickable again.
4. Open Console, start Probe, close Console; verify button re-enables, then reopen and check output continues. Stop probe and verify final report is written.
5. If you cannot build, share the first **Build Only** compiler error.

Portable checks: `python3 tests/run_console_controls.py` and `python3 tests/run_portable.py release`.
Windows MSVC build and live UI remain unverified until tested on a Windows host.
