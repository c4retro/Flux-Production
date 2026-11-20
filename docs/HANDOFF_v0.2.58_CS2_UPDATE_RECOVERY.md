# FLUX v0.2.58 — CS2 build 26798866 recovery candidate

**Status: portable regression verified, Windows/MSVC and live feature recovery NOT YET VERIFIED.**

## Why this update exists

- On 2026-11-20, the user's FLUX v0.2.57.1 integrated Scan & Probe automatically captured build **26798866**, `client.dll` SHA-256 `07103341bc9e0ae2c596b2929075c5094cb397d7e370ea00986c720ed72414e1` and `engine2.dll` SHA-256 `edb6ab58c84727ce6f1ec0edbffd8155c16bebeb4ec641449a7eab5d83dfea0e`.
- Native scanner found 33/33 unique signatures. Across the 65 profile entries: **14 changed, 49 retained the same extracted values, and 2 remain missing**. The two missing entries are `CModelState.bone_array` and `Navigation.navmesh`.
- Continuous read-only gameplay capture recorded 1,014 samples, 989 plausible pawn/flags reads, 929 candidate target geometry readings, changes in movement/health/team and 27 airborne candidate samples. These support a controlled runtime *candidate* but do not validate every pointer or predict feature results.
- The updated schema confirms the original bot-control fields (`m_bControllingBot=0x920`, `m_bPawnIsAlive=0x934`, `m_hOriginalControllerOfCurrentPawn=0x950`) remain unchanged. Live gameplay correctness of bot takeover after this update still requires a test.

## Scope of this source patch

1. Refresh `offsets.json` for the installed build and exact observed `client.dll` / `engine2.dll` hashes, with updated global RVAs and preserved schema fields. **All populated values remain `unverified` research candidates.** No fake bone-array pointer or claimed semantic verification.
2. Update the one-build `ProbeBuildGate.h` to match the user-observed fingerprint. The ESP runtime's original build guard and pointer/range checks remain unchanged.
3. Update Bunny Hop's `dwLocalPlayerPawn`, `dwLocalPlayerController` and `dwEntityList` candidates and **use the same fingerprint guard as ESP**, removing duplicate hardcoded fingerprints. Original Space-only state machine and input emission are unchanged.
4. Preserve the approved two-project solution, GUI layout, DX11 renderer, ESP drawing and bot takeover logic. The only visible text change is the launcher and diagnostic-console version label `v0.2.58`.
5. Keep the combined **Scan & Probe** workflow producing `recovery.json` and sampling until **Stop**, even when the freshly installed profile already matches the CS2 build (previously a matching profile selected a separate legacy probe path).

## Build and test locally

1. Preserve known-working tag `v0.2.48-bhop-working`, proven gameplay branch `fix/v0.2.52-bot-pawn-ownership` (old game build), and `fix/v0.2.57.1-msvc-constexpr` (prior capture baseline).
2. Extract this complete source ZIP into a **new** directory. Open `FLUX.sln` in Visual Studio 2026, select `Debug | x64`, then **Rebuild Solution**. Confirm `FluxLauncher.exe`, `flux.dll`, and updated `offsets.json` land in `bin/x64/Debug/`. Do not mix old compiled DLLs or profiles with the new release.
3. Start CS2 **private/offline `-insecure` practice**, click **Launch**. Confirm menu appears with Insert, check **Box** for live team/enemy filters. Also test a respawn and bot takeover. If ESP shows a diagnostic label, capture the label, not just an empty screen.
4. With Box disabled if necessary, test Bunny Hop by enabling it and holding **Space** while moving/jumping. Check the normal FLUX runtime log for `Bunny Hop waiting`, `Space release/press sent`, `airborne after Space pulse`, or missed responses.
5. Independently select **Scan & Probe** on the launcher in another run, join gameplay, move/jump/respawn and click **Stop**. The build-specific `reports/auto-recovery/.../recovery.json` should be refreshed with new samples even on a matching build.
6. If a feature fails or CS2 becomes unstable, stop FLUX and revert to the prior version. No profile is automatically promoted to verified. The existing launcher/game source on the old Git branches is untouched.

**Do not use in protected/public matches.** New CS2 updates will fail the version/fingerprint guard again. This is a controlled compatibility candidate, *not* the future general self-healing engine. Actual bone mapping, target automation and aimbot remain unimplemented.

## Verification boundaries

Portable C++ tests, Python source invariants, project audits and GitHub UI-lock CI check source-level behavior but cannot substitute for compiling with Windows/MSVC or exercising DX11, real gameplay, ESP and Bunny Hop. The attached user's raw captured JSONL data and machine-specific addresses are **not committed** to GitHub.
