#pragma once
#include "Shared/Windows/Support.h"
#include <vector>

struct ObservedProcess { DWORD pid; bool visibleWindow = false; };
// Snapshot and top-level window enumeration only. Never opens a game handle.
std::vector<ObservedProcess> observeCs2();
