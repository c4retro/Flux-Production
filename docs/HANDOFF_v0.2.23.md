# FLUX v0.2.23 | Menu Input + UI Control Test

**Based on:** v0.2.22_NUMPAD_SAFE_SHUTDOWN_SOURCE.zip. Existing DLL, injector, DX11 renderer, research/probe code and Save/Load architecture retained.

## User-requested changes

1. **Save Profile Backspace hold:** Backspace now repeats after 320 ms, then every 60 ms at most once per game-frame input poll. Initial press is immediate. Focus-primed keys cannot repeat until released. Normal typing, Save/Load, Insert, and shutdown shortcut remain edge-triggered.
2. **Theme wraps:** Right from CYAN (6) cycles to WHITE (0); Left from WHITE cycles to CYAN. The other numeric settings keep their bounds.
3. **All menu controls unlocked for UI TEST:** The actual Windows session constructs its menu with all available menu capabilities enabled. This exposes all option rows for selection, adjustment, highlighting, and profile-persistence testing. The default MenuModel constructor still uses conservative capability restrictions for general callers/legacy tests.
4. **Fire Key / Auto Fire conflict:** Both options remain selectable for UI testing, but setting one to an active value automatically clears the conflicting option. This preserves the existing profile validation rule and avoids save/load failures.
5. **Held Left/Right:** Repeat applies to every numeric option, not just a small hardcoded subset, so Range/FOV/Smoothing can be adjusted by holding a key. Boolean toggles remain edge-only.
6. Menu and injector version identifiers updated to **v0.2.23**.

## Very important test boundary

**UI-test mode is NOT a gameplay-features release.** In the current source, only the Box setting is wired into the experimental read-only ESP renderer. Aimbot, Triggerbot, No Spread, No Recoil, X-Ray, Glow, Health, Weapon, Radar, Anti-Aim, Resolver, and their setting controls are **not implemented as active gameplay features**. This build deliberately tests settings interaction and persistence without adding game memory writes, gameplay behavior, anti-cheat bypasses or expanded hooks. It is not accurate to infer working gameplay effects from on/off values or the absence of crashes.

## Verification performed (Linux host, not Visual Studio)

- Portable Clang 17 strict-warning C++20 compile and test run: **68 passed, 0 failed** (34 core, 34 game tests).
- `tests/verify_research.py`: **PASS**, research/provenance only, no live offset verification.
- `tests/audit_projects.py`: project XML and solution mapping passes, **overall FAIL** due historical baseline SHA256 assertion for `Flux_DLL/src/input/KeyGate.h`. This source changed intentionally to add Backspace repeat. Legacy fixed-hash audit does not establish live correctness.
- ZIP structural/integrity checks: performed at package creation.
- **NOT TESTED:** MSVC Windows compilation, Smart App Control, CS2 runtime, actual DX11 rendering, and actual gameplay behavior.

## Changed source files

- `Flux_DLL/src/input/KeyGate.h`
- `src/integration/Runtime.cpp`
- `Flux_DLL/src/menu/MenuModel.h`
- `Flux_DLL/src/menu/MenuModel.cpp`
- `Flux_DLL/src/core/FluxApi.cpp`
- `Flux_DLL/src/menu/MenuLayout.h`
- `Injector_EXE/src/diagnostics/Console.h`
- `tests/core_tests.cpp`
- This handoff file.

## Windows test plan

- Extract into a **fresh folder** from the versioned ZIP kept in Downloads, per user's normal workflow; build **Flux_DLL.sln** and **Injector_EXE.sln** in **Debug x64**.
- Confirm menu title and injector banner show 0.2.23; use a private `-insecure` DX11 practice session.
- Save Profile: press/hold Backspace to delete a name, release it, then type a new name and save. Confirm characters do not disappear when Backspace is released or when game refocuses.
- Theme: move Right from CYAN to WHITE; move Left from WHITE to CYAN; check each color in between.
- Check every previously greyed menu row can be selected, its displayed value can change, and that values persist through Save/Load. Fire Key and Auto Fire intentionally displace each other.
- Exercise the experimental Box renderer only in permitted local practice; unimplemented settings should not cause gameplay behavior.
- If the game or integration exits unexpectedly, collect `%LOCALAPPDATA%\Flux\logs` and Windows Application event crash information. Keep v0.2.22 ZIP as rollback.

## Provenance and next steps

The source ZIP is a test candidate and not a proven Windows build. Do not remove older Downloads archives. Once UI/Save/Load stable, decide which functionality to implement as a separate, validated milestone. Do not enable unfinished behavior simply by changing menu accessibility.
