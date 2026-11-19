#pragma once

namespace flux {
// OS key state policy: no VK_END or keypad number is ever a shutdown shortcut.
constexpr bool shutdownShortcutActive(bool control, bool shift, bool f12) noexcept {
    return control && shift && f12;
}
}
