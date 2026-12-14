# Semantic proof plan and report

This layer turns a previously captured model artifact into deterministic semantic
evidence. It remains offline and does not read a running process.

## Inputs

The first input is a capture matching:

- `docs/SEMANTIC_MODEL_CAPTURE_CONTRACT.md`

The second input is an explicit proof plan:

```json
{
  "schema_version": 1,
  "hitbox_set_id": 0,
  "rules": [
    {
      "semantic": "head",
      "required": true,
      "aliases": ["<exact captured bone name>"]
    },
    {
      "semantic": "neck",
      "required": true,
      "aliases": ["<exact captured bone name>"]
    },
    {
      "semantic": "chest",
      "required": true,
      "aliases": ["<exact captured bone name>"]
    }
  ],
  "constraints": [
    {
      "child": "head",
      "ancestor": "neck",
      "max_hops": 2
    },
    {
      "child": "neck",
      "ancestor": "chest",
      "max_hops": 3
    }
  ]
}
```

Aliases must come from the exact captured model. Do not invent or normalize
names during proof-plan creation.

Supported semantic labels are the labels returned by
`semanticBoneName(...)`, currently:

- head, neck, chest, pelvis
- left_shoulder, left_elbow, left_hand
- right_shoulder, right_elbow, right_hand
- left_hip, left_knee, left_foot
- right_hip, right_knee, right_foot

A required semantic must resolve to exactly one source bone. An optional rule may
remain unbound. Parent constraints are checked after binding and fail closed.

## Output

A successful proof produces deterministic JSON containing:

- observed build/model identity
- selected hitbox set
- one record per requested semantic
- source index and exact source name when bound
- hitbox IDs promoted for that semantic
- `evidence_level: "capture_validated"`
- `runtime_validated: false`

The final field is deliberate. A valid capture plus a valid proof plan proves
the captured metadata is internally consistent; it does not claim a live
runtime observation.

Implementation:

- `Flux_DLL/src/features/esp/SemanticProof.h`

The project rule remains: capture broadly, promote narrowly.
