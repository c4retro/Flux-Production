#!/usr/bin/env python3
"""FLUX v0.2.59: independent Injector and Research solution boundaries."""
from pathlib import Path
import re, hashlib, json
import xml.etree.ElementTree as ET
root=Path(__file__).resolve().parents[1]
ns={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
solutions=list(root.rglob('*.sln'))
assert len(solutions)==1 and solutions[0]==root/'FLUX.sln'
projects={p.name:p for p in root.rglob('*.vcxproj')}
assert set(projects)=={'Flux_DLL.vcxproj','Injector.vcxproj','FLUX_Research.vcxproj'}
assert not (root/'Flux_Launcher_GUI').exists()
for name,project in projects.items():
    tree=ET.parse(project)
    configs={x.attrib['Include'] for x in tree.findall('.//m:ProjectConfiguration',ns)}
    assert configs=={'Debug|x64','Release|x64'},name
    assert {x.text for x in tree.findall('.//m:PlatformToolset',ns)}=={'v145'},name
    for kind in ['ClCompile','ClInclude','ProjectReference']:
        for item in tree.findall(f'.//m:{kind}[@Include]',ns):
            assert (project.parent/item.attrib['Include'].replace('\\','/')).is_file(),(name,item.attrib)
    print('PASS project paths, x64 configurations, v145:',name)
solution=(root/'FLUX.sln').read_text()
refs=re.findall(r'^Project\([^\n]+? = "[^"]+", "([^"]+\.vcxproj)", "(\{[^}]+\})"',solution,re.M)
assert len(refs)==3,refs
for relative,guid in refs:
    assert (root/relative.replace('\\','/')).exists(),relative
    for config in ['Debug','Release']:
        assert f'{guid}.{config}|x64.Build.0 = {config}|x64' in solution
project_inject=ET.parse(projects['Injector.vcxproj'])
project_research=ET.parse(projects['FLUX_Research.vcxproj'])
def compiled(tree):
    return {x.attrib['Include'].replace('\\','/').lower() for x in tree.findall('.//m:ClCompile[@Include]',ns)}
inject_sources=compiled(project_inject)
research_sources=compiled(project_research)
assert 'src/autoinject.cpp' in inject_sources and 'src/process/moduleloader.cpp' in inject_sources
assert 'src/backend/probecs2.cpp' not in inject_sources and 'src/backend/autodiscovery.cpp' not in inject_sources
assert 'src/backend/probecs2.cpp' in research_sources and 'src/backend/autodiscovery.cpp' in research_sources
assert 'src/process/moduleloader.cpp' not in research_sources
assert 'src/backend/process/moduleloader.cpp' not in research_sources
assert 'src/backend/cs2development.cpp' in research_sources
assert 'src/backend/offsetmanager.cpp' not in inject_sources
src_inject=(root/'Injector/src/main.cpp').read_text()
autoload=(root/'Injector/src/AutoInject.cpp').read_text()
research_ui=(root/'FLUX_Research/src/main.cpp').read_text()
research_entry=(root/'FLUX_Research/src/backend/BackendMain.cpp').read_text()
research_diag=(root/'FLUX_Research/src/backend/Cs2Development.cpp').read_text()
research_probe=(root/'FLUX_Research/src/backend/ProbeCs2.cpp').read_text()
assert 'CreateWindowExW' in src_inject and 'runAutoInject' in src_inject
assert 'kLaunchId' not in src_inject and 'kConsoleId' not in src_inject
assert 'Launch' not in src_inject and 'Console' not in src_inject
assert 'observeCs2()' in autoload and 'loadFlux(pid, output / L"flux.dll"' in autoload
assert 'waitForProcessExit(pid, shutdown, log)' in autoload
assert 'FLUX Research' in research_ui and 'button(L"Scan & Probe", kScanProbeId)' in research_ui
assert 'gLaunchButton = CreateWindowExW' not in research_ui
assert 'gConsoleButton = CreateWindowExW' not in research_ui
assert 'ShowWindow(window, SW_HIDE);\n    showConsole();' in research_ui
assert 'FluxResearch.exe' in research_ui and '--scan-probe-cs2' in research_entry
assert 'loadFlux(' not in research_entry and 'loadFlux(' not in research_diag
assert 'CreateRemoteThread(' not in research_entry and 'WriteProcessMemory(' not in research_diag
assert 'loadFlux(' not in research_probe and 'WriteProcessMemory(' not in research_probe
assert 'return launcher::probeCs2(log,cancel,true);' in research_entry
assert 'FluxInjector' in (root/'Injector/Injector.vcxproj').read_text()
assert 'FluxResearch' in (root/'FLUX_Research/FLUX_Research.vcxproj').read_text()
# Only Injector retains remote module bootstrap/writes.
write_calls=re.compile(r'\b(?:CreateRemoteThread|WriteProcessMemory|VirtualAllocEx|VirtualFreeEx)\s*\(')
for file in [*root.rglob('*.cpp'),*root.rglob('*.h')]:
    if write_calls.search(file.read_text()):
        assert file.relative_to(root).as_posix()=='Injector/src/process/ModuleLoader.cpp',file
# Historical approved ESP, renderer and config source hashes are never modified.
protected=json.loads((root/'docs/BASELINE_v0.2.46_PROTECTED_SHA256.json').read_text())
approved=json.loads((root/'docs/BASELINE_v0.2.51_ESP_SHA256.json').read_text())
recovery=json.loads((root/'docs/BASELINE_v0.2.52_ESP_SHA256.json').read_text())
for rel,expected in protected.items():
    expected=recovery.get(rel,approved.get(rel,expected))
    assert hashlib.sha256((root/rel).read_bytes()).hexdigest()==expected,rel
for name in ['Flux_DLL/src/menu/MenuLayout.cpp','Flux_DLL/src/features/misc/BunnyHop.cpp','src/integration/Runtime.cpp']:
    assert (root/name).is_file()
assert 'if(!offsetReadsAllowed)' in research_probe
assert 'offsets.json' in (root/'Injector/Injector.vcxproj').read_text()
assert 'offsets.json' in (root/'FLUX_Research/FLUX_Research.vcxproj').read_text()
print('PASS three-project split, injector-only process writing, research-only scanning, gameplay baselines unchanged')
