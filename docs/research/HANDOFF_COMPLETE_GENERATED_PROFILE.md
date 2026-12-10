# Complete generated offset profile support

Branch: `feature/complete-offset-profile`

This branch is a companion to `c4retro/Cs2Dumper:feature/flux-profile-complete`.

## Why this exists

The native dumper now replaces the old unresolved `Navigation.navmesh` placeholder
with a real `Navigation.NavSystem001` module-RVA candidate from
`navsystem.dll`. FLUX therefore needs to include `navsystem.dll` in its
read-only module snapshot so the normal OffsetManager can resolve/preflight that
candidate.

## Runtime change

`src/game/WindowsGameContext.cpp` now observes:

- `client.dll`
- `engine2.dll`
- `navsystem.dll`
- the existing DX11/Vulkan renderer modules

The navsystem module receives PE metadata and an on-disk SHA256 fingerprint, just
like the two required build-identity DLLs. The global compatibility gate remains
unchanged: Steam build ID plus client.dll and engine2.dll are still the required
Exact-build gate.

Individual `Navigation.NavSystem001` use remains subject to OffsetManager's normal
address bounds, readability and semantic-proof requirements. Merely finding the
module/interface does not make it verified.

## CModelState bone array

No FLUX runtime special case is needed. The native dumper emits
`CModelState.bone_array = 0x80` as an `unverified` derived field candidate only
when its live SchemaSystem pass found `CSkeletonInstance.m_modelState`. FLUX
continues to require an explicit object instance and semantic proof before a field
offset can be returned as verified.

## Validation boundary

Portable serialization + FLUX parser tests pass for a synthetic profile containing
65 offsets and 3 signatures, including the bone-array and NavSystem001 candidates.
A Windows/MSVC live CS2 run is still required to confirm the native dumper finds
`NavSystem001` on the installed build.
