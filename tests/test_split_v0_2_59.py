#!/usr/bin/env python3
"""v0.2.59 split specification: no user-driven Launch or Injector Console."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
injector=(root/'Injector/src/main.cpp').read_text()
autoload=(root/'Injector/src/AutoInject.cpp').read_text()
research=(root/'FLUX_Research/src/main.cpp').read_text()
backend=(root/'FLUX_Research/src/backend/BackendMain.cpp').read_text()
assert 'kLaunchId' not in injector and 'Console' not in injector
assert 'constexpr int kClientH = 383;' in injector
assert 'Waiting for Counter-Strike 2...' in injector
assert 'ShowWindow(hwnd, show);' in injector
assert 'runAutoInject(gShutdown, directory' in injector
assert 'CreateMutexW' in injector
assert 'std::thread' in injector and 'gWorker.join()' in injector
assert 'loadFlux(pid, output / L"flux.dll"' in autoload
assert 'WaitForMultipleObjects(2, events, FALSE, INFINITE)' in autoload
assert 'auto' not in backend or 'loadFlux(' not in backend
assert 'button(L"Scan & Probe", kScanProbeId)' in research
assert 'ShowWindow(window, SW_HIDE);\n    showConsole();' in research
assert 'gLaunchButton = CreateWindowExW' not in research
assert 'gConsoleButton = CreateWindowExW' not in research
assert 'FluxResearch.exe' in research
print('PASS Injector auto-wait/load, no buttons/console; FLUX Research visible Scan & Probe GUI')
