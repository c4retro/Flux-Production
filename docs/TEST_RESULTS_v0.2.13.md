# Flux v0.2.13 validation — 2026-11-16

| Test | Outcome | Scope |
|---|---|---|
| `python tests/verify_research.py` | PASS | All 31 decimal-to-hex conversions; metadata points to sezzyaep/CS2-OFFSETS; 30 values match historical pinned a2x, `dwGameRules` differs |
| `python tests/audit_projects.py` | PASS | Visual Studio project/solution source references, updated offset-copy rules, no old Standalone Test |
| Portable C++20 tests: `g++ -O0 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror` | PASS 59/59 | Linux native C++ tests and synthetic offset/provenance tests; **not** an optimized Release or MSVC test |
| Earlier portable release test run before final source URL update | PASS 59/59 | C++ application tests, before restoring original strict source URL parser and adding the named source metadata |
| Final optimized-release compile attempt | INCOMPLETE | This environment timed out during compilation; no pass claimed |
| Sanitizer test run for this version | NOT RUN | Do not copy an earlier version's sanitizer pass |
| Windows/MSVC Debug/Release x64 | NOT TESTED | Must be built on user's Windows PC |
| CS2 live offset/projection/entity tests | NOT TESTED | Public offset list is not runtime proof |

The package does not contain binaries built for Windows. Preserve the prior v0.2.12 baseline.
