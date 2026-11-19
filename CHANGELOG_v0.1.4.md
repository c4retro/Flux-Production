# Flux v0.1.4 - Section Gaps + Save Status Dot

Built on the verified v0.1.3 held-key-repeat source, without changing the input system or game integration.

- Preserves precisely one blank menu row before ESP, Advanced and Misc.
- Preserves no blank row below category headers; all children remain indented.
- Adds a small 10px red/green dot aligned to the Save value column.
- Red if no profile has been successfully saved/loaded, or current settings differ from the last persisted settings.
- Green after successful Save, Load, or auto-load on startup; reverts to red when settings change.
- Navigation, visibility, and failed Load do not falsely affect the indicator.
- Existing JSON configuration schema and storage path remain unchanged.
- Menu header structure, load/save controls, and standalone-only limitation unchanged.

**Build on Windows:** Open `Flux_DLL/Flux_DLL.sln`, Rebuild Debug x64, and run the rebuilt test host or `injector.exe --test-host`. Both the DLL and host must be built from this version. Windows graphics runtime is not available in this environment.
