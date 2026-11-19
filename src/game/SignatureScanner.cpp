#include "SignatureScanner.h"
#include "GameContext.h"
#include <charconv>
#include <limits>
#include <sstream>

namespace flux::game {
bool parsePattern(const std::string& text, const std::string& mask, Pattern& output, std::string& error) {
    Pattern result; std::istringstream input(text); std::string token;
    while (input >> token) {
        if (result.bytes.size() == 512) { error = "pattern exceeds 512 bytes"; return false; }
        if (token == "??" || token == "?") { result.bytes.push_back(0); result.mask += '?'; }
        else {
            unsigned value = 0;
            const auto parsed = std::from_chars(token.data(), token.data() + token.size(), value, 16);
            if (token.size() != 2 || parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size() || value > 255) { error = "invalid hex/wildcard token"; return false; }
            result.bytes.push_back(static_cast<std::uint8_t>(value)); result.mask += 'x';
        }
    }
    if (result.bytes.empty()) { error = "missing pattern"; return false; }
    if (result.mask.find('x') == std::string::npos) { error = "all-wildcard pattern is not selective"; return false; }
    if (!mask.empty() && mask != result.mask) { error = "explicit mask must agree with pattern tokens"; return false; }
    output = std::move(result); error.clear(); return true;
}
ScanResult resolveSignature(std::span<const std::byte> bytes, std::uint64_t base, const Signature& signature, AddressRange module) {
    if (signature.pattern.empty()) return {ScanStatus::Missing, 0, "no researched pattern available"};
    Pattern pattern; std::string why;
    if (!parsePattern(signature.pattern, signature.mask, pattern, why)) return {ScanStatus::InvalidPattern, 0, why};
    if (bytes.size() > 128U * 1024U * 1024U || !userAddress(base, bytes.size())) return {ScanStatus::InvalidResolution, 0, "invalid snapshot range"};
    if(!userAddress(module.base,static_cast<std::size_t>(module.size)) || base<module.base || base-module.base>=module.size || bytes.size()>module.size-(base-module.base))return {ScanStatus::InvalidResolution,0,"snapshot is outside supplied module bounds"};
    if (pattern.bytes.size() > bytes.size()) return {ScanStatus::NotFound, 0, "pattern longer than snapshot"};
    std::size_t match = 0; bool found = false;
    for (std::size_t i = 0; i <= bytes.size() - pattern.bytes.size(); ++i) {
        bool equal = true;
        for (std::size_t j = 0; j < pattern.bytes.size(); ++j) {
            if (pattern.mask[j] == 'x' && std::to_integer<std::uint8_t>(bytes[i+j]) != pattern.bytes[j]) { equal = false; break; }
        }
        if (equal) { if (found) return {ScanStatus::Ambiguous, 0, "multiple matches; no address selected"}; match = i; found = true; }
    }
    if (!found) return {ScanStatus::NotFound, 0, "no match in supplied section snapshot"};
    std::uint64_t address = 0;
    if (!checkedAdd(base, match, address)) return {ScanStatus::InvalidResolution, 0, "match address overflow"};
    auto addSigned = [](std::uint64_t start, std::int64_t offset, std::uint64_t& out) {
        if (offset >= 0) return checkedAdd(start, static_cast<std::uint64_t>(offset), out);
        const auto magnitude = static_cast<std::uint64_t>(-(offset + 1)) + 1;
        if (start < magnitude) return false;
        out = start - magnitude; return true;
    };
    if (signature.method == ResolutionMethod::RipRelative32) {
        const auto displacement = static_cast<std::size_t>(signature.displacementOffset);
        const auto instruction = static_cast<std::size_t>(signature.instructionSize);
        if (instruction < 4 || displacement > instruction - 4 || instruction > bytes.size()-match) return {ScanStatus::InvalidResolution, 0, "RIP displacement/instruction outside snapshot"};
        std::uint32_t raw = 0;
        for (std::size_t j = 0; j < 4; ++j) raw |= static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[match+displacement+j])) << (j*8);
        const std::int64_t relative = raw <= 0x7fffffffU ? static_cast<std::int64_t>(raw) : static_cast<std::int64_t>(raw) - 0x100000000LL;
        if (!checkedAdd(address, instruction, address) || !addSigned(address, relative, address)) return {ScanStatus::InvalidResolution, 0, "RIP address overflow/underflow"};
    }
    if (!addSigned(address, signature.addend, address) || !userAddress(address)) return {ScanStatus::InvalidResolution, 0, "result is not a canonical Windows user address"};
    if(address<module.base||address-module.base>=module.size)return {ScanStatus::InvalidResolution,0,"resolved address is outside expected module"};
    if(signature.expectedType=="code_address"&&(address<base||address-base>=bytes.size()))return {ScanStatus::InvalidResolution,0,"code target is outside executable snapshot"};
    return {ScanStatus::Resolved, address, "unique candidate resolved; not semantic or build verification"};
}
}
