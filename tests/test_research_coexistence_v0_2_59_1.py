#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
ui=(root/'FLUX_Research/src/main.cpp').read_text()
inject=(root/'Injector/src/AutoInject.cpp').read_text()
runtime=(root/'src/integration/Runtime.cpp').read_text()
assert 'returnFocusToCs2AfterScanClick() noexcept' in ui
assert 'if (mode == RunMode::ScanProbe)' in ui and 'SetForegroundWindow(game.best)' in ui
assert 'games.size() != 1' in ui and 'GetWindow(hwnd, GW_OWNER) == nullptr' in ui
assert 'Insert only works while CS2 has focus' in ui
assert 'GetAsyncKeyState' not in ui and 'SetWindowsHookEx' not in ui
assert 'GetForegroundWindow()==window' in runtime
assert 'rendererEverReady.store(true, std::memory_order_release)' in runtime
assert '!rendererEverReady.load(std::memory_order_acquire)' in runtime
assert 'no confirmed menu frame within 30 seconds' not in runtime
assert 'if(!menu.visible && !menu.settings.box)return false;' in runtime
assert 'FLUX ready. Press Insert in CS2.' in inject
assert 'FLUX loaded. Awaiting menu frame...' not in inject
assert (root/'Injector/src/process/ModuleLoader.cpp').is_file()
print('PASS UI focus coexistence, renderer watchdog, truthfully staged status and protected read-only Research')
