# FLUX v0.2.39: Windows 11 native styling / window icon hotfix

Base: v0.2.38a. **No changes to GUI geometry, custom client painting, launcher/probe logic, or DLL.**

## Exactly what changed

- Added `resources/FluxLauncher.manifest` using Common Controls v6 and Windows 10/11 compatibility declaration. The existing Win32 `BUTTON` controls receive the OS visual style instead of falling back to classic controls.
- Added the manifest to Visual Studio's `ManifestTool.AdditionalManifestFiles` so MSVC merges it with the generated application manifest. Do not also add an RT_MANIFEST declaration to Flux.rc; that would risk duplicate embedded manifests.
- Load independent small and large versions of the existing, unchanged, multi-size shield/syringe icon via `LoadImageW(... SM_CXSMICON / SM_CXICON ...)`, and assign them to `WNDCLASSEXW::hIconSm` and `hIcon`. Both main and console classes inherit the icons.
- Updated only launcher diagnostic version text to v0.2.39.

## Windows title bar behavior

Windows/DWM paints the title bars, caption buttons, borders and native active/inactive states. The app makes no title-bar color requests and does not handle `WM_NCACTIVATE` or `WM_NCPAINT`. Windows 11 accent-colored title bars are a user setting (Settings > Personalization > Colors > Show accent color on title bars and window borders). Windows 11 default themes do not promise blue active captions.

## Constraints and verification

- Launcher dimensions, positions, colors of the client art and console, fonts, button labels/layout, icon art files, and action behavior were not modified.
- XML parsed, source diff checked, portable tests and console state tests should pass.
- Building on Windows 11 with Visual Studio 2026 / `Debug | x64` and checking icon/title bar appearance remains required; this Linux environment lacks the MSVC Windows SDK runtime.
- If Explorer still shows the old icon despite a rebuilt exe, Windows icon caching may explain the mismatch; verify title bar icon and taskbar after rebuild.
