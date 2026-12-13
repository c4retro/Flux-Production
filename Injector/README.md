# Flux Injector

`FluxInjector.exe` is the production Windows loader for `flux.dll`.

It waits for a valid visible `cs2.exe` session and the required runtime conditions, then performs the established load workflow. The production solution contains no `FLUX_Research` project and no embedded offset dumper.

Build-specific offset/profile generation belongs to the separate `c4retro/Cs2Dumper` repository. FLUX then consumes the generated profile and preserves exact-build/module-fingerprint compatibility checks.

The current Injector UI/lifecycle revision is a source candidate pending Windows runtime validation. The established injection/load sequence remains unchanged.

Project scope remains private, non-VAC LAN/practice testing only.




## Injector UI baseline

The approved Injector shell uses the native Windows frame rather than a custom
borderless title bar.

Locked presentation:

- fixed 398 x 383 client area
- native Windows caption and border
- native minimize and close controls
- no maximize control
- no resize frame
- dark Windows title bar requested through DWM
- dark FLUX client surface
- approved transparent center artwork embedded in `FluxInjector.exe` as resource 102 and drawn over the client
- syringe-only Injector mark; no shield in the main artwork
- syringe barrel contains alternating red/white binary digits
- syringe needle is silver/metallic
- FLUX wordmark uses a red X with red italic Injector beneath it
- small centered status text near the lower portion of the window
- c4retro.com at lower-right
- no decorative streaks or background effects

The visible status vocabulary is intentionally limited to exactly:

- Waiting for CS2
- Found CS2
- Injecting
- Ready!

The first three render in white. Ready! renders in green. Detailed loader and
readiness messages remain in the injector logs.

The title-bar syringe icon is generated from the same visual motif at runtime.

Lifecycle behavior:

- the Injector tracks the selected CS2 process for that session
- when that tracked CS2 process exits, the Injector window closes cleanly
- manually closing the Injector only signals its own shutdown event
- Injector shutdown never calls `FluxStopV2` and does not unload FLUX from CS2
- the Injector does not re-arm and attempt a second injection after that CS2 session ends

The load/injection body in `Injector/src/AutoInject.cpp` is unchanged. The only
`AutoInject.cpp` change in this revision is the post-attempt lifecycle result used
to distinguish Injector shutdown from tracked-CS2 process exit.
