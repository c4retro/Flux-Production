#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace flux::game {
struct Pattern { std::vector<std::uint8_t> bytes; std::string mask; };
enum class ResolutionMethod { MatchAddress, RipRelative32 };
struct Signature {
    std::string name, module, pattern, mask;
    std::string expectedType = "module_address", section = ".text";
    ResolutionMethod method = ResolutionMethod::MatchAddress;
    std::uint32_t displacementOffset = 0, instructionSize = 0;
    std::int64_t addend = 0;
    std::string sourceUrl, sourceRevision;
};
enum class ScanStatus { Resolved, Missing, InvalidPattern, NotFound, Ambiguous, InvalidResolution };
struct ScanResult { ScanStatus status; std::uint64_t address = 0; std::string reason; };
struct AddressRange {std::uint64_t base, size;};
bool parsePattern(const std::string& text, const std::string& mask, Pattern& output, std::string& error);
// Exact bytes and ?? tokens; optional x/? mask must agree with every token.
// Scans only the supplied bounded snapshot, never a process or arbitrary pointer.
ScanResult resolveSignature(std::span<const std::byte> bytes, std::uint64_t snapshotBase, const Signature& signature, AddressRange module);
}
