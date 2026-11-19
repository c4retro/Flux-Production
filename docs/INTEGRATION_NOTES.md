# Flux v0.2.11 integration notes

Normal injector startup follows the existing CS2 DX11 loader, which uses a
CS2-only bootstrap and requires an -insecure session. The DLL's original
renderer/menu/settings logic is preserved; the former separate preview host
and its exported test hooks no longer exist. The binary bootstrap layout is
unchanged in size; the retired mode slot must be zero.

The opt-in read-only `--probe-cs2` never loads the DLL. Reports under
`<injector.exe directory>/reports/` include the observed module fingerprint.
Any candidate projection requires manual on-screen validation.
