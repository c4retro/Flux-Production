# FLUX v0.2.21 Portable Test Results

- Parent source: v0.2.20 warning cleanup ZIP.
- Isolated strict GCC C++20 compile for MenuModel and MenuLayout: **PASS**.
- `tests/run_portable.py release` (Linux GCC): **65 PASS, 0 FAIL**.
- Project/solution XML checks in `tests/audit_projects.py`: **PASS**. The full audit exits nonzero on an earlier `KeyGate.h` legacy baseline hash mismatch, unrelated to this release.
- ZIP integrity and changed-file checks: performed at packaging.
- Windows Visual Studio MSVC compile and CS2 runtime: **not available in this environment and not verified**.
