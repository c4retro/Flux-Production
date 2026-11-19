# Flux v0.2.12 verification evidence (2026-11-16)

| Check | Result | Scope |
| --- | --- | --- |
| `python tests/run_portable.py release` | **PASS: 58/58** | Linux C++20 portable source and synthetic rejection-stage tests |
| `python tests/audit_projects.py` | **PASS** | Visual Studio project paths, old test tool removed, no changed core-menu hashes |
| `python tests/verify_research.py` | **PASS** | Pinning of upstream candidate provenance, not semantic verification |
| `python tests/run_portable.py sanitized` | **PASS: 58/58** (compiled binary run directly) | The wrapper command timed out before producing a result |
| Visual Studio Debug/Release x64 | **NOT TESTED** | MSVC and Windows API not available here |
| CS2 live entity diagnostic run | **NOT TESTED** | Upload next `probe-*.jsonl` |
| In-game ESP | **NOT IMPLEMENTED** | Read-only probe only |

The 58 portable tests do **not** compile Windows-only `ProbeCs2.cpp`.
