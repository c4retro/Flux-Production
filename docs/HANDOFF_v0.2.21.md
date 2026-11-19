# FLUX v0.2.21 — menu spacing and Range visibility

Base: v0.2.20_WARNING_CLEANUP_SOURCE.zip. This is a focused, source-only menu layout revision, not a new loader or offset release.

## Changed

- `MenuLayout.h`: displayed DLL/menu version updated to **v0.2.21**.
- `Injector_EXE/src/diagnostics/Console.h`: injector banner updated to **VERSION 0.2.21**.
- `MenuLayout.cpp`: each of the three separator rows now uses 12 logical pixels instead of 24, while normal menu rows retain their original 24-pixel pitch, font size, and positions within sections. The menu panel height tracks the new layout so the footer remains inside the border.
- `MenuModel.cpp`: fixed the actual missing Range label defect: the row's seventh initializer argument is **indentation**, not numeric step. Its old value `100` positioned the label 2,400 logical pixels rightward, outside the menu and screen. Changed the indent to `1`, matching the rest of ESP. This does **not** activate or alter the disabled Range feature or the displayed `1000` value.
- `tests/core_tests.cpp`: added an explicit Range label/value command regression test that checks the indentation and shared baseline. Updated the pre-existing header and layout tests that still asserted v0.2.18/23-pixel geometry. These tests check source-side layout commands only, not the Windows DX11 presentation.

## Preserved

- Injector loading logic, DLL lifecycle and DX11 renderer, font atlas, and graphics hooks
- Profile Save/Load UI and keyboard handling, settings/config format
- Game observation / offset research, feature availability, and ESP research code
- Menu feature order, colors (including disabled Range), selection and normal row spacing

## Validation boundary

Portable C++ tests may run here; MSVC builds and live in-game rendering **must** be checked in Visual Studio Debug x64. The previous inability to confirm DLL load was not shown to be caused by compiler warnings.

## Validation performed in this environment

- Strict GCC C++20 isolated compilation of `MenuModel.cpp` and `MenuLayout.cpp`: PASS (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror`).
- `python3 tests/run_portable.py release`: **65 passed, 0 failed** (31 portable core/menu tests + 34 game/research tests). This is a Linux portable run, not MSVC or DX11 testing.
- `python3 tests/audit_projects.py`: project, source paths, linkage, and solution mapping checks PASS; the pre-existing legacy baseline hash check reports `working menu/config changed: Flux_DLL/src/input/KeyGate.h`. This file was not changed by v0.2.21, and the baseline audit is not a passing audit.
- Release packaging performs ZIP CRC integrity and a complete comparison against the parent source archive to confirm only the intended source/test edits and new documentation.

## User validation

Build `Flux_DLL.sln` and `Injector_EXE.sln` as Debug x64. Confirm zero errors, compare displayed DLL and injector versions, and inspect `Range`, `Players`, `Visibility`, section spacing, and Save/Load dialogs in the private offline DX11 test. If the DLL again fails to load, preserve loader output; this release intentionally does not modify the injection/loading implementation.
