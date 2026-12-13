# Flux Injector

`FluxInjector.exe` is the production Windows loader for `flux.dll`.

It waits for a valid visible `cs2.exe` session and the required runtime conditions, then performs the established load workflow. The production solution contains no `FLUX_Research` project and no embedded offset dumper.

Build-specific offset/profile generation belongs to the separate `c4retro/Cs2Dumper` repository. FLUX then consumes the generated profile and preserves exact-build/module-fingerprint compatibility checks.

The current Injector baseline is part of the owner-tested December 12, 2026 production checkpoint.

Project scope remains private, non-VAC LAN/practice testing only.
