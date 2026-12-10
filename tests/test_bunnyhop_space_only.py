#!/usr/bin/env python3
"""Safety and scope assertions only. Not a Windows/gameplay test."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
source = (root / "Flux_DLL/src/features/misc/BunnyHop.cpp").read_text()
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

# Generated-profile architecture: feature logic must not carry stale build-specific addresses.
for stale in ["0x255EAB8","0x2536300","0x27145B0","0x92C","0x34C","0x354","0x3F4"]:
    assert stale not in source
assert 'loadOffsets(offsetPath' in source
assert 'compareVersions(expectedVersion_' in source
assert 'ProbeBuildGate' not in source and 'probeFingerprintMatches' not in source
