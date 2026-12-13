#!/usr/bin/env python3
"""Fail fast on repository leftovers that can masquerade as current FLUX source."""
from pathlib import Path
import json
import re
import subprocess

root = Path(__file__).resolve().parents[1]

def tracked_files():
    try:
        raw = subprocess.check_output(['git', 'ls-files', '-z'], cwd=root)
        return [Path(x.decode('utf-8')) for x in raw.split(b'\0') if x]
    except Exception:
        ignored = {'.git', '.vs', 'bin', 'obj', 'out', 'build'}
        return [
            p.relative_to(root)
            for p in root.rglob('*')
            if p.is_file() and not any(part in ignored for part in p.relative_to(root).parts)
        ]

files = tracked_files()
names = {p.as_posix() for p in files}

for prefix in [
    'baseline/',
    'docs/evidence/',
    'docs/research/',
    'FLUX_Research/',
    'Injector_EXE/',
    'Flux_Launcher_GUI/',
    'StandaloneTest/',
]:
    offenders = sorted(x for x in names if x.startswith(prefix))
    assert not offenders, (prefix, offenders[:20])

for pattern in [
    r'^docs/BASELINE_',
    r'^docs/MANIFEST_',
    r'^docs/RELEASE_MANIFEST_',
    r'^docs/RELEASE_SHA256_',
    r'^docs/SHA256_',
    r'^docs/SOURCE_SHA256',
    r'^docs/UI_LOCK_AUDIT_',
    r'^docs/IMPORTED_SOURCE_MANIFEST\.json$',
]:
    offenders = sorted(x for x in names if re.search(pattern, x))
    assert not offenders, (pattern, offenders)

for suffix in ['.exe', '.dll', '.pdb', '.obj', '.ilk', '.idb', '.zip', '.7z', '.rar', '.log', '.binlog']:
    offenders = sorted(x for x in names if x.lower().endswith(suffix))
    assert not offenders, (suffix, offenders[:20])

assert 'FLUX.sln' in names
assert 'Flux_DLL/Flux_DLL.vcxproj' in names
assert 'Injector/Injector.vcxproj' in names
assert 'docs/UI_LOCK_SHA256.json' in names
assert 'docs/PROJECT_NOTEBOOK.md' in names
assert 'README.md' in names
assert 'RETURN_TO_CHATGPT.md' in names

profile = json.loads((root / 'offsets.json').read_text(encoding='utf-8'))
assert profile.get('game') == 'cs2'
version = profile.get('game_version') or {}
assert version.get('steam_build_id')
assert version.get('source_build_number') is not None
modules = version.get('modules') or []
assert modules and all(m.get('name') and m.get('sha256') for m in modules)
offsets = profile.get('offsets') or []
assert offsets
for entry in offsets:
    source = entry.get('source') or {}
    url = source.get('url')
    if url:
        assert 'c4retro/Cs2Dumper' in url, (entry.get('name'), url)

workflow = (root / '.github/workflows/package-source.yml').read_text(encoding='utf-8')
assert 'git archive --format=tar HEAD' in workflow
assert 'SOURCE_PROVENANCE.txt' in workflow
assert '62e8c3e84d023964a2c5e15a6fd2ee78a9eaf7d1' not in workflow
assert not re.search(r'checkout@v4[\s\S]{0,240}\n\s+ref\s*:', workflow)

print('PASS repository hygiene: current source only, generated profile wired, packaging follows checked-out commit')
