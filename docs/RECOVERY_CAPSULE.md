# FLUX recovery capsule

The recovery capsule is an **optional, non-blocking** way to save the exact
artifacts that belong to one working/research session.

It does not control access, builds, packaging, injection, runtime, or feature
availability.

## Recommended contents

When available, save these together:

1. exact FLUX source ZIP + SHA-256/provenance
2. exact Cs2Dumper source ZIP + SHA-256/provenance
3. generated strict `offsets.json`
4. generated `feature_foundation.json`
5. max-capture `snapshot.zip`

Run:

```text
python tools/create_recovery_capsule.py ^
  --output FLUX_RECOVERY_CAPSULE ^
  --flux-source <FLUX source zip> ^
  --dumper-source <Dumper source zip> ^
  --profile <offsets.json> ^
  --foundation <feature_foundation.json> ^
  --snapshot <snapshot.zip> ^
  --copy
```

Missing inputs are allowed. The tool records them as optional missing roles and
still succeeds.

The generated `FLUX_RECOVERY_MANIFEST.json` records file names, sizes and
SHA-256 hashes plus the expected project architecture.

## Important

This is identity/provenance evidence only.

It never means:

- a candidate is runtime-approved
- CI equals owner runtime validation
- a missing artifact should block normal work
- a recovery check may lock the owner out

The project remains usable without a capsule.
