# Flux current project specification (v0.2.13)

Visual Studio 2026 C++20 x64: `Flux_DLL.sln` builds an in-game DX11 overlay DLL,
`Injector_EXE.sln` builds launcher/probe. `flux.dll` starts with its existing
menu hidden and toggles with Insert; Settings/Save/Load remain functional.

Research-only `injector.exe --probe-cs2`: native read/query memory access, no
DLL injection or game writes. Build and module SHA checks prevent stale-offset
probing. Sample health/team/position/life/velocity/angles/matrix/controller;
add hypothetical entity-list traversal and 3D-to-screen projection snapshots.
Keep candidate statuses unverified pending local semantic validation. No ESP
rendering, aim, fire, walkbot, or entity-based game feature is implemented.

All runtime reports live in `reports/` alongside `injector.exe`. The removed
legacy test application is not part of the active project. Preserve versioned
backups and verify Windows compilation and in-game behavior on the target PC.

The v0.2.12 probe adds rejection histograms and local entity cross-checks.

The v0.2.13 source adds 31 public globals from sezzyaep/CS2-OFFSETS (2026-11-16 branch snapshot) and corrects output-profile copying. No other game-feature behavior was changed.
