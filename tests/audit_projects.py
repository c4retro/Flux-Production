#!/usr/bin/env python3
"""Structural checks, never a substitute for loading/building with MSBuild."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
ns = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
solutions = sorted(root.rglob("*.sln"))
assert len(solutions) == 1
assert {p.name for p in solutions} == {"FLUX.sln"}
projects = sorted(root.rglob("*.vcxproj"))
assert len(projects) == 2
assert {p.name for p in projects} == {"Flux_DLL.vcxproj", "Flux_Launcher_GUI.vcxproj"}
assert not (root / "Injector_EXE").exists(), "legacy injector project was not consolidated"
assert not list(root.rglob("FluxCoreTests.vcxproj")), "tests should remain scripts/sources, not a third project"
for project in projects:
    tree = ET.parse(project)
    configurations = {e.attrib["Include"] for e in tree.findall(".//m:ProjectConfiguration", ns)}
    assert configurations == {"Debug|x64", "Release|x64"}, project
    assert {e.text for e in tree.findall(".//m:PlatformToolset", ns)} == {"v145"}, project
    for kind in ("ClCompile", "ClInclude", "ProjectReference"):
        for item in tree.findall(f".//m:{kind}[@Include]", ns):
            path = project.parent / item.attrib["Include"].replace("\\", "/")
            assert path.is_file(), (project, path)
    print("PASS project XML, source/reference paths, Debug/Release x64, v145:", project.relative_to(root))
# Ensure all game modules using OffsetManager link the offset preflight implementation.
for project in projects:
    tree = ET.parse(project)
    compiled = {node.attrib["Include"].replace("\\", "/").lower()
                for node in tree.findall(".//m:ClCompile[@Include]", ns)}
    if any(name.endswith("/offsetmanager.cpp") for name in compiled):
        assert any(name.endswith("/offsetpreflight.cpp") for name in compiled), (
            "OffsetPreflight.cpp missing from project that links OffsetManager.cpp", project)
        print("PASS OffsetManager/OffsetPreflight linkage:", project.relative_to(root))
for solution in solutions:
    text = solution.read_text()
    references = re.findall(r'^Project\([^\n]+? = "[^"]+", "([^"]+\.vcxproj)", "(\{[^}]+\})"', text, re.M)
    assert references, solution
    for path, guid in references:
        assert (solution.parent / path.replace("\\", "/")).is_file(), path
        for configuration in ("Debug", "Release"):
            assert f"{guid}.{configuration}|x64.Build.0 = {configuration}|x64" in text
    print("PASS solution reference/configuration mappings:", solution.relative_to(root))
assert not list(root.rglob("*.bat"))
always_banned = re.compile(r"\b(?:NtCreateThreadEx|SetWindowsHookEx[AW]?)\s*\(")
write_calls = re.compile(r"\b(?:WriteProcessMemory|VirtualAllocEx|VirtualFreeEx|CreateRemoteThread)\s*\(")
for source in list(root.rglob("*.cpp")) + list(root.rglob("*.h")):
    assert not always_banned.search(source.read_text()), source
    if write_calls.search(source.read_text()):
        assert source.relative_to(root).as_posix() == 'Flux_Launcher_GUI/src/backend/process/ModuleLoader.cpp', source
import hashlib, json
protected = json.loads((root / 'docs/BASELINE_v0.2.46_PROTECTED_SHA256.json').read_text())
# Historical v0.2.46 source hashes are never rewritten. Scoped v0.2.49
# changes to the experimental ESP component are explicitly reviewed below.
previous_esp = json.loads((root / 'docs/BASELINE_v0.2.49_ESP_SHA256.json').read_text())
older_esp = json.loads((root / 'docs/BASELINE_v0.2.50_ESP_SHA256.json').read_text())
approved_esp = json.loads((root / 'docs/BASELINE_v0.2.51_ESP_SHA256.json').read_text())
assert set(previous_esp) == set(older_esp) == set(approved_esp), 'historical baseline coverage changed'
assert set(approved_esp) == {
    'Flux_DLL/src/features/esp/ExperimentalEsp.cpp',
    'Flux_DLL/src/features/esp/ExperimentalEsp.h'
}, 'ESP approval must be tightly scoped'
assert set(approved_esp).issubset(protected)
# Keep historical v0.2.51 fingerprints unchanged. Only this new ESP source
# receives a separate v0.2.52 approval; no baseline is overwritten.
recovery_esp = json.loads((root / 'docs/BASELINE_v0.2.52_ESP_SHA256.json').read_text())
assert set(recovery_esp) == {'Flux_DLL/src/features/esp/ExperimentalEsp.cpp'}
assert set(recovery_esp).issubset(protected)
for rel, expected_hash in protected.items():
    if rel in approved_esp: expected_hash = approved_esp[rel]
    if rel in recovery_esp: expected_hash = recovery_esp[rel]
    assert hashlib.sha256((root / rel).read_bytes()).hexdigest() == expected_hash, ('protected file changed unexpectedly', rel)
print('PASS legacy protections and scoped v0.2.51/v0.2.52 ESP approvals')
# Obsolete standalone project and DLL test-only export paths must be gone.
assert not (root/'StandaloneTest').exists(), 'removed standalone project still exists'
assert not list(root.rglob('StandaloneTest.vcxproj'))
assert not list(root.rglob('flux_test_host.exe'))
assert not list(root.rglob('*.bat'))
dll_runtime=(root/'src/integration/Runtime.cpp').read_text()
main=(root/'Flux_Launcher_GUI/src/backend/BackendMain.cpp').read_text()
assert 'FluxOwnedKeyV2' not in dll_runtime and 'FluxOwnedSnapshotV2' not in dll_runtime
assert 'request.owned_host' not in dll_runtime and 'flux_test_host.exe' not in dll_runtime
assert '--test-host' not in main and '--smoke' not in main and '--fullscreen' not in main
assert 'StandaloneTest' not in (root/'FLUX.sln').read_text()
print('PASS removed standalone project, CLI, runtime branch, and test exports')
# Auto-start launcher contract: the CS2 path must never spawn the owned smoke host.
main = (root / 'Flux_Launcher_GUI/src/backend/BackendMain.cpp').read_text()
cs2 = (root / 'Flux_Launcher_GUI/src/backend/Cs2Development.cpp').read_text()
assert 'if (!observer && !diagnose && !probe && !scanProbe) cs2 = true;' in main
assert 'if (scanProbe)' in main and 'return launcher::probeCs2(log,cancel,true);' in main
probe_file=(root / 'Flux_Launcher_GUI/src/backend/ProbeCs2.cpp').read_text()
assert 'int probeCs2(' in probe_file and 'WindowsReadOnlyMemory memory(pid)' in probe_file
assert 'loadFlux(' not in probe_file and 'WriteProcessMemory(' not in probe_file, 'read-only probe must not load or write'
assert 'src\\backend\\ProbeCs2.cpp' in (root/'Flux_Launcher_GUI/Flux_Launcher_GUI.vcxproj').read_text(), 'ProbeCs2.cpp missing from launcher project'
assert 'return launcher::cs2Development(cs2, scan, log, cancel);' in main
assert 'ownedCheck(' not in cs2 and '--integration-smoke' not in cs2 and '--smoke' not in cs2
assert 'Press L' not in cs2 and 'cancel.requested()' in cs2
assert 'if(!IsWindow(window)||gameWindow(pid)!=window)' in cs2
assert 'loadFlux(pid,directory/L"flux.dll"' in cs2
# Engine runs as a hidden subprocess of the SAME GUI binary, not as injector.exe.
gui = (root/'Flux_Launcher_GUI/src/main.cpp').read_text()
assert 'std::wstring command = L"\\\"" + executable.wstring() + L"\\\" --flux-engine";' in gui
assert 'CommandLineToArgvW(GetCommandLineW(), &argumentCount)' in gui
assert 'std::wstring_view(arguments[1]) == L"--flux-engine"' in gui
assert 'fluxRunBackend(argumentCount - 1, arguments + 1)' in gui
assert 'int fluxRunBackend(int argc, wchar_t** argv)' in main
assert 'injector.exe' not in gui
assert 'CreateProcessW(' in gui and 'CREATE_NO_WINDOW' in gui
assert 'SetEvent(gStopEvent)' in gui
print('PASS one-executable hidden backend, existing output pipe and cancellation')
print('PASS automatic game wait/load path; no second-stage owned host or L prompt')
# Menu remains hidden until Insert; DX11/renderer/menu gameplay files unchanged.
model=(root/'Flux_DLL/src/menu/MenuModel.h').read_text()
assert 'bool visible_ = false;' in model
assert 'Menu starts hidden; press Insert in CS2' in cs2
for rel in ['Flux_DLL/src/menu/MenuLayout.cpp','Flux_DLL/src/renderer/Dx11Renderer.cpp',
            'Flux_DLL/src/settings/ConfigStore.cpp']:
    assert (root/rel).is_file()
probe=(root/'Flux_Launcher_GUI/src/backend/ProbeCs2.cpp').read_text()
assert 'moduleDirectory()/L"reports"' in probe and 'moduleDirectory()/L"reports"' in cs2
# Always propagate updated source offset definitions after a rebuild.
for project in [root/'Flux_DLL/Flux_DLL.vcxproj',root/'Flux_Launcher_GUI/Flux_Launcher_GUI.vcxproj']:
    tree = ET.parse(project)
    copies = tree.findall('.//m:Target[@Name="CopyInitialOffsetProfile"]/m:Copy',ns)
    assert len(copies)==1 and copies[0].attrib.get('SkipUnchangedFiles')=='true' and not copies[0].attrib.get('Condition'), project
print('PASS updated offsets.json copied on rebuild rather than only if absent')
assert 'entity_candidates' in probe and 'projectWorld(' in probe
assert 'entity_first_failure_counts' in probe and 'local_cross_check' in probe and 'rejection_counts' in probe
assert 'EntityProbeDiagnostics.h' in probe
assert 'no offset receives VERIFIED' in probe
assert '"type","event"' in probe
print('PASS hidden menu, dedicated local reports directory, read-only entity/projection research')
print('RESULT structural audit passed; Windows compilation and runtime NOT TESTED by this audit')
