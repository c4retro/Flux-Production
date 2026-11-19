#!/usr/bin/env python3
"""Check bundled source hashes and independently reproduce every user-supplied
integer-to-hex conversion. Source evidence is not runtime offset validation.
"""
from pathlib import Path
import hashlib
import json
import re

root = Path(__file__).resolve().parents[1]
research = root / 'docs/research'
provenance = json.loads((research / 'source-provenance.json').read_text())
for name, metadata in provenance['files'].items():
    path = research / 'upstream' / name
    assert hashlib.sha256(path.read_bytes()).hexdigest() == metadata['sha256'], name
    assert '/' + provenance['commit'] + '/' in metadata['url'], name
profile = json.loads((root / 'offsets.json').read_text())
globals_ = json.loads((research / 'upstream/output/offsets.json').read_text())
classes = json.loads((research / 'upstream/output/client_dll.json').read_text())['client.dll']['classes']
user = json.loads((research / 'user-supplied-global-offsets-2026-11-16.json').read_text())['offsets']
all_entries = {(e['module'], e['name']):e for e in profile['offsets']}
assert len(profile['offsets']) == 65 == len(all_entries)
assert json.loads((research/'user-supplied-global-offsets-2026-11-16.json').read_text())['source_url'] == 'https://github.com/sezzyaep/CS2-OFFSETS/blob/main/offsets.json'
assert sum(map(len, user.values())) == 31
assert set(user) == {m['name'] for m in profile['game_version']['modules']}
assert profile['profile_id'] == 'a2x-cb01076744f3-plus-userlist-20261116'
assert sum(e['value'] is None for e in profile['offsets']) == 2
assert profile['game_version']['steam_build_id'] is None
assert all(module['sha256'] is None for module in profile['game_version']['modules'])
assert profile['game_version']['source_build_number'] == json.loads((research / 'upstream/output/info.json').read_text())['build_number']
matched = 0
differed = []
for module, entries in user.items():
    for name, decimal in entries.items():
        entry = all_entries[(module,name)]
        assert int(entry['value'],16) == decimal, (module,name)
        pinned = globals_.get(module,{}).get(name)
        if pinned == decimal:
            matched += 1
            assert entry['source']['revision'] == 'main-snapshot-2026-11-16-unpinned', name
        else:
            differed.append((module,name,decimal,pinned))
            assert entry['source']['revision'] == 'main-snapshot-2026-11-16-unpinned'
        assert entry['source']['url'] == 'https://github.com/sezzyaep/CS2-OFFSETS/blob/main/offsets.json'
        assert entry['verification_status'] == 'unverified'
assert matched == 30
assert differed == [('client.dll','dwGameRules',29017480,39139304)], differed
fields = json.loads((research / 'published-field-types.json').read_text())['fields']
for entry in profile['offsets']:
    assert entry['verification_status'] in ('unverified','missing')
    assert entry['verified_at'] is None and entry['verification_evidence'] is None
    if entry['kind'] == 'field_offset' and entry['name'] in fields:
        assert int(re.search(r'= (0x[0-9A-Fa-f]+)',fields[entry['name']]).group(1),16)==int(entry['value'],16)
    if (entry['module'],entry['name']) not in {(m,n) for m,vals in user.items() for n in vals}:
        if entry['kind'] == 'module_rva':
            expected = globals_[entry['module']].get(entry['name'])
        else:
            expected = classes.get(entry['structure'],{}).get('fields',{}).get(entry['name'].split('.')[-1])
        assert (int(entry['value'],16) if entry['value'] else None)==expected,entry['name']
for vendor in json.loads((root/'third_party/PROVENANCE.json').read_text()):
    assert hashlib.sha256((root/vendor['path']).read_bytes()).hexdigest()==vendor['sha256'], vendor['path']
print('PASS 31 decimals agree with named public GitHub snapshot observed on 2026-11-16; 30 match older pinned a2x reference and 1 differs (dwGameRules)')
print('PASS 65 profile offsets (63 candidates, 2 missing), 5 modules, source identity and vendor hashes')
print('RESULT source/provenance checks passed; live game build and offset semantics NOT VERIFIED')
