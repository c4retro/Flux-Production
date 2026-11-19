#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// No threads, process access, hooks, graphics, I/O or teardown under loader lock.
// Static TLS is used for the error buffer, so thread notifications stay enabled.
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
