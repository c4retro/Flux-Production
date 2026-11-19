# FLUX v0.2.33 GUI launcher experiment

Baseline: v0.2.32. Menu and DLL sources preserved. The user approved a small classic Windows GUI mockup with a large red/white shield+syringe FLUX artwork, two buttons **Launch** and **Console**, and a lower-right `c4retro.com` footer.

The GUI is a separate `Flux_Launcher_GUI` C++ Win32 project, not a rewrite of the stable injector. `FluxLauncher.exe` launches its sibling `injector.exe` with redirected output and hidden console; Console opens a separate dark, scrollable output window. Output remains available even if Console wasn't opened at process launch. Child process output is not simulated. The GUI does not perform process injection itself.

One compatibility change to `Injector_EXE/src/diagnostics/Console.h`: polling `_kbhit()` only when stdin is a real console and use unbuffered stdout when redirected. This is needed for the GUI's hidden process; interactive console behavior remains.

Icon: a Windows multiresolution `Flux.ico` derived from the previously generated shield+syringe image, and original artwork as `FluxLogo.png`. No additional fonts distributed.

STATUS: Static package and XML/source checks done on Linux. Native Windows compilation, runtime behavior, and precise GUI sizing are NOT verified. Test all three applications (`FluxLauncher.exe`, `injector.exe`, `flux.dll`) from `bin/x64/Debug` and retain v0.2.32 ZIP for rollback.
