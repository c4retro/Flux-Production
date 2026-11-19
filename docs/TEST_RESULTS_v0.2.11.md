# Flux v0.2.11 verification evidence (2026-11-15)

| Check | Result | Scope |
| --- | --- | --- |
| `python tests/run_portable.py release` | **PASS: 55/55** | Linux C++20 core/menu/offset/portable projection tests |
| `python tests/audit_projects.py` | **PASS** | MSBuild XML, paths, 3 project mappings, removed-tool assertions, preserved menu source hashes |
| `python tests/verify_research.py` | **PASS** | Published offset/vendor provenance; no semantic game verification |
| `python tests/run_portable.py sanitized` | **INCOMPLETE: timed out** | No sanitizer pass claimed |
| Visual Studio 2026 Debug/Release x64 | **NOT TESTED** | Requires user Windows environment |
| Live CS2 startup / team / entity / world projection | **NOT TESTED** | Requires private -insecure local game session |
| In-game ESP rendering | **NOT IMPLEMENTED** | Research-only coordinate snapshots |

v0.2.11 source is an iteration of v0.2.10, not a new from-scratch rewrite.
Original DX11 renderer/menu/settings implementation was preserved; runtime
removed the test-only bootstrap branches and export functions. Compile and
real graphics validation are still required to verify those changes.
