# FLUX v0.2.56 - one-click CS2 update research

## What changed

The single FLUX launcher executable now embeds the **existing native C++20 CS2 Dumper** and automatically runs it when **Probe** or **Diagnosis** finds that the installed CS2 Steam build/module fingerprint is incompatible with the existing `offsets.json`. No separate Dumper project, manual copy, command file, or external executable is required.

The root Visual Studio 2026 solution still contains **exactly two projects**: `Flux_DLL` and `Flux_Launcher_GUI` (the embedded backend remains a hidden second instance of `FluxLauncher.exe`). No changes were made to the ESP renderer, Bunny Hop gameplay code, DX11, menu layout, or existing offset values.

### Single-click workflow after a CS2 update

1. Unzip the full **v0.2.56** source into a **new** directory (keep the previously tested gameplay and v0.2.55 folders).
2. Build `FLUX.sln` in Visual Studio 2026 **Debug | x64** using **Rebuild Solution**.
3. Launch CS2 in a private/offline `-insecure` practice session.
4. Run `FluxLauncher.exe`, open **Console**, click **Probe** (or **Diagnosis**).
5. When the old profile is stale, the launcher automatically snapshots current `client.dll`/`engine2.dll` SHA-256, uses the embedded read-only native pattern scanner to find new global offset candidates, samples Source 2 SchemaSystem fields, enumerates candidate interfaces/buttons, computes old-vs-new comparisons, and runs six 500ms-spaced **read-only** provisional pawn/movement/view/target/skeleton research samples when candidate addresses are available.
6. A single self-contained file is written under `bin/x64/Debug/reports/auto-recovery/build-<Steam build>-<client hash>-<engine hash>/recovery.json`. **Upload only `recovery.json` to ChatGPT.** It embeds the native offsets and schemas, signature failures, module inventory, candidate comparisons, feature research coverage and last live candidate samples. Auxiliary raw `.json` / `.jsonl` outputs remain alongside it for further investigation.

The first full scan is cached by build and two complete module SHA-256 fingerprints, not by build number alone. Another Probe/Diagnosis on the same exact game binaries reuses signature/schema discovery and takes a fresh short read-only sample. A different game build or DLL hash uses a new folder and new discovery.

## Research features included

| Field of research | Evidence in `recovery.json` |
| --- | --- |
| CS2 update fingerprint | Steam build, `client.dll` and `engine2.dll` SHA-256 |
| Global offsets | New unique signature candidates and explicit failures for missing/ambiguous signatures |
| Schema | Best-effort live class field offsets; names and candidate layouts |
| ESP | Local pawn/controller, entity list, view matrix, team/health, scene and position candidates |
| Bunny Hop | Candidate `m_fFlags` ground bit 0, movement services, forward move and velocity |
| Aimbot research | Read-only view angles, enemy-candidate angular distance / 5° diagnostic FOV; never controls aim |
| Skeleton/bones | Scene model state readability and **only if discovered** bounded transform hypotheses (24 max, stride 0x20 and translation +0x10). No verified bone array pointer or bone index mapping assumed |
| Bot takeover | Local controller, pawn handle and direct pawn identity candidates, without carrying old-build-only bot field offsets into the new profile |

The new candidates are always labeled **UNVERIFIED**. When a candidate doesn't exist or its signature/schema scan fails, the report shows `null`, a missing status, or an explicit reason; it will not invent an offset. Any geometric target based on `pawn_origin + 72` is explicitly **not** a bone.

## Security / preservation

- Auto-discovery uses `PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ` only, does not invoke `SendInput`, does not modify CS2 memory, and does not bypass anti-cheat.
- Existing `offsets.json` remains **untouched**, and gameplay features do not automatically begin using candidates. The old build guard is not weakened. **This version collects recovery evidence; it does not yet repair runtime ESP/Bunny Hop or activate an aimbot.** A separate version-specific validation and runtime compatibility patch is still required.
- Probe returns **exit code 0 when a nonempty native candidate set was collected** and `4` when recovery did not extract usable global offsets; neither means gameplay compatibility was established. Diagnosis continues writing the normal diagnostic JSON.
- No Windows/MSVC compilation or game integration test was possible in the Linux packaging environment. Use source and portability/structural checks as preflight evidence only.

## Provenance and testing

The embedded native Dumper source is vendored from the user's separate private `c4retro/Cs2Dumper` repository, matching its previously archived v0.1.1 source; only minimal cooperative cancellation checks were added. Original upstream a2x MIT-license attribution is included in `Flux_Launcher_GUI/src/backend/dumper/LICENSE-UPSTREAM-a2x.txt`. Keep that license when distributing derivative source.

Preserved baseline: `research/v0.2.55-update-aware-expanded-probe` at `e89d11dd24f48f0362138f1328a098eed2d09c28`. Last owner-confirmed in-game gameplay checkpoint was the earlier v0.2.52 on Steam build 26772654. This v0.2.56 branch is an experimental Windows-build and live-OS test candidate.

Validate the current build with `python tests/audit_projects.py`, `python tools/check_ui_lock.py`, `python tests/test_auto_recovery_v0_2_56.py`, `python tests/test_probe_v0_2_55.py`, and `python tests/run_console_controls.py`. The 97 portable core tests and 9+ native Dumper pattern/JSON checks are also expected to pass, but **none replaces the owner's Windows build.**
