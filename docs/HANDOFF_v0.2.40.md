# FLUX v0.2.40 — Windows 11 launcher presentation and icon repair

Baseline: v0.2.39. **Target: Visual Studio 2026, Debug x64.**

## Scope
Only the existing Flux_Launcher_GUI presentation and icon resource were changed.
The original **398 × 436 launcher client**, **568 × 480 console client**, panel coordinates,
footer, button positions/sizes, and accepted logo artwork remain in place.
The injector executable, DLL, offset data, menu, console button-state policy,
probe/diagnosis commands, cancellation event, and report locations are unchanged.

## Windows 11 visual behavior
- DWM, not FLUX, paints native window chrome/title bars and their active/inactive states.
- `DWMWA_USE_IMMERSIVE_DARK_MODE` reflects Windows AppsUseLightTheme selection.
- `DWMWA_WINDOW_CORNER_PREFERENCE` requests regular Windows 11 rounded corners.
- Launcher and console client backgrounds use Windows 11-style light/dark neutral palettes instead of the fixed dated silver color.
- Win32 buttons are still functional native HWND controls with the existing click and keyboard behavior. Their client appearance is owner-drawn in a restrained Fluent-inspired style: rounded outlines, Windows 11 palette, disabled/hover/pressed/focus states, no layout changes. This does **not** bundle or claim to be WinUI 3.
- The black logo panel, thin red border, black console output, and red dividers remain unchanged.

## Icon
Reconstructed `Flux.ico` from the existing approved high-resolution FLUX artwork.
Its opaque square background is removed. The small icon omits the unreadable FLUX wordmark,
retaining the shield/syringe symbol. Alpha transparency and independent 16/20/24/32/40/48/64/128/256 pixel frames are present.
Both title-bar and large icons continue using resource ID 101.

## Build and validation
Open `Flux_Launcher_GUI/Flux_Launcher_GUI.sln`, select Debug x64, Rebuild Solution.
Run `bin/x64/Debug/FluxLauncher.exe` and visually check both light and dark Apps modes,
window focus changes, taskbar/title-bar icons, mutually exclusive Probe/Diagnosis,
main Console button while window is open, Copy/Clear, and Stop.

Portable tests: 86/86 core and 10/10 GUI button-state tests passed. Source provenance check passed.
Windows MSVC build and Windows 11 interactive runtime were not available here, so Windows UI rendering remains unverified until tested on a Windows 11 computer.

## Windows title-bar accent color
The OS decides whether active captions get a colored accent. Windows Settings >
Personalization > Colors > 'Show accent color on title bars and window borders'
controls that behavior. FLUX does not override the user's title-bar color.
