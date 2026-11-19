# Signature report - Flux v0.2

**Verified CS2 signatures: 0. Actual game matching: NOT TESTED.**
Three simple upstream RIP captures were translated into an explicit byte/mask
format. They originate from a2x/cs2-dumper commit
`cb01076744f3554324d76b7a4830f0fcdfde95fb`, retrieved 2026-11-13:

https://raw.githubusercontent.com/a2x/cs2-dumper/cb01076744f3554324d76b7a4830f0fcdfde95fb/src/analysis/offsets.rs

The source snapshot reports engine build 14197; installed Steam build and
module fingerprints are unknown. These patterns are candidates, not assurances
of compatibility across updates. Verification dates are null/not performed.

## Candidates

All use `client.dll`, executable `.text` snapshot, expected result
`module_address`, signed little-endian disp32 at byte 3, instruction length 7,
addend 0. The result is an address in the module, not an automatically
dereferenced pointer or approved game-data definition.

| Definition | Pattern | Mask | Status |
| --- | --- | --- | --- |
| dwLocalPlayerController | `48 8B 05 ?? ?? ?? ?? 41 89 BE` | `xxx????xxx` | unverified |
| dwViewMatrix | `48 8D 0D ?? ?? ?? ?? 48 C1 E0 06` | `xxx????xxxx` | unverified |
| dwGameEntitySystem | `48 8B 1D ?? ?? ?? ?? 48 89 1D ?? ?? ?? ?? 4C 63 B3` | `xxx????xxx????xxx` | unverified |

The upstream pelite `${'}` captures were interpreted as the signed RIP target
of the initial seven-byte instruction. Complex callback-derived patterns,
including the pawn/input-derived values, were not translated or guessed.
The copied Rust source and its SHA256 are retained under `docs/research/`.

## Scanner contract

`src/game/SignatureScanner.*` accepts only a bounded copied byte span plus
snapshot and module bounds. It never traverses a process or arbitrary pointer.
The Windows adapter explicitly copies a named executable PE section through
the read-only memory interface. No stealth scanning or bypass is implemented.

- Tokens are two-digit hex bytes or `?`/`??`; optional mask uses `x`/`?` and
  must agree with tokens. Empty/all-wildcard/oversized patterns are rejected.
- Exactly one match is required. None is `NotFound`; multiple is `Ambiguous`.
  No first-match fallback or guessed address is selected.
- Direct match and signed RIP-relative disp32 resolution are supported.
  Displacement/instruction reads must fit the snapshot; arithmetic must not
  overflow/underflow and the result must be a canonical Windows user address.
- The snapshot and result must lie in the supplied module bounds. A code
  result must also lie in the executable snapshot. No automatic dereference.
- Maximum pattern size is 512 bytes; maximum snapshot is 128 MiB. PE sections
  must be executable, in-image and readable; partial snapshots are rejected.

`--diagnose-cs2 --scan-signatures` is an explicit read-only research operation.
Results are written as candidate addresses with `verified: false`. Neither
a match nor the upstream public listing updates offsets or enables features.
The shipped offset profile is unbound to the installed game; this is reported
separately from whether a section pattern can produce a candidate.

## Actual tests

Portable controlled buffers test token/mask validation, wildcard matching,
unique/missing/ambiguous matches, positive and negative RIP displacements,
truncated instruction reads, wrong module bounds, signed addend overflow/
underflow and missing definitions. These tests passed in the portable suite;
they are not matching against CS2 bytes. See `TEST_RESULTS_v0.2.md`.

Native PE-section reading, actual module matches, comparison with independently
verified data and update compatibility remain NOT TESTED. Re-research after
every relevant game update; no signature is assumed durable.
