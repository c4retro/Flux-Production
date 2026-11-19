# FLUX v0.2.22 — keypad-safe shutdown shortcut

Based on the complete v0.2.21_MENU_LAYOUT_FIX_SOURCE.zip, no project recreation.

## Reason for change

The user's live v0.2.21 logs show the DLL and renderer loaded, a menu frame was presented, and approximately 10 seconds afterward the application logged **Shutdown requested** followed by orderly hook and graphics teardown. There was no exception in the supplied logs. Existing runtime polled `VK_END` directly, and the menu treated an `End` event as unconditional shutdown. NumPad 1 with Num Lock off can generate `VK_END` on Windows. This *might* explain an unexpected stop; the logs do not identify which physical key produced it, and the user reports not using the numpad.

## Changed

- `src/integration/Runtime.cpp`: no longer polls `VK_END`; new dedicated deliberate **Ctrl+Shift+F12** chord requests orderly integration shutdown, on a fresh edge only. The chord is primed on focus regain to avoid accidental stop, and works while a Save/Load modal is open. The integration log records the exact chord when used.
- `src/integration/Runtime.cpp`: NumPad 8/2/4/6 support Up/Down/Left/Right navigation with Num Lock on; regular arrow navigation and Num Lock off continue to work. NumPad 1 is not an action key.
- `src/integration/ShutdownShortcut.h`: small portable predicate used by runtime and tests.
- `tests/core_tests.cpp`: coverage for the required three-key chord, no incomplete chord, no repeating, focus priming; menu version assertion updated.
- `Flux_DLL/Flux_DLL.vcxproj`/filters and `tests/FluxCoreTests.vcxproj`/filters: expose new header in Visual Studio project views; no new compiled translation units or dependencies.
- `Flux_DLL/src/menu/MenuLayout.h`, `Injector_EXE/src/diagnostics/Console.h`: display v0.2.22.
- `README.md`: document the new shortcut and NumPad behavior.

## Preserved

- `MenuModel.cpp` (including its internal `Key::End` API action), the public FluxKey ABI, graphics hooks, loader and DLL startup, all menu visual layout code and styling, the Save/Load implementation, offsets, and all game research code. There is **no direct physical End/NumPad1 binding** in the integration runtime.

## Testing

- Portable C++20 core/game tests built with GCC `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -O0`: **66 passed, 0 failed**.
- Project structural audit passes XML/source/linkage/solution checks. Its pre-existing legacy baseline hash assertion on unchanged `Flux_DLL/src/input/KeyGate.h` fails; the full audit is **not** passing. Do not confuse this with a compilation error.
- ZIP integrity and source file hashes checked during packaging.
- **Not verified** on Windows/MSVC or in CS2: runtime shortcut behavior, Windows build, and the underlying cause of the original unsolicited shutdown. If an unexpected stop happens again, examine the integration log and Flux session log before changing code.

## User verification

From the new Downloads archive, extract to a fresh folder. Build `Flux_DLL.sln` and `Injector_EXE.sln` Debug x64. In a private offline `-insecure` DX11 session: open the menu with Insert, try NumPad 1 with Num Lock off, navigate with NumPad 8/2/4/6 with Num Lock on, and verify the menu stays present for at least 30 seconds without input. Ctrl+Shift+F12 is the intentional shutdown shortcut; observe the integration log entry. Do not test on VAC-protected or live multiplayer servers.
