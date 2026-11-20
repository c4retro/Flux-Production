#!/usr/bin/env python3
"""Optional Linux-hosted LLVM/MinGW source compile/link. Does not run Windows
or validate MSBuild, the MSVC ABI, Visual Studio settings or native manifests.
Pass an existing llvm-mingw toolchain directory; no downloads are performed.
"""
from pathlib import Path
import concurrent.futures
import hashlib
import subprocess
import sys
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
toolchain = Path(sys.argv[1]).resolve()
configs = sys.argv[2:] or ['Debug', 'Release']
ns = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}
projects = []
for path in sorted(root.rglob('*.vcxproj')):
    tree = ET.parse(path)
    sources = [(path.parent / item.attrib['Include'].replace('\\', '/')).resolve()
               for item in tree.findall('.//m:ClCompile[@Include]', ns)]
    dependencies = tree.find('.//m:AdditionalDependencies', ns).text.split(';')
    libs = ['-l' + name[:-4] for name in dependencies if name.endswith('.lib')]
    projects.append((tree.find('.//m:TargetName', ns).text, sources, libs))
for config in configs:
    if config not in ('Debug', 'Release'):
        raise SystemExit('configuration must be Debug or Release')
    output = root / 'out' / 'cross' / config
    output.mkdir(parents=True, exist_ok=True)
    common = ['-I', str(root), '-isystem', str(root / 'third_party/json/single_include'),
              '-DWIN32_LEAN_AND_MEAN', '-DNOMINMAX', '-DUNICODE', '-D_UNICODE',
              '-D_WIN32_WINNT=0x0A00', '-DWINVER=0x0A00', '-Wall', '-Wextra']
    common += ['-O0', '-g', '-D_DEBUG'] if config == 'Debug' else ['-O2', '-DNDEBUG']
    commands = []
    def compile_source(source):
        obj = output / (hashlib.sha256(str(source.relative_to(root)).encode()).hexdigest()[:20] + '.obj')
        compiler = toolchain / 'bin' / ('x86_64-w64-mingw32-clang' if source.suffix == '.c' else 'x86_64-w64-mingw32-clang++')
        flags = ['-std=c11'] if source.suffix == '.c' else ['-std=c++20']
        cmd = [str(compiler)] + flags + common + ['-c', str(source), '-o', str(obj)]
        result = subprocess.run(cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        return source, obj, cmd, result
    all_sources = sorted({source for _, sources, _ in projects for source in sources})
    diagnostics = []
    objects = {}
    failures = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        for source, obj, cmd, result in pool.map(compile_source, all_sources):
            commands.append('COMMAND: ' + ' '.join(cmd))
            diagnostics.append(result.stdout)
            objects[source] = obj
            if result.returncode:
                failures.append(source)
                print('FAIL', config, source.relative_to(root), result.stdout, flush=True)
            else:
                print('COMPILED', config, source.relative_to(root), flush=True)
    failures.extend(source for source, obj in objects.items() if not obj.exists() and source not in failures)
    if not failures:
        for target, sources, libs in projects:
            extension = '.dll' if target == 'flux' else '.exe'
            cmd = [str(toolchain / 'bin/x86_64-w64-mingw32-clang++')]
            if target == 'flux':
                cmd += ['-shared']
            elif target in ('FluxInjector', 'FluxResearch'):
                cmd += ['-municode', '-mwindows']
            cmd += [str(objects[source]) for source in sources] + libs + ['-o', str(output / (target + extension))]
            result = subprocess.run(cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            commands.append('COMMAND: ' + ' '.join(cmd))
            diagnostics.append(result.stdout)
            print('LINKED' if not result.returncode else 'LINK_FAILED', config, target, result.stdout, flush=True)
            if result.returncode:
                failures.append(target)
    evidence = root / 'docs/evidence/v0.2'
    evidence.mkdir(parents=True, exist_ok=True)
    version = subprocess.run([str(toolchain / 'bin/x86_64-w64-mingw32-clang++'), '--version'], text=True, capture_output=True).stdout
    (evidence / ('cross-' + config.lower() + '.txt')).write_text(
        'LLVM/MinGW cross compile/link only. NOT MSBuild/MSVC. NOT EXECUTED on Windows.\n' + version +
        '\n'.join(commands) + '\nDIAGNOSTICS\n' + '\n'.join(diagnostics) +
        '\nRESULT ' + ('PASS' if not failures else 'FAIL') + '\n')
    if failures:
        raise SystemExit(1)
