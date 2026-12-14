# FLUX Production

Private Windows C++20 / Visual Studio 2026 project for controlled Counter-Strike 2 offline/private-LAN testing.

## Authoritative source

Repository: `c4retro/Flux-Production`

The default branch `main` is the authoritative current source after the December 13 source-hygiene cleanup.

The frozen owner-tested runtime checkpoint is:

`checkpoint/2026-12-13-skittles-tuned-tested`

Exact owner-tested runtime source commit:

`8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`

That test cycle verified the current Injector, FLUX runtime, native Cs2Dumper/profile pipeline, ESP, Bunny Hop, and Skittles. Skittles may take roughly a second to settle and can cause a very small temporary FPS dip while its one-time material pass applies; sustained performance then returns to normal.

For the full current recovery record, read:

`docs/HANDOFF_2026-12-13_ROCK_SOLID.md`

## Build

Open only:

`FLUX.sln`

Build with:

- Visual Studio 2026
- C++20
- x64
- `Debug | x64` or `Release | x64`

The production solution contains exactly two projects:

1. `Flux_DLL` -> `flux.dll`
2. `Injector` -> `FluxInjector.exe`

No nested solution, retired launcher, retired `Injector_EXE`, `StandaloneTest`, or `FLUX_Research` project is part of current production source.

## Offset pipeline

Current build-specific data is generated only by the separate native repository:

`c4retro/Cs2Dumper`

Protected pipeline:

```text
Cs2Dumper
  -> output\offsets.json
  -> output\flux\offsets.json
  -> FLUX offsets.json
  -> exact Steam build + module fingerprint validation
  -> runtime
```

The tracked profile in this cleaned source was replaced with the exact profile used in the successful December 13 test: source build `14201`, Steam build `27215354`.

Do not reintroduce an embedded dumper, historical offset snapshot, hidden fallback, or manual competing current-offset source.

## Source packaging

The authoritative source workflow is:

`.github/workflows/package-source.yml`

It packages the exact checked-out commit with `git archive`, runs project/repository/UI-lock audits first, and writes `SOURCE_PROVENANCE.txt` into the package. It does not hard-pin an older source commit.

## Branch policy

Use only these as authoritative source references:

- `main` for current cleaned production source
- `checkpoint/2026-12-13-skittles-tuned-tested` for the frozen owner-tested runtime source
- any later checkpoint explicitly promoted in the project notebook/handoff

Older feature, test, style, and package branches are historical development branches. Do not use them as download/build sources merely because they still exist on GitHub.

## Scope

FLUX is intended only for private, non-VAC offline/LAN/practice sessions with the owner's small consenting group.

Do not add anti-cheat bypass, evasion, concealment, anti-detection, or public-matchmaking support. Preserve compatibility guards and fail-closed behavior.

## Recovery order

If context is lost:

1. read `docs/PROJECT_STATE.json`
2. read `docs/OPERATING_PROTOCOL.md`
3. read `RETURN_TO_CHATGPT.md`
4. read `docs/HANDOFF_2026-12-13_ROCK_SOLID.md`
5. read `docs/PROJECT_NOTEBOOK.md`
6. compare against `checkpoint/2026-12-13-skittles-tuned-tested`

Run `python3 tools/verify_project_state.py` before treating a recovered working tree as authoritative.

The old `c4retro/Flux` repository and deleted historical files remain available through Git history for archaeology only. They are not current production source.
