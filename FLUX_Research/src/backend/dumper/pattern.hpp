#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace flux {
struct Pattern {
    enum class CaptureType { Rip32, Immediate };
    struct Capture { std::size_t offset; std::size_t length; CaptureType kind; };
    std::vector<int> bytes; // -1 is wildcard
    std::vector<Capture> captures;
};
struct Match {
    std::size_t index = 0;
    std::vector<std::uint32_t> saved;
};
Pattern parse_pattern(const std::string& description);
std::vector<Match> scan_pattern(const std::vector<std::uint8_t>& data, const Pattern& pattern,
                                std::uint64_t section_rva, std::size_t max_matches = 4);
}
