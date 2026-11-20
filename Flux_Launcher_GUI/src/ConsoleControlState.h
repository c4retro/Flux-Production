#pragma once
// Portable policy for the four native console buttons + main Launch button.
// No Win32 dependencies: test these invariants on non-Windows CI too.
namespace flux::launcher {
enum class RunMode { None, Launch, ScanProbe };
struct ConsoleControlState {
    bool launch;
    bool console;
    bool scanProbe;
    bool stop;
    bool clear;
    bool copy;
};
constexpr ConsoleControlState consoleControls(bool busy, RunMode mode,
    bool stopEventPresent, bool stopRequested, bool hasOutput, bool consoleOpen) noexcept {
    const bool canStart = !busy;
    const bool diagnosticsRunning = busy && mode == RunMode::ScanProbe;
    return {canStart, !consoleOpen, canStart,
            diagnosticsRunning && stopEventPresent && !stopRequested,
            true, hasOutput};
}
} // namespace flux::launcher
