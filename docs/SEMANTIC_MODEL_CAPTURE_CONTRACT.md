# Semantic model capture contract

This contract defines the exact metadata FLUX needs to prove semantic bone and
hitbox mappings for one observed model without changing the protected offset
pipeline or silently guessing bone indices.

The artifact is validation input only. It is not a runtime offset source.

## Required provenance

Each capture must identify the exact observed build and model:

```json
{
  "schema_version": 1,
  "game": "cs2",
  "source_build_number": 14201,
  "steam_build_id": "27215354",
  "model": {
    "name": "<exact model/resource name>",
    "bone_count": 0
  }
}
```

When available, retain the current module fingerprint/provenance beside the
capture. Do not copy addresses or hidden fallback values into this document.

## Bone table

Record every observed bone in source-index order:

```json
{
  "bones": [
    {
      "index": 0,
      "name": "<exact observed bone name>",
      "parent_index": -1
    }
  ]
}
```

Rules:

- preserve exact observed names; do not rename or normalize them during capture
- indices must be unique and contiguous for the captured table
- `parent_index` must be `-1` or a valid index from the same table
- preserve the complete parent graph so cycles/out-of-range relationships can
  be rejected by the FLUX validator
- a name match is not semantic proof by itself

## Hitbox sets

Record each observed set independently:

```json
{
  "hitbox_sets": [
    {
      "id": 0,
      "name": "<exact set name if available>",
      "hitboxes": [
        {
          "id": 0,
          "name": "<exact hitbox name if available>",
          "bone_index": 0,
          "shape": "box",
          "min": [0.0, 0.0, 0.0],
          "max": [0.0, 0.0, 0.0],
          "radius": 0.0
        }
      ]
    }
  ]
}
```

Rules:

- `bone_index` must reference the captured bone table
- preserve the source shape and bounds exactly
- box bounds must be ordered and use radius `0`
- capsule radius must be finite and non-negative
- keep all hitboxes, including those that are not intended semantic targets;
  FLUX promotes only hitboxes whose bones have already passed semantic binding

## Semantic proof process

For each model:

1. capture exact bone names, indices and parents
2. define explicit accepted-name aliases for the semantic locations under test
3. require exactly one matching source bone for each required semantic
4. validate the parent/ancestor relationships
5. resolve hitboxes only after the bone binding is accepted
6. reject ambiguous names, duplicate source bindings, malformed geometry,
   invalid parents, cycles and capacity overflow
7. bind the accepted result to the observed model/build identity
8. only after separate runtime observation may the result move from candidate
   evidence to owner-runtime-validated evidence

The current C++ validation layer is:

- `Flux_DLL/src/features/esp/SemanticBones.h`
- `Flux_DLL/src/features/esp/SemanticModelValidation.h`

## Current evidence boundary

The saved generated profile currently preserves structural bridge candidates
including:

- `CSkeletonInstance.m_modelState = 0x140`
- `CModelState.m_hModel = 0xA0`
- `CModelState.bone_array = 0x80` as a derived candidate

Those values are not semantic proof. No saved artifact currently contains the
exact observed bone-name/parent table or hitbox-to-bone table required by this
contract.

The project rule remains: capture broadly, promote narrowly.
