// Portable regression tests for the GUI action policy (no Windows SDK needed).
#include "Flux_Launcher_GUI/src/ConsoleControlState.h"
#include <iostream>
using flux::launcher::RunMode;
using flux::launcher::consoleControls;
using flux::launcher::ConsoleControlState;

constexpr bool idle = [] {
    auto s = consoleControls(false, RunMode::None, false, false, false, false);
    return s.launch && s.console && s.scanProbe && !s.stop && s.clear && !s.copy;
}();
constexpr bool probe = [] {
    auto s = consoleControls(true, RunMode::ScanProbe, true, false, true, false);
    return !s.launch && !s.scanProbe && s.stop && s.clear && s.copy;
}();
constexpr bool launch = [] {
    auto s = consoleControls(true, RunMode::Launch, false, false, true, false);
    return !s.launch && !s.scanProbe && !s.stop;
}();
constexpr bool stopPending = [] {
    auto s = consoleControls(true, RunMode::ScanProbe, true, true, true, false);
    return !s.launch && !s.scanProbe && !s.stop;
}();
constexpr bool stopNeedsEvent = [] {
    auto s = consoleControls(true, RunMode::ScanProbe, false, false, true, false);
    return !s.stop;
}();
constexpr bool afterExit = [] {
    auto s = consoleControls(false, RunMode::None, false, false, true, false);
    return s.launch && s.scanProbe && !s.stop && s.copy;
}();
constexpr bool clearAvailable = [] {
    auto s = consoleControls(true, RunMode::ScanProbe, true, false, false, false);
    return s.clear && !s.copy;
}();
constexpr bool consoleOpenDisablesButton = [] {
    auto s = consoleControls(false, RunMode::None, false, false, false, true);
    return !s.console && s.launch && s.scanProbe;
}();
constexpr bool consoleClosedDuringProbeReenablesButton = [] {
    auto s = consoleControls(true, RunMode::ScanProbe, true, false, true, false);
    return s.console && !s.scanProbe && !s.launch;
}();

static_assert(idle);
static_assert(probe);
static_assert(launch);
static_assert(stopPending);
static_assert(stopNeedsEvent);
static_assert(afterExit);
static_assert(clearAvailable);
static_assert(consoleOpenDisablesButton);
static_assert(consoleClosedDuringProbeReenablesButton);

int main() {
    int failures = 0;
    auto check = [&](const char* name, bool passed) {
        std::cout << (passed ? "PASS " : "FAIL ") << name << '\n';
        if (!passed) ++failures;
    };
    check("idle_has_scan_probe_start_button", idle);
    check("scan_probe_disables_launch", probe);
    check("launch_disables_diagnostics", launch);
    check("stop_becomes_disabled_after_request", stopPending);
    check("stop_not_available_without_child_event", stopNeedsEvent);
    check("completion_reenables_start_buttons", afterExit);
    check("clear_always_available_copy_needs_output", clearAvailable);
    check("console_button_disabled_while_window_open", consoleOpenDisablesButton);
    check("console_button_reenabled_after_close_even_during_probe", consoleClosedDuringProbeReenablesButton);
    std::cout << "RESULT " << (9 - failures) << " passed, " << failures << " failed\n";
    return failures ? 1 : 0;
}
