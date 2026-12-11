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
assert 'ProbeBuildGate' not in research_probe
assert 'probeFingerprintMatches' not in research_probe
assert 'compareVersions(profile.expectedVersion,installed.version,profileCompatibilityReason)==Compatibility::Exact' in research_probe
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
relocated_esp={
    'Flux_DLL/src/features/esp/ExperimentalEsp.cpp':'Flux_DLL/src/features/esp/Esp.cpp',
    'Flux_DLL/src/features/esp/ExperimentalEsp.h':'Flux_DLL/src/features/esp/Esp.h',
}
for rel,expected in protected.items():
    expected=recovery.get(rel,approved.get(rel,expected))
    if rel in relocated_esp:
        assert not (root/rel).exists(),rel
        assert (root/relocated_esp[rel]).is_file(),relocated_esp[rel]
        continue
    assert hashlib.sha256((root/rel).read_bytes()).hexdigest()==expected,rel
for name in ['Flux_DLL/src/menu/MenuLayout.cpp','Flux_DLL/src/features/esp/Esp.cpp',
             'Flux_DLL/src/features/misc/BunnyHop.cpp','src/integration/Runtime.cpp']:
    assert (root/name).is_file()
esp=(root/'Flux_DLL/src/features/esp/Esp.cpp').read_text()
bunny=(root/'Flux_DLL/src/features/misc/BunnyHop.cpp').read_text()
dll_project=(root/'Flux_DLL/Flux_DLL.vcxproj').read_text()
assert 'src\\features\\esp\\Esp.cpp' in dll_project
assert 'src\\features\\misc\\BunnyHop.cpp' in dll_project
assert 'ExperimentalEsp.cpp' not in dll_project and 'BunnyHopRuntime.cpp' not in dll_project
assert 'loadOffsets(path,profile,error)' in esp and 'compareVersions(expectedVersion_' in esp
assert 'ProbeBuildGate' not in esp and 'probeFingerprintMatches' not in esp
for required in ['C_CSPlayerPawn.m_ArmorValue','CBasePlayerController.m_iszPlayerName',
                 'C_BasePlayerPawn.m_pWeaponServices','CPlayer_WeaponServices.m_hActiveWeapon',
                 'C_EconItemView.m_iItemDefinitionIndex']:
    assert required in esp,required
for timing in ['ESP_SCAN_US=','ESP_PROJECT_US=','ESP_TEXT_US=','ESP_TOTAL_US=','ENTITIES_SCANNED=','SLOW_REFRESHES=','BUDGET_HIT=']:
    assert timing in esp,timing
assert 'kNameRefresh' in esp and 'kWeaponRefresh' in esp and 'kSlowMetadataRefreshesPerFrame' in esp and 'EspVisuals.h' in esp
assert 'loadOffsets(offsetPath, profile, error)' in bunny and 'compareVersions(expectedVersion_' in bunny
assert 'ProbeBuildGate' not in bunny and 'probeFingerprintMatches' not in bunny
for stale in ['0x255EAB8','0x2536300','0x27145B0','0x92C','0x34C','0x354','0x3F4']:
    assert stale not in bunny
profile=json.loads((root/'offsets.json').read_text())
profile_names={x['name'] for x in profile['offsets']}
for required in ['CCSPlayerController.m_bControllingBot','CCSPlayerController.m_bPawnIsAlive',
                 'CCSPlayerController.m_hOriginalControllerOfCurrentPawn','C_BaseEntity.m_fFlags']:
    assert required in profile_names,required
assert 'if(!offsetReadsAllowed)' in research_probe
assert 'offsets.json' in (root/'Injector/Injector.vcxproj').read_text()
assert 'offsets.json' in (root/'FLUX_Research/FLUX_Research.vcxproj').read_text()
print('PASS project split, generated-profile ESP/Bunny Hop wiring, and unrelated gameplay baselines preserved')
