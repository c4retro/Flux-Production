#pragma once
// Portable policy for the five native console buttons + main Launch button.
// No Win32 dependencies: test these invariants on non-Windows CI too.
namespace flux::launcher {
enum class RunMode { None, Launch, Probe, Diagnosis };
struct ConsoleControlState {
    bool launch;
    bool console;
    bool probe;
    bool diagnosis;
    bool stop;
    bool clear;
    bool copy;
};
constexpr ConsoleControlState consoleControls(bool busy, RunMode mode,
    bool stopEventPresent, bool stopRequested, bool hasOutput, bool consoleOpen) noexcept {
    const bool canStart = !busy;
    const bool diagnosticsRunning = busy && (mode == RunMode::Probe || mode == RunMode::Diagnosis);
    return {canStart, !consoleOpen, canStart, canStart,
            diagnosticsRunning && stopEventPresent && !stopRequested,
            true, hasOutput};
}
} // namespace flux::launcher
