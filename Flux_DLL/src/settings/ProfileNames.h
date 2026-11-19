#pragma once
#include <cstddef>
#include <string>
#include <string_view>

namespace flux {
inline constexpr std::size_t kMaxProfileNameLength = 32;

// Begin each Save Profile operation with a blank field, not a placeholder name.
inline void beginProfileNameEdit(std::string& name) noexcept { name.clear(); }

inline char lowercaseAscii(char value) noexcept {
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value - 'A' + 'a') : value;
}

inline std::string lowercaseProfileName(std::string_view name) {
    std::string result;
    result.reserve(name.size());
    for (const char character : name) result.push_back(lowercaseAscii(character));
    return result;
}

// The runtime routes A-Z keyboard events through this helper. Only lowercase
// letters go into newly typed profile names, regardless of Shift/Caps Lock.
inline void appendProfileLetter(std::string& name, std::size_t letterIndex) {
    if (letterIndex < 26 && name.size() < kMaxProfileNameLength)
        name.push_back(static_cast<char>('a' + letterIndex));
}
} // namespace flux
