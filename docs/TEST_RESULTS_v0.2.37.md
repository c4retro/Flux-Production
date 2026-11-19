# FLUX v0.2.37 validation

- `python3 tests/run_portable.py release` — PASS: 86 passed, 0 failed; strict GCC flags with `-Werror`.
- `python3 tests/verify_research.py` — PASS: source/provenance constraints; does **not** establish live validity.
- `python3 tests/audit_projects.py` — FAIL: historical assertion `len(solutions) == 2`; the v0.2.36 base has three solutions after the GUI launcher was added. No audit pass claimed.
- Windows native `Injector_EXE` build — NOT RUN here.
- Live CS2 probe session — NOT RUN here.
- Archive integrity/hash check — see manifest inside release package.
