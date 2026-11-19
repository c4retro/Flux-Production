# FLUX v0.2.42 | Diagnostic module readiness and candidate profile refresh

## Scope and source

Baseline: v0.2.41b; **launcher source, layout, icon, UI and DLL untouched**.

Only existing Injector Diagnosis readiness, its banner, and candidate-offset data changed.
The probe implementation and strict **26598758 + client.dll SHA256 guard** remain untouched and WILL reject build 26748068. Do not disable or modify this guard without separate build-matched proof.

## Diagnosing partial module snapshots

Earlier report `cs2-15420.json` for Steam build 26748068 observed `engine2.dll` and `rendersystemdx11.dll`, but not `client.dll`. The old Diagnosis called inspectInstalledGame immediately after finding the window, which may precede loading `client.dll`. This is a plausible timing cause, **not proven** until the next real test.

For `--diagnose-cs2` only, v0.2.42 now retries read-only module inspection for up to 30 seconds. Readiness requires both `client.dll` and `engine2.dll` present with nonzero base/image size and valid SHA256 hashes, plus an observed Steam build ID. The console and JSON record module SHA256, attempts, elapsed time, and a readiness outcome. If readiness still fails, Diagnosis saves a partial report and exits code 3 rather than implying completion. Cancel remains responsive. Ordinary Launch is not delayed by this change.

## Candidate profile

The 65-entry research inventory was compared with user-uploaded files: 19 values changed, 44 unchanged, 2 absent. Changed values:

| Definition | Previous | User-uploaded candidate |
|---|---|---|
| `dwLocalPlayerController` | `0x252b0c8` | `0x252ed78` |
| `dwLocalPlayerPawn` | `0x2553d38` | `0x2557538` |
| `dwEntityList` | `0x2709010` | `0x270c680` |
| `dwGameEntitySystem` | `0x2709010` | `0x270c680` |
| `dwViewAngles` | `0x256a4b8` | `0x256d668` |
| `dwViewMatrix` | `0x2559640` | `0x255ce50` |
| `dwViewRender` | `0x255a008` | `0x255d818` |
| `dwBuildNumber` | `0x6b2d18` | `0x6b2d1c` |
| `dwCSGOInput` | `0x2569e30` | `0x256cfe0` |
| `dwGameRules` | `0x1bac588` | `0x1bae5f0` |
| `dwGlobalVars` | `0x2221ab8` | `0x2223ad0` |
| `dwGlowManager` | `0x2550500` | `0x2553b90` |
| `dwPlantedC4` | `0x24b9b90` | `0x24bd9e8` |
| `dwPrediction` | `0x2553c40` | `0x2557440` |
| `dwSensitivity` | `0x2551038` | `0x25546c8` |
| `dwWeaponC4` | `0x24b83b0` | `0x24bb680` |
| `dwNetworkGameClient` | `0x9afb30` | `0x9afb90` |
| `dwWindowHeight` | `0x9b4294` | `0x9b42ec` |
| `dwWindowWidth` | `0x9b4290` | `0x9b42e8` |

Retained unchanged class fields and globals. `CModelState.bone_array` and `Navigation.navmesh` remain explicitly missing. Profile target build is 26748068 as observed in user's diagnosis. Its module fingerprints remain **unset**; the profile is **UNBOUND**, not VERIFIED. No offset receives semantic verification from matching a published dump.

Research copies and the previous profile are in `docs/research/`. SHA256 of source files:
- Uploaded global offsets: `2dd848c7b928afc98154967413e18802e55f5bd45427523fe39a51734adb620f`
- Uploaded class data: `a78f659ea1b336b05802141328905e6a223f8affe75327de35eb8d73d513fd2c`
- Updated working research profile: `e61d38fe456e69bb468cad5aab7b062f340e287d4c4690dc81a0a0270e0eaa50`

## Test and next actions

1. Rebuild `Flux_Launcher_GUI/Flux_Launcher_GUI.sln` in Debug x64. Injector_EXE is built as a project dependency. Recheck the generated `bin/x64/Debug/offsets.json` has profile ID `a2x-user-upload-20261118-build26748068-unbound`.
2. Start CS2 private `-insecure` practice session, open Console and click **Diagnosis**. Inspect `diagnostic_module_readiness.status` and `modules[]` in the saved `reports/cs2-<PID>.json`.
3. If ready, obtain the observed client.dll SHA256 and engine2.dll SHA256 from the report. Do **not** simply paste those fingerprints into the profile and call offsets verified; independently check build correspondence and in-game semantics.
4. **Do not run Probe yet.** The old build guard intentionally rejects the newly installed game. This release does not weaken it, enable gameplay features, or change any injected behavior.

Portable tests are not a substitute for Windows build or live runtime checks.
