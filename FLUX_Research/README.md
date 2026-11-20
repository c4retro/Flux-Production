# FLUX Research - v0.2.59.2

A dedicated, read-only research application in the same Visual Studio solution as
`Injector` and `Flux_DLL`. It does not load the DLL or modify CS2 memory.

## One Scan & Probe action

Run `FluxResearch.exe` beside the compiled output in a private/offline `-insecure`
practice session. Click **Scan & Probe** and play normally; click **Stop** to
finalize the report. The Research app performs the version/fingerprint check,
unique signature matching, all supported Source 2 schema exports, full feature
coverage inventory (99 target dependencies / 13 groups), and bounded gameplay
observations. It reuses fingerprint-matched discovery output when possible.

The live sampler records player/entity ownership, team, health, life state,
movement/ground/duck state, eye/view angles, weapons, observer and bot-control
candidates, and projected geometry. Every ten seconds while it has a plausible
local scene/model-state pointer it also tests at most 49 pointer slots and two
candidate transform layouts for skeleton arrays. Bone candidates have unknown
index names and coordinate space and **are not usable aim targets** without
visual validation. Unreadable pointers and other unsupported layouts are
reported as missing rather than guessed.

Full Dumper output remains in `reports/auto-recovery/build-.../`. The single
`recovery.json` embeds signature/schema results, the expanded feature matrix,
all-schema coverage counts, and selected early/late live evidence, including
bone-search snapshots. Never paste these research values into the live DLL by
hand. New candidates are not automatically activated as gameplay offsets.

**No direct game writes, mouse movement, injection or anti-cheat bypassing.**
`Injector` remains the minimal automatic loader and `Flux_DLL` remains the
v0.2.59.1 gameplay baseline, derived from the live-tested v0.2.58 recovery.
