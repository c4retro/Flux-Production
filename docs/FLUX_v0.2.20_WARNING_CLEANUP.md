# FLUX v0.2.20 warning cleanup

Based on v0.2.19 menu polish source. No intended changes to runtime loading, injection, offsets, menu appearance, or Save/Load behavior.

- `Dx11Renderer.cpp`: explicit `LONG` conversions for glyph cell dimensions in `RECT` initialization (addresses two MSVC C4838 warnings). The cell dimensions are compile-time constants 20 and 40.
- `ProbeCs2.cpp`: rename inner `candidate` local to `slotEntry` (addresses MSVC C4456 shadow warning).
- `Console.h`: update outdated injector banner to v0.2.20.

## Verification
Source edit patterns checked for unique matches, archive integrity checked. Windows MSVC rebuild and runtime DLL loading **not** verified here. Previous DLL loading failure remains unresolved.
