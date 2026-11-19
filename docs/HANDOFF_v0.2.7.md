# Flux v0.2.7 — DLL confirmation diagnostics only

## Reported issue
After successfully detecting CS2, building the offset report, and waiting for the game window, the v0.2.6 launcher exits with: `flux.dll load not confirmed for the expected binary`.

## Change
`Injector_EXE/src/process/ModuleLoader.cpp` now logs the requested DLL path, the 32-bit exit value returned from the loader thread (not a reliable 64-bit module handle), the module-list presence check, observed loaded path and image size, hash-comparison result, and exported entry-point bounds. The single generic failure is split into distinct errors.

**No new injection attempts, fallback loaders, automatic retries, delay changes, or changes to the DLL, menu, graphics renderer, offsets, settings, or launcher flow.** The source cannot establish the reason for a failed DLL load by itself; this instrumentation aims to determine which confirmation step failed.

## Validation
- Portable/unit tests and source structure audit can be run in non-Windows CI. They do not execute the Windows DLL loader.
- Windows MSVC compilation and real CS2 runtime verification are still required.

## Test instructions
1. Preserve the functioning v0.2.4 backup and the v0.2.6 source.
2. Rebuild **Injector_EXE.sln** in Debug/x64; the DLL is unchanged.
3. In a private `-insecure` session run the updated launcher once. Do not retry if CS2 becomes unstable.
4. Inspect the latest `%LOCALAPPDATA%\Flux\logs\injector-*.log` for `DLL confirmation` and `LoadLibraryW thread returned` lines.
5. If the launcher exits, report the exact new message before any loader changes.

## Rollback
Restore the v0.2.4 binaries/source. This patch makes no configuration migration.
