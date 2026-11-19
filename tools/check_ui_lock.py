#!/usr/bin/env python3
"""Check visual-source lock. No dependencies; run from any working directory."""
from pathlib import Path
import hashlib, json, sys
root=Path(__file__).resolve().parent.parent
manifest=json.loads((root/'docs'/'UI_LOCK_SHA256.json').read_text(encoding='utf-8'))
failures=[]
for relative,expected in manifest['files'].items():
    target=root/relative
    if not target.is_file():
        failures.append(f'MISSING: {relative}')
    else:
        actual=hashlib.sha256(target.read_bytes()).hexdigest()
        if actual!=expected: failures.append(f'CHANGED: {relative}\n  expected={expected}\n  current ={actual}')
if failures:
    print('UI LOCK CHECK FAILED: explicit owner approval required for styling changes.')
    print('\n'.join(failures));sys.exit(1)
print(f'UI LOCK CHECK PASSED: {len(manifest["files"])} protected files unchanged.')
