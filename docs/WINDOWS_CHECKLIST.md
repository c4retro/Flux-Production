# Flux v0.2.11 Windows checklist

- [ ] Clean/Rebuild `Flux_DLL/Flux_DLL.sln` (Debug x64 / Release x64).
- [ ] Clean/Rebuild `Injector_EXE/Injector_EXE.sln` (Debug x64 / Release x64).
- [ ] Verify `flux_core_tests.exe` passes (both builds).
- [ ] Run `tests/run_windows.ps1` from PowerShell.
- [ ] Start CS2 in private `-insecure` DX11 practice.
- [ ] Run `.\injector.exe --probe-cs2` and check startup/exit; verify
      `reports/probe-*.jsonl` and JSONL event records.
- [ ] Examine `entity_candidates` records. Manually compare player count,
      pawn/team/health and projected head/feet against visible player models.
- [ ] Run plain `.\injector.exe` with same-version DLL and test original
      Insert-menu, Save and successful shutdown.
- [ ] Confirm v0.2.10 backup directory remains intact.
