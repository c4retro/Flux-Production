# FLUX Research — v0.2.59

A separate native Windows GUI for update detection, offset scanning, read-only schema
research, gameplay probing, bone/model research candidates and diagnostic reports.

The GUI opens directly into Scan & Probe / Stop / Clear / Copy. It never loads `flux.dll`.
The embedded native Dumper's license and attribution are in `src/backend/dumper/`.

Build the root `FLUX.sln` (Debug x64 or Release x64), run `FluxResearch.exe`, then
click Scan & Probe. Play in a private/offline `-insecure` CS2 session and click Stop
to flush `reports/auto-recovery/build-.../recovery.json`. An out-of-date CS2 build
produces new **unverified** offset candidates, not automatic gameplay changes.

The DLL Injector is in the separate `Injector` project in the same solution.
