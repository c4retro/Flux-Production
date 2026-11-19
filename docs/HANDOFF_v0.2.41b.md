# FLUX v0.2.41b — Dark scrollbar initial-paint hotfix

**Baseline:** v0.2.41a. **Scope:** launcher scrollbars only, no GUI redesign.

## Observed symptom

Windows 11 screenshot shows the stock bright white EDIT-control vertical and horizontal scrollbars until clicked. v0.2.41a draws custom dark scrollbar sibling windows over the EDIT nonclient scrollbar strips, but the native EDIT scrollbar may repaint over those windows during initialization. Clicking a custom scrollbar forces its dark redraw.

## Change

- Added a deferred restack-and-paint message (`WM_APP + 3`) and `presentDarkScrollbars()` for the existing dark scrollbars. The handler returns them to the top of the sibling z-order and repaints them immediately.
- Requested a late repaint after opening the console (`WM_CREATE`, `WM_SHOWWINDOW`), console resize/theme updates, and native EDIT `WM_NCPAINT`, `WM_STYLECHANGED`, `WM_THEMECHANGED`, or `WM_WINDOWPOSCHANGED` events. This is deferred until the native edit drawing is complete.
- Kept all positions, window sizes, controls, icons, colors, existing scrollbar event forwarding and engine code unchanged. Visible version now v0.2.41b.

## Verification boundaries

Regression tests performed on portable code only. No Windows compiler or Win32 UI runtime is available here. Confirm on Windows 11: bars dark immediately upon opening, while scrolling, and after console resize/theme changes; mouse wheel, thumb drag, and track clicks still work. If white persists, capture the screen before interacting with the bars.
