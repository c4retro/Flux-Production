#!/usr/bin/env python3
"""Safety and scope assertions only. Not a Windows/gameplay test."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
source = (root / "src/integration/BunnyHopRuntime.cpp").read_text()
decision = (root / "Flux_DLL/src/features/misc/BunnyHopDecision.h").read_text()
menu = (root / "Flux_DLL/src/menu/MenuModel.cpp").read_text()
assert 'MOUSEEVENTF_WHEEL' not in source and 'INPUT_MOUSE' not in source
assert 'WHEEL_DELTA' not in source and 'mwheelup' not in source
assert 'SendInput(static_cast<UINT>(events.size()), events.data(), sizeof(INPUT))' in source
assert 'INPUT_KEYBOARD' in source and 'KEYEVENTF_SCANCODE' in source
assert 'KEYEVENTF_KEYUP' in source and 'VK_SPACE' in source
assert 'awaitingHop_' in source and 'consecutiveMisses_' in source
assert 'bool armed_ = false' in decision
assert '"Bunny Hop"' in menu
print('PASS Space-only input path, grounding, feedback and menu preservation')
