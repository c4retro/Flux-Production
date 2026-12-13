# Flux Injector

`FluxInjector.exe` is the production Windows loader for `flux.dll`.

It waits for a valid visible `cs2.exe` session and the required runtime conditions, then performs the established load workflow. The production solution contains no `FLUX_Research` project and no embedded offset dumper.

Build-specific offset/profile generation belongs to the separate `c4retro/Cs2Dumper` repository. FLUX then consumes the generated profile and preserves exact-build/module-fingerprint compatibility checks.

The current Injector baseline is part of the owner-tested December 12, 2026 production checkpoint.

Project scope remains private, non-VAC LAN/practice testing only.


## Injector UI baseline

The Injector shell now uses the restrained FLUX Lab visual language while preserving the existing loader backend.

Locked UI behavior:

- fixed 398 x 383 client size
- borderless matte-dark shell
- custom minimize and close controls only
- no resize or maximize control
- embedded FLUX logo resource; no loose runtime PNG dependency
- c4retro.com remains at the lower-right
- bottom status text is intentionally limited to exactly:
  - Waiting for CS2
  - Found CS2
  - Injecting
  - Ready!
- Waiting for CS2, Found CS2, and Injecting render in white
- Ready! renders in green
- verbose loader/readiness/failure details remain in injector logs instead of expanding the UI status text

The visual shell does not alter the injection/load workflow in `src/AutoInject.cpp`.
