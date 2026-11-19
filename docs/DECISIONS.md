# Active decisions v0.2.12

- Retire the obsolete standalone preview application and its DLL-only test hooks.
- Preserve existing game DLL/renderer/menu paths and stable project identities.
- Opt-in research probe is read-only, with Steam build and module SHA guard.
- Diagnostic reports live in a `reports` subdirectory next to injector.exe.
- Entity traversal and world-to-screen projection are research hypotheses,
  not verified game features or a working ESP.

- Do not guess entity-list fixes: record first failure per controller slot.
