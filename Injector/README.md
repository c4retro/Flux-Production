# Flux Injector

`FluxInjector.exe` is the production Windows loader for `flux.dll`.

It waits for a valid visible `cs2.exe` session and the required runtime conditions, then performs the established load workflow. The production solution contains no `FLUX_Research` project and no embedded offset dumper.

Build-specific offset/profile generation belongs to the separate `c4retro/Cs2Dumper` repository. FLUX then consumes the generated profile and preserves exact-build/module-fingerprint compatibility checks.

The current Injector baseline is part of the owner-tested December 12, 2026 production checkpoint.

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
- transparent center artwork drawn directly over the client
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

This UI work does not change the injection/load workflow in
\`Injector/src/AutoInject.cpp\`.
