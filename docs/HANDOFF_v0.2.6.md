# Flux v0.2.6 - transient module snapshot failure fix

## User-observed failure

After `CS2 detected` and `Game window ready`, `injector.exe` exits with:
`module snapshot failed (Win32 24): The program issued a command but the command length is incorrect.`
CS2 remains running. This indicates that module enumeration failed during diagnostics; no evidence that the game or DLL crashed.

## Changes

- `src/game/WindowsGameContext.cpp`: new shared `snapshotGameModules(DWORD)` retries `CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32, pid)` **only** for Win32 `ERROR_BAD_LENGTH` (24), up to 30 attempts with 100 ms spacing (~2.9 seconds maximum delay). The returned handle stays RAII-managed. Permanent errors immediately propagate.
- `src/game/WindowsGameContext.h`: declares the helper.
- `Injector_EXE/src/process/ModuleLoader.cpp`: uses the same helper for later module checks, rather than treating a transient snapshot error as a fatal loading error.
- Launcher banner/title version updated from v0.2.5 to v0.2.6.
- No changes to `flux.dll`, DX11 hooks, menu appearance, offsets, JSON files, or launcher autostart behavior.

## Validation

- Portable unit tests and project structural audit run in container; see test results included below / handoff.
- Windows MSVC build, the Win32 retry behavior, and in-game execution are **not verified** here.

## Build and test on Windows

1. Keep your known-working v0.2.4 backup and v0.2.5 source.
2. Extract this v0.2.6 package to a fresh folder. Preserve your local `settings.json` and any verified custom `offsets.json`.
3. Rebuild **Injector_EXE.sln** (Debug|x64). The DLL project was not changed.
4. Before automatic loading, run `injector.exe --diagnose-cs2` with CS2 open in the intended private session. Check if module inspection reaches the offset report instead of Win32 24.
5. Launch normally in the known private `-insecure` setup and verify the menu, logs, and window stability.

If snapshots still fail after 30 attempts, the log now says so explicitly; do not repeatedly attempt DLL loading until the underlying condition is diagnosed.

## Rollback

Restore your previously verified build / source from backup. No settings or offset schema migrations are included.
