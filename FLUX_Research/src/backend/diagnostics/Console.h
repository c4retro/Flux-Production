#pragma once
#include "Shared/Windows/Support.h"
#include <conio.h>
#include <iostream>
#include <algorithm>
#include <array>
#include <iomanip>
#include <sstream>
#include <string_view>

namespace launcher {
inline HANDLE cancelHandle = nullptr;
inline BOOL WINAPI consoleHandler(DWORD code) {
    if (code == CTRL_C_EVENT || code == CTRL_BREAK_EVENT) { if (cancelHandle) SetEvent(cancelHandle); return TRUE; }
    return FALSE;
}

// All console customization is best-effort. Modern Windows Terminal/ConPTY
// may own the viewport and ignore classic console resize APIs. Never abort
// the loader on a display-setting failure.
class ConsoleView {
public:
    static constexpr SHORT preferredColumns = 94;
    static constexpr SHORT preferredRows = 32;
    static void configure() noexcept {
        SetConsoleTitleW(L"FLUX Research | v0.2.59 | Counter-Strike 2");
        const HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
        if (!handle || handle == INVALID_HANDLE_VALUE) return;
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if (!GetConsoleScreenBufferInfo(handle, &info)) {
            std::cout << std::unitbuf;
            std::cerr << std::unitbuf;
            return; // redirected output: flush continuously for the GUI console
        }
        const COORD largest = GetLargestConsoleWindowSize(handle);
        if (largest.X < 40 || largest.Y < 12) return;
        const SHORT width = (std::min)(preferredColumns, largest.X);
        const SHORT height = (std::min)(preferredRows, largest.Y);
        const SHORT desiredBuffer = (std::max)(static_cast<SHORT>(900), info.dwSize.Y);

        // Windows refuses a buffer smaller than the current viewport. Shrink
        // the viewport first, then resize the buffer, then expand it again.
        SMALL_RECT first{0, 0,
            (std::min)(static_cast<SHORT>(info.srWindow.Right - info.srWindow.Left), static_cast<SHORT>(width - 1)),
            (std::min)(static_cast<SHORT>(info.srWindow.Bottom - info.srWindow.Top), static_cast<SHORT>(height - 1))};
        if (!SetConsoleWindowInfo(handle, TRUE, &first)) return;
        const COORD buffer{width, (std::max)(desiredBuffer, height)};
        if (!SetConsoleScreenBufferSize(handle, buffer)) return;
        SMALL_RECT finalRect{0, 0, static_cast<SHORT>(width - 1), static_cast<SHORT>(height - 1)};
        (void)SetConsoleWindowInfo(handle, TRUE, &finalRect);
        // Avoid Win32 window positioning/foreground calls: they can interfere
        // with CS2 focus and have no reliable meaning under Windows Terminal.
    }
};

enum class Tone { Normal, Muted, Success, Warning, Error };
inline WORD colorAttribute(Tone tone) noexcept {
    switch (tone) {
    case Tone::Muted: return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    case Tone::Success: return FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    case Tone::Warning: return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    case Tone::Error: return FOREGROUND_RED | FOREGROUND_INTENSITY;
    default: return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
    }
}
inline void colored(const std::string& line, Tone tone = Tone::Normal) {
    const HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO current{};
    const bool console = handle && handle != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(handle, &current);
    if (console) (void)SetConsoleTextAttribute(handle, colorAttribute(tone));
    if (!console && handle && handle != INVALID_HANDLE_VALUE) {
        // A GUI-subsystem backend has no console, even though the parent GUI
        // explicitly attaches an inheritable stdout pipe. WriteFile keeps
        // diagnostics reliable without depending on CRT stdout attachment.
        const std::string bytes = line + '\n';
        DWORD written = 0;
        if (WriteFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()),
                      &written, nullptr) && written == bytes.size()) return;
    }
    std::cout << line << '\n';
    if (console) (void)SetConsoleTextAttribute(handle, current.wAttributes);
}
inline int consoleWidth() noexcept {
    CONSOLE_SCREEN_BUFFER_INFO info{};
    const HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (handle && handle != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(handle, &info))
        return (std::max)(40, static_cast<int>(info.srWindow.Right - info.srWindow.Left + 1));
    return ConsoleView::preferredColumns;
}
// Never wrap the console with giant paths or SHA-256 hashes. Those details are
// preserved verbatim in the logfile and JSON report instead.
inline void displayLine(std::string_view message, Tone tone = Tone::Normal) {
    const int width = consoleWidth();
    const int limit = (std::max)(35, width - 1);
    while (message.size() > static_cast<std::size_t>(limit)) {
        std::size_t cut = message.rfind(' ', static_cast<std::size_t>(limit));
        if (cut == std::string_view::npos || cut < static_cast<std::size_t>(limit / 2)) cut = static_cast<std::size_t>(limit);
        colored(std::string(message.substr(0, cut)), tone);
        message.remove_prefix(cut);
        while (!message.empty() && message.front() == ' ') message.remove_prefix(1);
    }
    colored(std::string(message), tone);
}
inline void banner() {
    colored("");
    colored("  [ F L U X ]");
    colored("  VERSION 0.2.59", Tone::Muted);
    colored("  ----------------------------------------------------------------", Tone::Muted);
    colored("  COUNTER-STRIKE 2");
    colored("");
}

