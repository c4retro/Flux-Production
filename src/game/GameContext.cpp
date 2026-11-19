#include "GameContext.h"
#include <limits>

namespace flux::game {
bool checkedAdd(std::uint64_t base, std::uint64_t offset, std::uint64_t& output) noexcept {
    if (offset > (std::numeric_limits<std::uint64_t>::max)() - base) return false;
    output = base + offset; return true;
}
bool userAddress(std::uint64_t address, std::size_t bytes) noexcept {
    std::uint64_t end = 0;
    return bytes != 0 && address >= 0x10000 && checkedAdd(address, bytes - 1, end) && end <= 0x00007fffffffffffULL;
}
}
