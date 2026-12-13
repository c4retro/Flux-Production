# Flux Injector

`FluxInjector.exe` is the current production Windows loader for `flux.dll`.

The December 13, 2026 owner test confirmed the current Injector source/build, guarded DLL load, file-fingerprint confirmation, DX11 renderer readiness, first target menu frame, and clean close when the tracked CS2 session ended.

Build-specific offset/profile generation belongs to the separate `c4retro/Cs2Dumper` repository. The Injector does not contain an embedded dumper and does not provide a competing current-offset source.

## Injector UI baseline

The approved Injector shell uses the native Windows frame.

Locked presentation:

- fixed 398 x 383 client area
- native Windows caption and border
- native minimize and close controls
- no maximize control
- no resize frame
- dark Windows title bar requested through DWM
- dark FLUX client surface
- approved transparent center artwork embedded in `FluxInjector.exe` as resource 102
- syringe-only Injector mark; no shield in the main artwork
- syringe barrel contains alternating red/white binary digits
- syringe needle is silver/metallic
- FLUX wordmark uses a red X with red italic Injector beneath it
- small centered status text near the lower portion of the window
- c4retro.com at lower-right
- no decorative streaks or background effects

Visible status vocabulary is intentionally limited to:

- Waiting for CS2
- Found CS2
- Injecting
- Ready!

The first three render in white. `Ready!` renders in green. Detailed loader/readiness information remains in the Injector logs.

Lifecycle behavior:

- one guarded load attempt per observed CS2 process lifetime
- tracks the selected CS2 process for that session
- closes cleanly when the tracked CS2 process exits
- manually closing the Injector only signals its own shutdown event
- Injector shutdown does not unload FLUX from CS2
- does not re-arm for a second injection after that tracked session ends

The production project file is:

`Injector/Injector.vcxproj`

The root production solution is:

`FLUX.sln`

There is no current `Injector_EXE`, alternate launcher project, or separate Injector solution in production.

Project scope remains private, non-VAC offline/LAN/practice testing only.
