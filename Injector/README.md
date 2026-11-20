# Injector — v0.2.59

The native Windows `FluxInjector.exe` is the automatic, buttonless CS2 loader.
It waits for a valid visible `cs2.exe` session, a DX11 candidate and stable game
window, then loads `flux.dll` only once per process lifetime. It shows status
text below the existing FLUX logo, and writes failures to `logs/injector-*.log`.

No console, Probe, Diagnosis or offset scanner is part of this project. Use the
`FLUX_Research` project, in the same `FLUX.sln`, for all of those tools.

**Test only in private/offline `-insecure` sessions.** Closing Injector does not
stop the loaded DLL, and it does not repeatedly retry an unsuccessful attempt
until CS2 restarts. Existing ESP/Bunny Hop/runtime sources are unchanged.
