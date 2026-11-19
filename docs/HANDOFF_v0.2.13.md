# Flux v0.2.13 — Continuation / source handoff

Baseline: `Flux_v0.2.12.zip`. This is a constrained offsets-catalog integration, not a rewrite.

Read `docs/CHANGELOG_v0.2.13.md` for the full diff and the `dwGameRules` discrepancy. All 31 user globals are in `offsets.json`; 23 were additions, eight were already present at the exact same value. The 42 existing definitions and 2 missing entries are preserved. Total 65 definitions.

Source: https://github.com/sezzyaep/CS2-OFFSETS/tree/main (dated 2026-11-16 snapshot, unpinned main branch).

The profile is still unbound and research-only; existing build and fingerprint safeguards remain. The entity scanner logic was not altered and box ESP is not drawn. Validate on Windows before advancing development.

Keep v0.2.12 and earlier backups. `FluxCoreTests` remains its own C++ project in the DLL solution; no standalone visual test application exists. The user prefers reports under `bin/x64/<Config>/reports/`, not directly beside injector.exe; this arrangement remains intact. User-facing handoffs should be PDF rather than DOCX. Source-code archive retains developer Markdown for diffability.

Commands (project root):
```
python tests/audit_projects.py
python tests/verify_research.py
python tests/run_portable.py release
python tests/run_portable.py sanitized
```

Live test: Debug x64 rebuild in Visual Studio 2026, start CS2 private `-insecure` practice, use normal injector to confirm DLL/menu and `--probe-cs2` only for targeted entity failure analysis. Logs in `bin/x64/Debug/reports/`.
