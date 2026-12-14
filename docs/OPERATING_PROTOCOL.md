# FLUX operating protocol

This document preserves **how to reason about FLUX changes**, not merely what
files exist.

Read it together with `docs/PROJECT_STATE.json`.

## 1. Authority and evidence

The frozen owner-tested checkpoint is the regression reference:

- branch: `checkpoint/2026-12-13-skittles-tuned-tested`
- commit: `8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`

Never move, rewrite, or silently redefine that checkpoint.

Use this evidence ladder and never collapse adjacent states:

1. **discovered/captured** — observed on an exact build
2. **candidate** — plausible address/layout/function, semantics not proved
3. **promotion-ready** — relationship is clear enough for a deliberate feature dependency
4. **CI/build validated** — source/tests/toolchain passed
5. **owner runtime validated** — intended behavior was observed in the private/offline runtime
6. **frozen checkpoint** — exact owner-tested source retained unchanged

A CI PASS cannot be described as a runtime PASS.

## 2. Protected data flow

The current build-specific data path is protected:

```text
Cs2Dumper
  -> native discovery
  -> strict FLUX profile builder
  -> output\flux\offsets.json
  -> copy to FLUX offsets.json
  -> exact Steam build/module fingerprint validation
  -> runtime
```

Broader research lives beside that flow:

```text
output\flux\feature_foundation.json
output\snapshot\
```

Those artifacts are candidate/research material and are **never** hidden
runtime fallback sources.

## 3. Failure diagnosis order

Before replacing a failed mechanism, classify the failure:

1. Dumper discovery
2. export/profile generation
3. profile contract/parser
4. exact-build/fingerprint compatibility
5. address resolution
6. calling convention / ABI
7. semantic target
8. runtime behavior

The No Smoke work is the canonical example:

- v1 fixed command path: runtime failed, removed
- v2 `RenderSmokes`: correct general subsystem but wrong semantic hide gate, runtime failed, removed
- v3 scene-object gate: current candidate, pending owner runtime validation
- an intermediate profile-parser failure was diagnosed separately and fixed without blaming ESP or No Smoke semantics

Do not pile a second mechanism on top of a failed first mechanism merely to
make a checkbox appear active.

## 4. Preserve unaffected working behavior

When one feature fails:

- isolate that feature
- do not redesign unrelated working features
- do not move the frozen checkpoint
- keep established frame-pacing behavior
- keep the generated-profile contract fail-closed
- regression-test the owner-tested baseline

## 5. Candidate promotion rules

A new runtime dependency must have:

- an explicit feature consumer
- provenance from the current Dumper/profile flow
- exact module/build binding where applicable
- a documented semantic hypothesis
- fail-closed runtime behavior
- tests for the data contract
- owner runtime validation before being called working

Prefer independent cross-checks for uncertain relationships.

Examples already preserved by the Dumper foundation include:

- derived weapon VData pointer candidate versus direct VData accessor
- schema inheritance versus animation-controller fields
- trace manager plus trace function candidates
- event-manager consensus plus event listener/deserialize candidates

## 6. Source and branch discipline

- Build production from root `FLUX.sln` only.
- Production contains exactly `Flux_DLL` and `Injector`.
- Historical/retired trees are archaeology, not alternate production source.
- Moving candidate branches use `git HEAD` plus package provenance; do not put stale candidate commit hashes into generic build instructions.
- Frozen checkpoints and documented milestone commits may use exact hashes.
- Packaging must use the exact triggering commit via `git archive HEAD`.

## 7. What to spend high-capability reasoning on

Prioritize:

- reverse-engineering/discovery infrastructure
- ABI/semantic validation
- build/profile compatibility boundaries
- provenance/recovery systems
- regression isolation
- feature dependency architecture

Defer ordinary UI/layout/polish work when it competes with those tasks.

## 8. Scope boundary

FLUX remains private offline/LAN research/play with consenting participants.

Do not add anti-cheat bypass, evasion, concealment, anti-detection, or
public-matchmaking support.

## Non-blocking recovery rule

Recovery/provenance verification is **advisory only**. It may warn about drift, but it must never block the owner's normal local build, source packaging, or runtime. Optional strict diagnostics may exist for manual use only and must not be wired into the normal workflow without explicit owner approval.
