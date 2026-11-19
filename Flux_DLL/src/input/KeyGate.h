#pragma once
#include <array>
#include <chrono>
#include <cstddef>

namespace flux {
enum class Key { Insert, Up, Down, Left, Right, Enter, End, Escape, Backspace, Space, A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z, Digit0, Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9, Delete, Count };

// Arrow keys repeat on a steady-clock schedule. Action keys remain edge-only.
class KeyGate {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    static constexpr auto initialDelay = std::chrono::milliseconds(320);
    static constexpr auto repeatInterval = std::chrono::milliseconds(60);

    bool press(Key key, bool osRepeat = false, TimePoint now = Clock::now()) noexcept {
        const auto i = static_cast<std::size_t>(key);
        if (i >= held_.size() || osRepeat || held_[i]) return false;
        held_[i] = true;
        nextRepeat_[i] = canRepeat(key) ? now + initialDelay : TimePoint::max();
        return true;
    }
    // One action maximum per frame; late frames never burst to catch up.
    bool repeat(Key key, TimePoint now = Clock::now()) noexcept {
        const auto i = static_cast<std::size_t>(key);
        if (i >= held_.size() || !canRepeat(key) || !held_[i] || now < nextRepeat_[i]) return false;
        nextRepeat_[i] = now + repeatInterval;
        return true;
    }
    void release(Key key) noexcept {
        const auto i = static_cast<std::size_t>(key);
        if (i < held_.size()) { held_[i] = false; nextRepeat_[i] = TimePoint::max(); }
    }
    // Focus gain must not trigger a physically held key until it is released.
    void prime(Key key) noexcept {
        const auto i = static_cast<std::size_t>(key);
        if (i < held_.size()) { held_[i] = true; nextRepeat_[i] = TimePoint::max(); }
    }
    void reset() noexcept {
        held_.fill(false);
        nextRepeat_.fill(TimePoint::max());
    }
private:
    static constexpr bool canRepeat(Key key) noexcept {
        return key == Key::Up || key == Key::Down || key == Key::Left || key == Key::Right
            || key == Key::Backspace;
    }
    std::array<bool, static_cast<std::size_t>(Key::Count)> held_{};
    std::array<TimePoint, static_cast<std::size_t>(Key::Count)> nextRepeat_{};
};
}
