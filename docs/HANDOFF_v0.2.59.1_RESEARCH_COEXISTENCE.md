# FLUX v0.2.59.1: Research + Injector coexistence hotfix

**Base:** v0.2.59 three-project candidate. **Scope:** target window focus on Scan & Probe, truthful Injector readiness status, DLL renderer startup watchdog. No change to ESP, Bunny Hop, in-game menu layout, rendering pipeline, offset profile, native Dumper or probe sample logic.

## Source-derived causes and limitations

1. The DX11 menu processes Insert only when `GetForegroundWindow() == request.window` (CS2). Clicking Scan & Probe focuses `FluxResearch.exe`, so the menu hotkey is intentionally ignored while Research is foreground. This is not proof the apps are incompatible. The new GUI attempts a one-time `SetForegroundWindow()` on the unique observed CS2 window immediately after the user clicks Scan & Probe. If Windows declines, it logs the Alt+Tab instructions. It never captures global keys, repeatedly forces focus or changes CS2 input semantics.
2. Injector previously displayed `FLUX loaded. Awaiting menu frame...` after a fixed 12-second wait even if the DLL had correctly attached to the DX11 renderer. The message is now `FLUX ready. Press Insert in CS2.` if renderer readiness was confirmed. The injector still checks failure/stopped/bootstrap events and never reinjects repeatedly.
3. The DLL previously stopped after 30 seconds without a **drawn overlay frame**. A fully initialized renderer with Box OFF and a hidden menu legitimately draws zero frames. The startup watchdog now checks **first DX11 renderer readiness** instead. The 30-second limit still applies when no renderer is discovered. The overlay frame is still only signalled when something actually renders; no fake success events.

## Owner Windows test

Rebuild entire `FLUX.sln` (Debug x64) in a new folder, start Injector before private `-insecure` CS2, then open Research and click Scan & Probe. It should return focus to CS2 once; if Windows prevents focus transfer, Alt+Tab back. Press Insert **after** CS2 has focus (release/repress if held). Toggle Box and test movement/Bunny Hop while Research continues sampling, then Alt+Tab to Research and click Stop. Confirm report flush, current gameplay and DX11 smoothness. Test menu opening when Box starts OFF and the menu stays hidden for >30 seconds.

If Insert still fails in CS2, send the runtime log under `%LOCALAPPDATA%\Flux\logs\integration-<cs2pid>.log`, Injector log under the build's `logs/` directory, and Research console output. This branch is not owner-verified until the actual Windows run passes.

Rollback: previous v0.2.59 source/commit remains intact; live verified v0.2.58 remains untouched.
