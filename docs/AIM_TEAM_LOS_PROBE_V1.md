# Aim Team LOS Probe v1

Date: 2026-12-16

## Purpose

Prove a real teammate line-of-sight signal in Casual without changing production
AimAssist behavior.

This probe exists because owner runtime testing disproved the spotted-state path
for teammate visibility:

```text
visible teammate:
T=4 L=1 SPOTTED=0 MASK=00000000:00000000 BIT[L]=0 BIT[L-1]=0

same teammate behind wall:
T=4 L=1 SPOTTED=0 MASK=00000000:00000000 BIT[L]=0 BIT[L-1]=0
```

Therefore TEAM targeting cannot safely use `m_bSpotted` or
`m_bSpottedByMask`.

## Matching Dumper profile

Repository:

`c4retro/Cs2Dumper`

Branch:

`feature/aim-team-los-profile-v1`

Exact profile commit:

`7e2da17791da214e7abe645542a0a20a1fa5d1a2`

Strict profile size:

`87 entries`

New strict LOS dependencies:

- `Research.TraceShape`
- `Research.InitTraceEntitiesOnly`
- `Research.pGameTraceManager`

Dumper validation:

- strict profile exporter: PASS;
- Windows Release x64: PASS;
- exact-source package: PASS.

No live function RVA is hardcoded in FLUX. All three addresses must come from the
generated exact-build profile.

## FLUX probe behavior

Hotkey:

`F9`

F7 and F8 remain unchanged.

F9:

- toggles the teammate LOS diagnostic overlay;
- locks one living same-team player nearest the crosshair;
- keeps that exact teammate locked through occlusion;
- performs a bounded in-process Source 2 trace at 125 ms cadence;
- reports target slot, hit classification, trace fraction and LOS result;
- never feeds AimAssist;
- never changes view angles;
- never changes target selection;
- never changes enemy visibility enforcement.

Expected display shape:

```text
TEAM LOS / T=4 HIT=TARGET FRAC=0.873 LOS=1
```

or:

```text
TEAM LOS / T=4 HIT=OTHER FRAC=0.312 LOS=0
```

Visibility interpretation for the probe:

- `LOS=1` if the trace directly hits the locked teammate;
- `LOS=1` if the trace reaches effectively full fraction;
- otherwise `LOS=0`.

## Safety / failure behavior

The probe is exact-build only.

It rejects if:

- the generated 87-entry profile is missing;
- any LOS dependency is missing;
- the installed build/module fingerprint differs;
- any generated RVA falls outside `client.dll`;
- the trace manager pointer is unavailable;
- the trace ABI produces an invalid fraction;
- the guarded engine call faults.

The engine call is isolated behind Windows SEH. A rejected trace must not become a
production TEAM visibility decision.

## Owner runtime proof required

In Casual:

1. Run the matching 87-entry Dumper and replace FLUX `offsets.json`.
2. Launch the probe build.
3. Press F9.
4. Aim near one teammate until `T=<slot>` stabilizes.
5. Capture the F9 line while the teammate is clearly visible.
6. Keep the same teammate locked and move them behind a solid wall.
7. Capture the F9 line again.

Promotion criteria:

- visible teammate consistently reports `LOS=1`;
- same teammate behind solid wall consistently reports `LOS=0`;
- no crashes or movement stall;
- F7 enemy visibility remains unchanged;
- F8 mode detection remains unchanged.

Only after owner proof may TEAM AimAssist consume this LOS path.


## Diagnostic status correction v2

Owner screenshots from the first runtime test exposed a diagnostic UI bug:

- the probe could reject during construction, for example because the installed
  `offsets.json` was not the generated 87-entry LOS profile;
- pressing F9 then called `resetForToggle()`;
- that reset replaced the real rejection reason with the generic
  `aim near one living teammate` prompt while leaving the probe rejected.

Result: the overlay could look idle even though no acquisition or trace attempt was
possible.

v2 preserves rejection reasons across F9 toggles. This change does not alter:

- teammate acquisition;
- trace ABI;
- LOS interpretation;
- AimAssist;
- enemy visibility;
- view-angle writes.

If v2 reports `requires generated 87-entry LOS profile`, regenerate/copy the matching
Dumper `output/flux/offsets.json` before further LOS testing.

## Owner-observed diagnostic display checkpoint — 2026-12-16

Tested source commit: `655803f1a34b3463e4ed2e859b05950cb3a77b53`.

GitHub Actions run: [49870872832](https://github.com/c4retro/Flux-Production/actions/runs/49870872832) — success (source integrity, portable core, Windows Release x64, packaging).

Evidence: two owner-provided screenshots at the CS2 main screen, showing FLUX v0.2.32 with its menu open and closed.

| Observation | Result |
| --- | --- |
| Diagnostic status visible with FLUX menu open | PASS |
| Diagnostic status remains visible with FLUX menu closed | PASS |
| Same explicit rejection message visible in both screenshots | PASS |
| Diagnostic initialization | REJECTED |
| F9 disable/toggle-off behavior | NOT VERIFIED |
| LOS behavior or target acquisition | NOT TESTED |

Exact observed message:

```text
TEAM LOS / strict trace dependencies unavailable
```

The screenshots establish the display correction only. They do not establish the cause of the dependency rejection, validate LOS behavior, or demonstrate a successful trace. No in-match or open-versus-obstructed test is recorded. Preserve the tested source commit as a diagnostic UI checkpoint, not a functional LOS milestone. The remaining initialization failure is unresolved.

This entry is documentation only; it does not change runtime code or promote the diagnostic to production.
