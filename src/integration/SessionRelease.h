#pragma once
#include "Shared/Interfaces/FluxApi.h"
// Internal only: integration must stop callbacks and own its render mutex.
// It rejects single-threaded D3D devices before using this final release path.
void FluxReleaseQuiescentSession(FluxHandle handle) noexcept;
