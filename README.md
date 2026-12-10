# FLUX | Build 26879581 experimental compatibility checkpoint

## Generated-profile feature refactor — December 9, 2026

Active branch for this work: `feature/generated-profile-feature-wiring`.

Companion native dumper branch:
`c4retro/Cs2Dumper:feature/feature-offset-dependencies`.

This branch moves Box ESP to `Flux_DLL/src/features/esp/Esp.{h,cpp}` and Bunny Hop
to `Flux_DLL/src/features/misc/BunnyHop.{h,cpp}`. Both features load
`offsets.json` and use the shared exact-build Steam/module fingerprint comparison
instead of fixed November build constants. Bunny Hop no longer embeds its
client/schema addresses. ESP bot-takeover fields are also supplied by the profile.

The staged compatibility profile contains 68 definitions after adding the three
bot-control schema dependencies. A fresh native dumper run is the intended source
for future profiles. Windows/MSVC compilation and a live CS2 regression of this
refactor remain pending.

## Intended use — private LAN only

The repository owner has explicitly stated (November 29, 2026) that FLUX is intended exclusively for private, non-VAC Counter-Strike 2 LAN sessions with a small group of friends. It is not intended for online play, public matchmaking, or VAC-protected servers.

Do not develop or request anti-cheat bypass, evasion, or concealment. Preserve existing build and fingerprint compatibility checks. Keep this intended-use boundary in future development handoffs and documentation.

The owner's longer-term educational goal is to learn about game security and develop defensive anti-cheat technology. The research group consists of three people, including the owner. Source code, binaries, and research material are intended to remain within this group and must not be shared outside it. The owner has expressly stated that anti-cheat bypass is neither desired nor needed.

The group seeks hands-on, controlled research to understand game-security risks and evaluate defensive detection methods rather than relying exclusively on theoretical reading. All participants must know and consent to the experiments. No online play or distribution outside the three-person group is within scope.

This is the owner's declared project scope, not a claim that the software technically enforces LAN-only use.

## Historical live-tested checkpoint — November 30, 2026

