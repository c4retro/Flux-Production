# Flux v0.2.16 tests (2026-11-16)

| Test | Result | Limits |
|---|---|---|
| `python3 tests/run_portable.py release` | PASS 64/64 | Linux/g++ C++20 core/menu/settings/offset tests |
| `python3 tests/audit_projects.py` | PASS | MSBuild XML/path structure, project references; not MSVC compilation |
| `python3 tests/verify_research.py` | PASS | Repository pinning, offsets/profile structure; not game semantics |
| `python3 tests/run_portable.py sanitized` | INCOMPLETE (execution limit) | No sanitizer pass claimed |
| Visual Studio 2026 Debug x64 and Release x64 | NOT TESTED | Requires Windows |
| DX11 menu/watermark rendering and branded overlay in CS2 | NOT TESTED | Requires private `-insecure` practice game |
| Box ESP player entity linkage | KNOWN ISSUE | Previous game showed local pawn not linked; unchanged |

New portable test assertions cover 25 row order, hidden disabled rows,
No Spread/No Recoil isolation, title/version scaling, permanent menu footer,
Branding toggle, HUD watermark positioning, theme color and persisted defaults.
