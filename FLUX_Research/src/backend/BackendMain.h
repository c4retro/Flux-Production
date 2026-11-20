#pragma once
// Invisible backend mode runs only after explicit --flux-engine dispatch.
// The normal user launch always opens the approved GUI.
int fluxRunBackend(int argc, wchar_t** argv);
