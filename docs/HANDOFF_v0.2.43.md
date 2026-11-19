# FLUX v0.2.43 | Read-only Probe build fingerprint refresh

## Why

The user ran v0.2.42 Probe twice. It refused with exit code 3 because its legacy Steam build gate expected `26598758`, while the currently installed CS2 build is `26748068`. **No offsets were read** during either attempted run. v0.2.42 Diagnosis confirmed both `client.dll` and `engine2.dll` SHA-256 fingerprints after its module-readiness fix.

## Changes

- `src/game/ProbeBuildGate.h` (new): exact Steam build and TWO independently observed DLL fingerprints required, plus a tiny testable predicate.
- `Injector_EXE/src/ProbeCs2.cpp`: replace legacy expected-build/client fingerprint with the guarded current build; also require engine2 fingerprint, correct expected research-profile ID and build number before any offset reading. Session JSONL includes both fingerprints. All existing data reads, structural candidate assumptions, rejection diagnostics, cancellation, and report paths are unchanged.
- `Injector_EXE/src/diagnostics/Console.h`: update the injector's banner to v0.2.43.
- `tests/game_tests.cpp`: add a deterministic test that denies the old build, empty metadata, wrong client fingerprint, and wrong engine fingerprint.

No DLL, GUI, menu, resource, rendering, or offset-profile file was modified. Previous v0.2.42 archive remains the rollback baseline. The bundled offsets are **still unverified** and the research profile intentionally remains **UNBOUND**. A matching build and fingerprints is necessary to permit a read-only probe, not sufficient evidence that offsets are correct or that injection/gameplay features are safe to enable.

## Captured evidence from v0.2.42 Diagnosis

- Steam build: `26748068`
- `client.dll` SHA256: `39de4a6d1881ebf9726a43ffcb1e05ce12d007750053afc52eed5a97b7d21c7d`
- `engine2.dll` SHA256: `604e3d5420023826991c7c0ac575229b39e505912f7ae0d5ea5b82900970f79e`
- These fingerprints came from the user's latest console output, not an independently authenticated vendor build.

## Windows test (pending)

1. Extract as a new folder and build `Flux_Launcher_GUI.sln` in Debug x64; launcher appearance must be identical to v0.2.42.
2. Open a private `-insecure` CS2 session and use Diagnosis to confirm the observed build and hashes again.
3. Click Probe only if the build and both fingerprints match. It should log the exact-baseline research gate passing and generate `reports/probe-*.jsonl`; mismatches must exit code 3 without reads.
4. Upload the resulting JSONL. This is where we can actually study the controller/pawn/entity-list relationships. Do not infer offset verification from the guard passing.

Portable compilation/tests and ZIP integrity do not substitute for Windows MSVC compilation or live CS2 checks.
