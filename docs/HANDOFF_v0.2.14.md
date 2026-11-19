# Flux v0.2.14 short continuation handoff

Baseline: `Flux_v0.2.13.zip`. New experimental on-screen box visualizer triggered by ESP > Box, private -insecure only. It does not add aim or weapon features and does not modify the active offsets. Other feature menu toggles remain inert. This has not been compiled by Windows/MSVC or validated in CS2.

**Immediate next step:** Build DLL and injector in Visual Studio 2026 Debug x64, launch private CS2 practice, toggle ESP Box, record HUD status and whether red boxes track opposing bots. Zero boxes with 'local pawn not linked' means we still need entity-list/handle diagnostics, not more speculative renderer changes. The red boxes use approximate height and unverified projection math.

Tests: portable suite and source audits, plus exact results in `docs/TEST_RESULTS_v0.2.14.md`. No kernel driver or anti-cheat evasion. Keep the v0.2.13 rollback.
