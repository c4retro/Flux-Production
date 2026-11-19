#pragma once
#include <cstdint>
// A normal exported bootstrap, called explicitly outside DllMain. No arbitrary
// address, process name or feature callback can be supplied by this request.
// Layout remains ABI-compatible; reserved_mode must be zero (removed test-host path).
struct FluxBootstrapV2 {
    std::uint32_t struct_size=sizeof(FluxBootstrapV2),version=2,reserved_mode=0,reserved=0;
    std::uint64_t window=0;
    wchar_t settings_path[1024]{};
    wchar_t renderer_event[128]{},frame_event[128]{},stopped_event[128]{},failed_event[128]{};
};
