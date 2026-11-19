#pragma once
#include "Shared/Windows/Support.h"
#include "Shared/Interfaces/IntegrationApi.h"

namespace launcher {
struct LoadedModule {std::uint64_t base=0;DWORD pid=0;std::filesystem::path dll;};
// Explicit development loading only. All writes are confined to temporary
// bootstrap buffers allocated by this loader; no game-data write API exists.
LoadedModule loadFlux(DWORD pid,const std::filesystem::path& dll,const FluxBootstrapV2& request,flux::win::Logger&);
void stopFlux(const LoadedModule&,flux::win::Logger&);
std::uint32_t exportRva(const std::filesystem::path& dll,const char* name);
}
