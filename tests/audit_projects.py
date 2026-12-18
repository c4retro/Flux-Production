#!/usr/bin/env python3
"""Audit the cleaned production FLUX layout and generated-profile wiring."""
from pathlib import Path
import json
import re
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
ns = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}

solutions = list(root.rglob('*.sln'))
assert solutions == [root / 'FLUX.sln']

projects = {p.name: p for p in root.rglob('*.vcxproj')}
assert set(projects) == {'Flux_DLL.vcxproj', 'Injector.vcxproj'}
assert not (root / 'FLUX_Research').exists()

for name, project in projects.items():
    tree = ET.parse(project)
    configs = {x.attrib['Include'] for x in tree.findall('.//m:ProjectConfiguration', ns)}
    assert configs == {'Debug|x64', 'Release|x64'}, name
    assert {x.text for x in tree.findall('.//m:PlatformToolset', ns)} == {'v145'}, name
    for kind in ['ClCompile', 'ClInclude', 'ProjectReference', 'ResourceCompile', 'None']:
        for item in tree.findall(f'.//m:{kind}[@Include]', ns):
            target = project.parent / item.attrib['Include'].replace('\\', '/')
            assert target.is_file(), (name, item.attrib)
    print('PASS project paths, x64 configurations, v145:', name)

solution = (root / 'FLUX.sln').read_text()
refs = re.findall(r'^Project\([^\n]+? = "[^"]+", "([^"]+\.vcxproj)", "(\{[^}]+\})"', solution, re.M)
assert len(refs) == 2, refs
for relative, guid in refs:
    assert (root / relative.replace('\\', '/')).exists(), relative
    for config in ['Debug', 'Release']:
        assert f'{guid}.{config}|x64.Build.0 = {config}|x64' in solution

for removed in [
    'FLUX_Research',
    'Flux_DLL/src/features/aim',
    'Flux_DLL/src/features/misc',
    'src/game/BoneResearchMath.h',
    'src/game/EntityProbeDiagnostics.h',
    'src/game/ProbeAimDiagnostics.h',
    'src/game/ProbeBuildGate.h',
    'src/game/ProbeEvents.h',
    'src/game/ResearchFieldCatalog.h',
]:
    assert not (root / removed).exists(), removed

for required in [
    'Flux_DLL/src/features/aiming/Aimbot.cpp',
    'Flux_DLL/src/features/aiming/Aimbot.h',
    'Flux_DLL/src/features/aiming/diagnostics/AimShotTimeline.h',
    'Flux_DLL/src/features/esp/Esp.cpp',
    'Flux_DLL/src/features/movement/BunnyHop.cpp',
    'Flux_DLL/src/features/visuals/Skittles.cpp',
    'Flux_DLL/src/features/visuals/VisualSuppressions.cpp',
    'Flux_DLL/src/features/visuals/VisualSuppressions.h',
    'Flux_DLL/src/renderer/Dx11Renderer.cpp',
    'Flux_DLL/src/settings/Settings.cpp',
    'src/game/OffsetManager.cpp',
    'src/game/OffsetPreflight.cpp',
    'src/integration/Runtime.cpp',
    'Injector/src/AutoInject.cpp',
    'Injector/src/process/ModuleLoader.cpp',
    'Injector/resources/Flux.rc',
    'Injector/resources/Flux.ico',
    'Injector/resources/FluxLogo.png',
    'Injector/resources/FluxLauncher.manifest',
]:
    assert (root / required).is_file(), required

inject = (root / 'Injector/src/main.cpp').read_text()
autoload = (root / 'Injector/src/AutoInject.cpp').read_text()
inject_project = (root / 'Injector/Injector.vcxproj').read_text()
inject_rc = (root / 'Injector/resources/Flux.rc').read_text()

assert 'CreateWindowExW' in inject and 'runAutoInject' in inject
# The source PNG remains in the repository as RC compiler input, but the
# production executable must load the logo from embedded resource 102 rather
# than from a loose runtime file beside FluxInjector.exe.
assert '102 RCDATA "resources/FluxLogo.png"' in inject_rc
assert 'FindResourceW' in inject and 'MAKEINTRESOURCEW(kLogoResourceId)' in inject
assert 'RT_RCDATA' in inject and 'loadEmbeddedLogo(instance)' in inject
assert 'FluxLogo.png' not in '\n'.join(
    line for line in inject_project.splitlines()
    if 'Copy' in line or 'TargetPath' in line or 'Destination' in line
)
assert 'observeCs2()' in autoload
assert 'loadFlux(pid, output / L"flux.dll"' in autoload
assert 'waitForProcessExit(pid, shutdown, log)' in autoload

esp = (root / 'Flux_DLL/src/features/esp/Esp.cpp').read_text()
aimbot = (root / 'Flux_DLL/src/features/aiming/Aimbot.cpp').read_text()
bunny = (root / 'Flux_DLL/src/features/movement/BunnyHop.cpp').read_text()
assert 'class Aimbot::Impl' in aimbot
assert 'Aimbot::tick' in aimbot
assert 'loadOffsets(path,profile,error)' in esp
assert 'compareVersions(expectedVersion_' in esp
assert 'loadOffsets(offsetPath, profile, error)' in bunny
assert 'compareVersions(expectedVersion_' in bunny
for stale_guard in ['ProbeBuildGate', 'probeFingerprintMatches']:
    assert stale_guard not in esp
    assert stale_guard not in bunny

profile = json.loads((root / 'offsets.json').read_text())
profile_names = {entry['name'] for entry in profile['offsets']}
for required in [
    'CCSPlayerController.m_bControllingBot',
    'CCSPlayerController.m_bPawnIsAlive',
    'CCSPlayerController.m_hOriginalControllerOfCurrentPawn',
    'C_BaseEntity.m_fFlags',
]:
    assert required in profile_names, required

for project in ['Flux_DLL/Flux_DLL.vcxproj', 'Injector/Injector.vcxproj']:
    assert 'offsets.json' in (root / project).read_text()

print('PASS cleaned production layout and generated-profile wiring')
