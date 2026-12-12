# Return to FLUX

Current authoritative handoff:

`docs/HANDOFF_2026-12-12_PRODUCTION.md`

Exact owner-tested recovery branch:

`checkpoint/2026-12-12-clean-production-tested`

Exact tested source commit:

`d362f666ede30210fd55111e8174529a3551652a`

The production solution is now two projects: `Flux_DLL` and `Injector`.
The native C++20 dumper lives separately in `c4retro/Cs2Dumper`.

Treat this historical repository as recovery/history after the fresh production repository is created. Preserve the private-LAN-only scope and exact-build/module-fingerprint validation.
