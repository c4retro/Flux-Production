#pragma once
#include "GameVersion.h"
#include <cstddef>
#include <span>

namespace flux::game {
// Deliberately no write method. The caller controls snapshot lifetime.
class ReadOnlyMemory {
public:
    virtual ~ReadOnlyMemory() = default;
    virtual bool readable(std::uint64_t address, std::size_t bytes) const noexcept = 0;
    virtual bool read(std::uint64_t address, std::span<std::byte> output) const noexcept = 0;
};
struct GameContext {
    GameVersion version;
    const ReadOnlyMemory* memory = nullptr;
};
bool checkedAdd(std::uint64_t base, std::uint64_t offset, std::uint64_t& output) noexcept;
bool userAddress(std::uint64_t address, std::size_t bytes = 1) noexcept;
}
