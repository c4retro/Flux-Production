#!/usr/bin/env python3
"""
Create an advisory FLUX recovery manifest from whatever artifacts are available.

This tool never modifies source, never blocks builds, and never decides whether
an artifact is valid for runtime. It only records file identity/provenance so a
future recovery session can tell which files were saved together.
"""
import argparse
import datetime as dt
import hashlib
import json
import pathlib
import shutil

def sha256(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def describe(path: pathlib.Path, role: str) -> dict:
    return {
        "role": role,
        "name": path.name,
        "size": path.stat().st_size,
        "sha256": sha256(path),
    }

def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--output", default="FLUX_RECOVERY_CAPSULE")
    p.add_argument("--flux-source")
    p.add_argument("--dumper-source")
    p.add_argument("--profile")
    p.add_argument("--foundation")
    p.add_argument("--snapshot")
    p.add_argument("--copy", action="store_true",
                   help="copy supplied artifacts beside the generated manifest")
    args = p.parse_args()

    out = pathlib.Path(args.output)
    out.mkdir(parents=True, exist_ok=True)

    inputs = [
        ("flux_source", args.flux_source),
        ("dumper_source", args.dumper_source),
        ("strict_profile", args.profile),
        ("feature_foundation", args.foundation),
        ("max_capture_snapshot", args.snapshot),
    ]

    artifacts = []
    missing = []
    for role, raw in inputs:
        if not raw:
            missing.append(role)
            continue
        path = pathlib.Path(raw)
        if not path.is_file():
            missing.append(role)
            continue
        artifacts.append(describe(path, role))
        if args.copy:
            shutil.copy2(path, out / path.name)

    manifest = {
        "schema_version": 1,
        "artifact": "flux-recovery-capsule",
        "created_utc": dt.datetime.now(dt.timezone.utc).isoformat(),
        "advisory_only": True,
        "blocks_build": False,
        "blocks_runtime": False,
        "blocks_packaging": False,
        "artifacts": artifacts,
        "missing_optional_roles": missing,
        "expected_architecture": {
            "flux_repository": "c4retro/Flux-Production",
            "dumper_repository": "c4retro/Cs2Dumper",
            "frozen_checkpoint": "8e2262bd745d9e2c66c221a5d5aad57d20cad8d8",
            "strict_profile_expected_entries": 76,
            "feature_foundation_expected_entries": 163,
        },
        "recovery_read_order": [
            "docs/PROJECT_STATE.json",
            "docs/OPERATING_PROTOCOL.md",
            "docs/PROJECT_NOTEBOOK.md",
            "Dumper docs/RECOVERY_CONTRACT.json",
            "Dumper docs/FEATURE_FOUNDATION.md",
        ],
        "note": (
            "This manifest proves file identity only. It does not promote "
            "candidate data, prove runtime semantics, or lock the owner out "
            "when an artifact is absent."
        ),
    }

    target = out / "FLUX_RECOVERY_MANIFEST.json"
    target.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"RECOVERY_MANIFEST={target}")
    print(f"ARTIFACTS_RECORDED={len(artifacts)}")
    print(f"OPTIONAL_ROLES_MISSING={len(missing)}")
    print("RECOVERY_CAPSULE=PASS")

if __name__ == "__main__":
    main()
