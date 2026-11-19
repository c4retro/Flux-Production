# FLUX v0.2.41 — Button Style Parity + Dark Console Scrollbars

**Baseline:** v0.2.40 Windows 11 GUI and icon repair. **Target:** VS 2026, Debug x64.

## Strictly limited scope

- Changed **only the two launcher button creation styles**, from `BS_PUSHBUTTON` to `BS_OWNERDRAW`. The Launch and Console buttons now call exactly the same existing `drawWindows11Button` renderer as Probe / Diagnosis / Stop / Clear / Copy. Their x/y coordinates, widths, heights, text, actions and disabled states remain unchanged.
- The standard multiline Win32 EDIT control's native bright scrollbar strips are covered with dark, slim scrollbars that live **in the same existing scrollbar rectangles**, with a matching black/charcoal track and neutral grey hoverable thumb. This is needed because native EDIT scrollbars don't reliably inherit dark styles in Win32. The original EDIT remains the sole text and scrolling engine, and the new visible strips route paging, dragging and mouse-wheel movement back to it. Keyboard scrolling and auto-scrolling remain handled by EDIT.
- This console remains black regardless of the Windows system app theme, so its scrollbar strips remain dark as well.
- Updated only the visible console version label to v0.2.41.

**Not changed:** main/console client sizes (398x436 / 568x480), layout, panel positions, artwork and icon, existing colors outside the scrollbar pixels, fonts, title bars, buttons in console, the button-state policy, engine, probe, DLL, offsets, ESP, diagnostic report locations, and build configuration.

## Build verification

- Portable core tests: 86/86 passed.
- Console button-state tests: 10/10 passed.
- Offset data/source provenance tests: PASS; no offsets changed.
- Source audit: main.cpp + this document and minor launcher README version note only; no project or engine changes.
- Windows MSVC build and Windows 11 visual/interaction behavior: **not run** in this non-Windows environment. The Windows cross-build helper also cannot execute here because its preconfigured cross-compiler binary is absent.

## Test checklist on Windows 11

1. Open `Flux_Launcher_GUI/Flux_Launcher_GUI.sln`, select Debug x64, then **Rebuild Solution**.
2. Confirm Launch and Console buttons have the same rounded appearance, hover, focus and disabled styles as the five buttons in the Console window. Their location and size must be unchanged.
3. Open Console. Confirm horizontal and vertical scrollbar tracks and thumbs are dark against black output in Windows 11 light and dark app settings.
4. Run Diagnosis to fill the output, scroll with wheel, drag the thumb and click the scrollbar track. Verify output still auto-scrolls on new messages.
5. Confirm mutual exclusivity: running Probe disables Diagnosis and Launch; while Console is open its launcher button is disabled; closing Console restores it.
6. If there are differences or MSVC errors, preserve the first actual compiler error and/or a screenshot for targeted repair.

This version does **not** claim visual verification or a successful Windows build until tested on Windows.
