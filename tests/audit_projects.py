#!/usr/bin/env python3
"""Audit the cleaned production FLUX project layout and generated-profile wiring."""
from pathlib import Path
import hashlib
import json
import re
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
ns = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}

solutions = list(root.rglob('*.sln'))
assert len(solutions) == 1 and solutions[0] == root / 'FLUX.sln'

projects = {p.name: p for p in root.rglob('*.vcxproj')}
assert set(projects) == {'Flux_DLL.vcxproj', 'Injector.vcxproj'}
assert not (root / 'FLUX_Research').exists()

for name, project in projects.items():
    tree = ET.parse(project)
    configs = {x.attrib['Include'] for x in tree.findall('.//m:ProjectConfiguration', ns)}
    assert configs == {'Debug|x64', 'Release|x64'}, name
    assert {x.text for x in tree.findall('.//m:PlatformToolset', ns)} == {'v145'}, name
    for kind in ['ClCompile', 'ClInclude', 'ProjectReference']:
        for item in tree.findall(f'.//m:{kind}[@Include]', ns):
            path = project.parent / item.attrib['Include'].replace('\\', '/')
            assert path.is_file(), (name, item.attrib)
    print('PASS project paths, x64 configurations, v145:', name)

solution = (root / 'FLUX.sln').read_text()
refs = re.findall(r'^Project\([^\n]+? = "[^"]+", "([^"]+\.vcxproj)", "(\{[^}]+\})"', solution, re.M)
assert len(refs) == 2, refs
for relative, guid in refs:
    assert (root / relative.replace('\\', '/')).exists(), relative
    for config in ['Debug', 'Release']:
        assert f'{guid}.{config}|x64.Build.0 = {config}|x64' in solution

inject = (root / 'Injector/src/main.cpp').read_text()
autoload = (root / 'Injector/src/AutoInject.cpp').read_text()
assert 'CreateWindowExW' in inject and 'runAutoInject' in inject
assert 'observeCs2()' in autoload and 'loadFlux(pid, output / L"flux.dll"' in autoload
assert 'waitForProcessExit(pid, shutdown, log)' in autoload

write_calls = re.compile(r'\b(?:CreateRemoteThread|WriteProcessMemory|VirtualAllocEx|VirtualFreeEx)\s*\(')
for file in [*root.rglob('*.cpp'), *root.rglob('*.h')]:
    if write_calls.search(file.read_text()):
        assert file.relative_to(root).as_posix() == 'Injector/src/process/ModuleLoader.cpp', file

protected = json.loads((root / 'docs/BASELINE_v0.2.46_PROTECTED_SHA256.json').read_text())
approved = json.loads((root / 'docs/BASELINE_v0.2.51_ESP_SHA256.json').read_text())
recovery = json.loads((root / 'docs/BASELINE_v0.2.52_ESP_SHA256.json').read_text())
relocated_esp = {
    'Flux_DLL/src/features/esp/ExperimentalEsp.cpp': 'Flux_DLL/src/features/esp/Esp.cpp',
    'Flux_DLL/src/features/esp/ExperimentalEsp.h': 'Flux_DLL/src/features/esp/Esp.h',
}
for rel, expected in protected.items():
    expected = recovery.get(rel, approved.get(rel, expected))
    if rel in relocated_esp:
        assert not (root / rel).exists(), rel
        assert (root / relocated_esp[rel]).is_file(), relocated_esp[rel]
        continue
    assert hashlib.sha256((root / rel).read_bytes()).hexdigest() == expected, rel

for name in [
    'Flux_DLL/src/menu/MenuLayout.cpp',
    'Flux_DLL/src/features/esp/Esp.cpp',
    'Flux_DLL/src/features/misc/BunnyHop.cpp',
    'src/integration/Runtime.cpp',
]:
    assert (root / name).is_file()

esp = (root / 'Flux_DLL/src/features/esp/Esp.cpp').read_text()
bunny = (root / 'Flux_DLL/src/features/misc/BunnyHop.cpp').read_text()
dll_project = (root / 'Flux_DLL/Flux_DLL.vcxproj').read_text()
assert 'src\\features\\esp\\Esp.cpp' in dll_project
assert 'src\\features\\misc\\BunnyHop.cpp' in dll_project
assert 'loadOffsets(path,profile,error)' in esp and 'compareVersions(expectedVersion_' in esp
assert 'loadOffsets(offsetPath, profile, error)' in bunny and 'compareVersions(expectedVersion_' in bunny
assert 'ProbeBuildGate' not in esp and 'probeFingerprintMatches' not in esp
assert 'ProbeBuildGate' not in bunny and 'probeFingerprintMatches' not in bunny

profile = json.loads((root / 'offsets.json').read_text())
profile_names = {x['name'] for x in profile['offsets']}
for required in [
    'CCSPlayerController.m_bControllingBot',
    'CCSPlayerController.m_bPawnIsAlive',
    'CCSPlayerController.m_hOriginalControllerOfCurrentPawn',
    'C_BaseEntity.m_fFlags',
]:
    assert required in profile_names, required

assert 'offsets.json' in (root / 'Injector/Injector.vcxproj').read_text()
print('PASS cleaned two-project production layout and generated-profile wiring')
