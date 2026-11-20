#!/usr/bin/env python3
"""Portable check for v0.2.38a console GUI action policy."""
import pathlib
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parents[1]
binary = root / 'out' / 'portable' / 'console_controls_tests'
binary.parent.mkdir(parents=True, exist_ok=True)
cmd = ['g++', '-std=c++20', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
       '-I', str(root), str(root / 'tests/console_controls_tests.cpp'), '-o', str(binary)]
print('Building portable GUI control tests...', flush=True)
subprocess.run(cmd, check=True)
subprocess.run([str(binary)], check=True)

# Inspect actual GUI wiring so the tested policy isn't an unused orphan.
source = (root / 'Flux_Launcher_GUI/src/main.cpp').read_text()
engine = (root / 'Flux_Launcher_GUI/src/backend/BackendMain.cpp').read_text()
required = [
    'flux::launcher::consoleControls(',
    'EnableWindow(gProbeButton, controls.probe)',
    'EnableWindow(gDiagnosisButton, controls.diagnosis)',
    'EnableWindow(gConsoleButton, controls.console)',
    'gConsole = nullptr;\n        // Console is actually closed',
    'if (mode == RunMode::Probe) command += L" --probe-cs2";',
    'if (mode == RunMode::Diagnosis) command += L" --diagnose-cs2";',
    'gRunning.exchange(true)',
    'SetEvent(gStopEvent)',
    'std::to_wstring(reinterpret_cast<ULONG_PTR>(stopEvent))',
    '--flux-engine',
]
for statement in required:
    assert statement in source, f'Missing GUI integration: {statement}'
assert '--flux-cancel-handle=' in engine
assert 'int fluxRunBackend(int argc, wchar_t** argv)' in engine
assert 'injector.exe' not in source
assert 'launcher::Cancellation cancel(guiCancelHandle)' in engine
assert '#define NOMINMAX' not in source
assert '#define WIN32_LEAN_AND_MEAN' not in source
print('PASS GUI command wiring, inherited stop event, duplicate macro cleanup')