class Cancellation {
public:
    // The GUI may supply an inheritable event handle to permit clean Stop
    // without a console window. All existing console/Q/Esc cancellation works.
    explicit Cancellation(HANDLE inheritedEvent = nullptr)
        : event_(inheritedEvent ? inheritedEvent : CreateEventW(nullptr, TRUE, FALSE, nullptr)) {
        if (!event_) throw std::runtime_error(flux::win::win32Error("CreateEventW(cancel)", GetLastError()));
        if (WaitForSingleObject(event_.get(), 0) == WAIT_FAILED)
            throw std::runtime_error("invalid inherited diagnostic cancellation event");
        cancelHandle = event_.get();
        if (!SetConsoleCtrlHandler(consoleHandler, TRUE)) { cancelHandle = nullptr; throw std::runtime_error(flux::win::win32Error("SetConsoleCtrlHandler", GetLastError())); }
    }
    ~Cancellation() { SetConsoleCtrlHandler(consoleHandler, FALSE); cancelHandle = nullptr; }
    HANDLE handle() const noexcept { return event_.get(); }
    bool requested() {
        DWORD inputMode = 0;
        const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
        // _kbhit is only valid with an actual console input buffer; GUI pipe launches
        // deliberately redirect stdin to NUL while collecting stdout/stderr.
        while (input && input != INVALID_HANDLE_VALUE && GetConsoleMode(input, &inputMode) && _kbhit()) {
            const int ch = _getch();
            if (ch == 0 || ch == 0xe0) { (void)_getch(); continue; }
            if (ch == 27 || ch == 'q' || ch == 'Q') SetEvent(event_.get());
            else lastKey_ = ch;
        }
        return WaitForSingleObject(event_.get(), 0) == WAIT_OBJECT_0;
    }
    int takeKey() noexcept { const int result = lastKey_; lastKey_ = -1; return result; }
private:
    flux::win::UniqueHandle event_;
    int lastKey_ = -1;
};
inline void status(flux::win::Logger& log, const std::string& text, Tone tone = Tone::Normal) {
    displayLine(text, tone);
    log.write(text);
}
inline std::string clipped(std::string_view input, std::size_t length) {
    if (input.size() <= length) return std::string(input);
    if (length < 4) return std::string(input.substr(0, length));
    return std::string(input.substr(0, length - 3)) + "...";
}
inline std::string hexValue(std::uint64_t value) {
    std::ostringstream out; out << "0x" << std::uppercase << std::hex << value; return out.str();
}
inline void offsetHeading() {
    colored("");
    colored("  [ OFFSET DIAGNOSTICS ]");
    colored("  NAME                         VALUE           MODULE         STATUS", Tone::Muted);
    colored("  -----------------------------------------------------------------------------", Tone::Muted);
}
inline void offsetRow(std::string_view name, const std::string& value,
                      std::string_view module, std::string_view state, Tone tone) {
    std::ostringstream line;
    line << "  " << std::left << std::setw(28) << clipped(name, 28)
         << ' ' << std::setw(15) << clipped(value, 15)
         << ' ' << std::setw(14) << clipped(module, 14)
         << ' ' << state;
    displayLine(line.str(), tone);
}
} // namespace launcher
