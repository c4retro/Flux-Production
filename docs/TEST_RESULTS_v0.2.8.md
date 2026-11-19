# Flux v0.2.8 test evidence

Environment: portable Linux C++20 compiler. This is **not** Windows/MSVC or CS2 testing.

- `python3 tests/run_portable.py release`: **46 passed, 0 failed**.
- `python3 tests/audit_projects.py`: **passed** (solutions, filters, source paths, preserved launcher controls).
- `python3 tests/run_portable.py sanitized`: **incomplete** (compilation exceeded runtime limit; do not count as passed).
- Windows/MSVC Debug and Release: **not tested here**.
- Live CS2 build fingerprint, offset semantics and fullscreen integration: **not tested here**.

Three new cases verify (1) an in-bounds candidate never becomes trusted just due to bounds, (2) a known impossible RVA is rejected even when research is unbound, (3) field offsets and unknown modules are not falsely validated.

The existing versioned research profile remains unchanged. Do not promote candidates to `available_verified` without a matching game-build fingerprint and independent semantic evidence.
