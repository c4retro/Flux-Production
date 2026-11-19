# Flux v0.2.10 - test record

- Source baseline: `Flux_v0_2_9_ReadOnly_Offset_Probe.zip`.
- `python tests/audit_projects.py`: **PASS**; VS2026 x64 project references
  valid, `ProbeCs2.cpp` linked in the injector project, v0.1.5/menu baseline
  assets unchanged, normal launch path unchanged, probe contains no loader or
  memory write path.
- `python tests/verify_research.py`: **PASS**; upstream snapshot SHA256 match,
  42 profile items still include 40 unverified and 2 missing. No verification
  claim is injected into `offsets.json`.
- `python tests/run_portable.py release`: **52 PASS, 0 FAIL**. 46 existing tests
  plus 6 new synthetic event-classification tests.
- `python tests/run_portable.py sanitized`: compilation **TIMED OUT** in this
  environment. No success/failure outcome is claimed.
- **NOT RUN**: Visual Studio 2026 MSVC Debug/Release native build, actual
  `--probe-cs2` Windows runtime, CS2 live values, DX11 in-game regression.

Successful portable tests do not establish that any actual game offset is
valid, or that new Win32 source compiles/executes correctly on Windows.