- Active development branch: `test/build26879581-compatibility` ([source](https://github.com/c4retro/Flux/tree/test/build26879581-compatibility)).
- Compatibility source checkpoint: `ed36eb264df4de76ea5385301e7db64df63df930`; target Steam build `26879581`.
- The owner reported a successful Visual Studio 2026 Debug | x64 build on November 29 at 2:53 PM local time: **3 succeeded, 0 failed, 0 up-to-date, 0 skipped**; 39.885 seconds.
- The owner confirmed that the compiled checkpoint is backed up in a safe location. The exact local checkout commit, binary hashes and backup integrity have not been independently checked.
- The owner reported on November 30, 2026 at approximately 3:55 PM local time that the menu, save system, ESP and Bunny Hop all work during private LAN testing. These four components are owner-reported PASS. This establishes a functional checkpoint for the reported test scope, not independent validation of the entire profile.
- At that checkpoint, the active profile contained 65 definitions: 63 populated unverified candidates, 2 missing. Separate checks of keyboard navigation, Load, restart persistence, diagnostic reporting, performance and long-duration stability have not been individually documented. Exact local binary hashes, installed game fingerprints during this test and local checkout identity have not been independently checked.
- Recovery reference: [November 30 LAN checkpoint](https://github.com/c4retro/Flux/tree/checkpoint/2026-11-30-lan-tested-26879581). Preserve the corresponding local backup. No merge into main is required.
- Planned next milestone, **FLUX v0.3.0 — Centralized Configuration Architecture**: using the owner-reported functional checkpoint as a starting reference, review shared configuration parsing, version tracking, schema validation, status reporting, provenance and recovery. Keep research candidates separate from approved data; retain existing compatibility safeguards and the approved UI. This is a proposed milestone, not an implemented refactor.
- Defensive research direction: a separate anti-cheat project for integrity monitoring, behavioral analysis, replay-based detection experiments and false-positive measurement. Buffered aim research is a topic of interest, not a confirmed feature of the current branch. Keep experiments bounded to the private research group and document what each test actually proves.

Documentation and recovery checkpoint only; no application code, offset profiles, safeguards, repository privacy settings or branch merges changed in this update.

## Current solution and output

Open root `FLUX.sln` in Visual Studio 2026, using `Debug | x64`. The three projects are `Flux_DLL` (`flux.dll`), `FLUX_Research` (`FluxResearch.exe`), and `Injector` (`FluxInjector.exe`). Output is `bin/x64/Debug/`. Keep the same-build binaries and configuration together. The current handoff is [HANDOFF_BUILD26879581_COMPATIBILITY.md](docs/research/HANDOFF_BUILD26879581_COMPATIBILITY.md).

## Historical v0.2.54 notes (not current instructions)

**Historical v0.2.54 source arrangement**: open `FLUX.sln` in Visual Studio 2026 and build
**Debug | x64**. The only Visual Studio projects are `Flux_DLL` (produces
`flux.dll`) and `Flux_Launcher_GUI` (produces `FluxLauncher.exe`). The native
launcher now self-hosts the *unchanged* loader/probe/diagnosis backend in an
explicit hidden child process (`--flux-engine`); there is **no** `injector.exe`
project or required runtime binary. The GUI Launch, Console > Probe, Diagnosis
and Stop controls retain their existing behavior. Output stays in `bin/x64/Debug/`
with `offsets.json`, `FluxLogo.png`, and a `reports/` directory.

**Test boundary**: v0.2.52 Box ESP and Bunny Hop are live-confirmed by the owner;
v0.2.53 greyed-out menu is not yet Windows visually confirmed; this v0.2.54
build restructure requires MSVC compilation and a complete user-side GUI/Probe/
Diagnosis/Launch regression. Do not treat a portable audit as live verification.

See [`docs/HANDOFF_v0.2.54_TWO_PROJECT_CONSOLIDATION.md`](docs/HANDOFF_v0.2.54_TWO_PROJECT_CONSOLIDATION.md)
for exact migration, recovery branches and test requirements. The history
below is kept verbatim as historical context and is not the current build guide.

---

# FLUX · v0.2.48 · working Bunny Hop baseline

**Private Windows C++20 / Visual Studio 2026 development repository.**

User-verified in a local CS2 practice session on November 19, 2026: the in-game
menu and launcher appearance are approved, and Space-held Bunny Hop produces
repeated jumps. This is the first live-confirmed Bunny Hop build. The game-build
fingerprint guard still applies. Other menu features are not implied to be working.

**UI appearance is LOCKED.** Do not alter the existing in-game menu styling,
layout, renderer or launcher visuals without explicit owner approval. See
[`docs/UI_APPEARANCE_LOCK.md`](docs/UI_APPEARANCE_LOCK.md) and run
`python tools/check_ui_lock.py` after changes.

**Build:** open `Flux_Launcher_GUI/Flux_Launcher_GUI.sln` in Visual Studio 2026,
select Debug | x64 and build. Preserve matching DLL and injector binaries from
that same build. The current active version details are in
`README_v0.2.48_FIRST.md` and `docs/HANDOFF_v0.2.48.md`.

This is a *development* repository. Do not redistribute its probe, injector,
research outputs or development utilities without reviewing package contents.
The future minimal runtime distribution will be a separately audited build.

## Historical notes (retained from original source archive)

> **Current release: FLUX v0.2.38.** This file preserves older baseline notes. The active Windows UI instructions are in `Flux_Launcher_GUI/README.md`, and the complete v0.2.38 change handoff is in `docs/HANDOFF_v0.2.38.md`. There are now **three** Visual Studio solutions (DLL, Injector, GUI). The GUI solution references Injector so it builds both GUI and injector.

# Flux v0.2.16: approved menu + on-screen branding (experimental Box ESP unchanged)

**Source release.** Visual Studio 2026, C++20, x64. Two solutions: `Flux_DLL/Flux_DLL.sln`
(builds `flux.dll` and core tests) and `Injector_EXE/Injector_EXE.sln` (builds `injector.exe`).
The ordinary CS2 launcher, DX11 menu, and portable settings are retained.

## Run

1. Preserve your v0.2.11 and known-working v0.2.10 directories. Extract v0.2.16 to a **new folder**.
2. Open and **Clean + Rebuild** both solutions in VS2026, configuration `Debug | x64`.
3. In a private CS2 `-insecure` practice session, start the game and enter Aim Botz.
4. From `bin/x64/Debug` run `./injector.exe --probe-cs2` in PowerShell
   (Windows syntax: `.\injector.exe --probe-cs2`). Press Q/Esc to stop.
5. Reports are saved under **`bin/x64/Debug/reports/`**, always relative to the actual `injector.exe`
   executable directory, not the current PowerShell directory or AppData.
   Both `probe-*.jsonl` and `cs2-*.json` live there; event messages are written
   to JSONL as `type=event` records alongside samples.
6. Plain `.\injector.exe` remains the normal launcher that loads the matching
   rebuilt DLL. `Insert` toggles the existing menu. Do not mix versioned DLL and EXE binaries.

## New research-only observations

- `--probe-cs2` now waits up to 90 seconds for CS2 to finish initializing before
  checking game build, instead of inspecting the first visible window immediately.
- The build must match observed Steam ID **26598758** and `client.dll` SHA-256
  `99a6720b29d8b477d55f0a2d7fd4333b5df13f354ba723804e996bead1231aa8`
  captured in the two supplied v0.2.10 sessions. A mismatch safely refuses
  candidate reads. This does **not** independently verify offsets.
- Each fifth one-second sample also attempts bounded, read-only candidate traversal
  of player controller slots 1..64, player pawn handles, health/team/position,
  local-controller matches, and a **hypothetical** row-major world-to-screen
  projection. `entity_candidates` JSONL records include projected head/feet pixels
  and the CS2 window's client dimensions.
- Entry stride `0x78`, chunk layout, 72-unit head height, and all 14 candidate
  offsets are **UNVERIFIED research hypotheses**. A readable value is not proof.
  This release **does not draw ESP boxes**, control the game, or write memory in probe mode.
- The old standalone visual test executable and all its active project, launcher,
  DLL runtime, and test export paths were removed. `FluxBootstrapV2` retains its
  original field layout for binary compatibility but the former mode field is
  now reserved and must be zero. Old backups exist outside this source ZIP.

## Validation

`python tests/audit_projects.py`
`python tests/verify_research.py`
`python tests/run_portable.py release`
`python tests/run_portable.py sanitized`

See `docs/HANDOFF_v0.2.12.md` and `docs/TEST_RESULTS_v0.2.12.md` for limitations.
Do not interpret portable test passes as proof of a successful Windows build.

## Entity failure-trace update (v0.2.12; retained in v0.2.13)

After the first v0.2.11 game test returned 0 players in 184 snapshots, the
probe now includes per-slot first-failure reasons, counts, a direct local
controller/pawn lookup cross-check and projection of the local origin. See
`docs/HANDOFF_v0.2.12.md`. No ESP rendering or verified entity data yet.

## Updated offsets (v0.2.13)

The user-provided 31 globals are integrated in `offsets.json` (65 total entries).
For the named public source (sezzyaep/CS2-OFFSETS) and the `dwGameRules` difference versus the old snapshot,
see `docs/CHANGELOG_v0.2.13.md`. Rebuilding copies the updated source profile
into the output directory, even if an old output profile existed. This does not
verify the offsets or change the existing entity traversal logic.

## Experimental visual box test (v0.2.14)

The existing `ESP > Box` menu toggle now enables a read-only experimental box visualizer in private `-insecure` CS2. The top-right HUD displays why it cannot draw candidates when entity linkage fails. See `docs/CHANGELOG_v0.2.14.md` and `Flux_DLL/src/features/esp/README.md`. Actual box ESP is **not** verified until a game test passes.

## Menu layout update (v0.2.15)

The original black translucent panel, rounded border, red/selected-row accent,
keyboard navigation, Theme palette and Save status dot are retained.

The menu now shows Aimbot (Fire Key / Auto Fire / Smoothing / FOV / Bone), ESP
(Box / Glow / Health / Weapon), Tools (Resolver / Anti-Aim / Radar), and Misc
(Theme / Save / Load). The default shipping build intentionally enables **only**
Box, Theme, Save, and Load; all unfinished options and the Aimbot/Tools headings
are shown muted gray and skipped by Up/Down navigation. Box remains an **experimental**
read-only visual test and may show an entity-link failure instead of boxes.

Future Aimbot controls have configured labels for Fire Key (NONE, LMOUSE,
MIDMOUSE, SHIFT) and Bone (Head, Body, Dick, Feet). When the Aimbot capability
is eventually implemented, Fire Key and Auto Fire will mutually disable each
other while selected, using the existing Left/Right menu interaction. **Neither
control currently runs game logic.**

Load restores `settings.json` from the injector directory on Enter; an absent
or malformed profile leaves the menu running without changing the current
configuration. The Save dot remains unchanged and tracks whether the current
settings match the persisted profile. The existing `schema_version: 1` settings
files remain compatible, with new properties defaulted.

See `docs/CHANGELOG_v0.2.16.md` and `docs/TEST_RESULTS_v0.2.16.md`.

## Menu + branding update (v0.2.16)

- **Aimbot:** Bone, Fire Key, Auto Fire, No Spread, No Recoil, FOV, Smoothing.
  All controls remain **visibly grey and inoperative**; their controls do not
  change gameplay. Fire Key and Auto Fire exclusion logic is retained in the
  menu model for later implementation.
- **ESP:** Box, Glow, Health, Weapon (only the **experimental Box** test is active).
- **Tools:** Radar, Anti-Aim, Resolver (all grey and disabled).
- **Misc:** Branding, Theme, Save, Load. Branding is ON (`1`) by default.
- **Title:** original non-italic `FLUX` followed by smaller `v0.2.16`.
- **Menu footer:** `c4retro.com` is drawn whenever the menu is visible,
  regardless of Branding 0/1, tinted to match the selected theme.
- **Screen branding:** setting `Branding=1` draws a drop-shadowed and underlined
  `c4retro.com` watermark near the bottom-right of the game viewport **even when
  the menu is hidden**. `Branding=0` hides only this screen watermark.
- The branding flag is saved/restored in `settings.json`. Older schema_version=1
  configuration documents lacking that field default to Branding=1.
- Style is rendered using the existing built-in Consolas glyph atlas. The
  shadow/underline/slant approximate the approved mockup; a true custom brand
  font is not embedded. UI pixel accuracy needs a live Windows DX11 test.
- Menu geometry and footer spacing updated to fit the new rows; no change to
  the ESP entity lookup, game offset profile, or DLL injection mechanics.

**Testing:** `python3 tests/run_portable.py release` passed **64/64** tests.
The optional sanitizer compilation did not finish within the execution limit.
Windows/MSVC and in-game rendering are **not tested here**.

## v0.2.22 input safety

NumPad 1 (including when Num Lock is off) and the dedicated End key do **not** request shutdown. The deliberate detach shortcut is **Ctrl+Shift+F12** while the CS2 window has focus. NumPad 8/2/4/6 also navigate Up/Down/Left/Right when Num Lock is on. Insert continues to toggle the menu, and Save/Load dialogs retain their existing controls.
