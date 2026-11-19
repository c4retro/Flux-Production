#pragma once
#include "MenuModel.h"
#include <cstdint>
#include <vector>

namespace flux {
struct Color { std::uint8_t r, g, b, a; bool operator==(const Color&) const = default; };
inline constexpr Color kBackground{8, 8, 10, 238};
inline constexpr Color kWhite{255, 255, 255, 255};
inline constexpr Color kDisabledText{118, 118, 118, 255};
inline constexpr Color kDivider{220, 220, 220, 130};
inline constexpr Color kUnsavedDot{230, 48, 58, 255};
inline constexpr Color kSavedDot{39, 219, 105, 255};
inline constexpr float kGlyphWidth = 10.0f;
inline constexpr float kGlyphHeight = 20.0f;
inline constexpr float kCornerRadius = 13.0f;
inline constexpr float kBorderWidth = 2.0f;
struct MenuTheme { Color border, selection; };
MenuTheme themeFor(int accentColor) noexcept;
struct DrawCommand {
    enum class Kind { Rectangle, Text, RoundedFill, RoundedOutline } kind;
    float x, y, width, height;
    Color color;
    std::string text;
    float radius = 0.0f;
    float strokeWidth = 0.0f;
    float textScale = 1.0f;
    float textSlant = 0.0f;
};
// savedProfile defaults to false in tests and on first launch.
inline constexpr std::string_view kMenuVersion = "v0.2.32";
inline constexpr std::string_view kLoadProfileHint = "Enter: load  Esc: go back  Del: remove";
inline constexpr float kLoadProfileHintScale = 0.80f;
std::vector<DrawCommand> buildMenuLayout(const MenuModel& menu, const Settings& settings, bool savedProfile = false);
}
