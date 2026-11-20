// FLUX Launcher v0.2.41b
// Compact, native Windows UI matched to the user's approved simple mockup.
// The same GUI executable hosts the existing loader/diagnostic engine in a hidden worker mode.
// No example offsets or fake success messages are displayed.
// WIN32_LEAN_AND_MEAN and NOMINMAX are already defined in Flux.Common.props.
#include "ConsoleControlState.h"
#include "backend/BackendMain.h"
#include "backend/process/ProcessObserver.h"
#include <windows.h>
#include <windowsx.h> // GET_X_LPARAM / GET_Y_LPARAM for custom dark scrollbar dragging
#include <shellapi.h> // CommandLineToArgvW for hidden worker-mode dispatch
#include <objidl.h>           // GDI+ prerequisite for MSVC
#include <gdiplus.h>
#include <dwmapi.h>
#include <commctrl.h>
#include <unordered_set>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "advapi32.lib")

namespace {
constexpr UINT kOutputAvailable = WM_APP + 1;
constexpr UINT kProcessFinished = WM_APP + 2;
constexpr UINT kRestoreDarkScrollbars = WM_APP + 3;
constexpr int kLaunchId = 101;
constexpr int kConsoleId = 102;
constexpr int kScanProbeId = 201;
constexpr int kStopId = 203;
constexpr int kClearId = 204;
constexpr int kCopyId = 205;
using flux::launcher::RunMode;
constexpr wchar_t kMainClass[] = L"FluxResearchHiddenHostV0259";
constexpr wchar_t kConsoleClass[] = L"FluxResearchV0259";
constexpr wchar_t kScrollClass[] = L"FluxConsoleDarkScrollbarV0241";
constexpr wchar_t kVersion[] = L"v0.2.59.2";
constexpr int kMainClientW = 398;
constexpr int kMainClientH = 436;
constexpr int kConsoleClientW = 568;
constexpr int kConsoleClientH = 480;
// Keep the approved geometry. Palette follows the Windows app light/dark setting.
COLORREF gSurfaceColor = RGB(248, 249, 252);
COLORREF gFooterColor = RGB(35, 35, 38);
bool gDark = false;
std::unordered_set<HWND> gHoveredButtons;
HWND gDraggedScroll = nullptr;
int gDragGrabOffset = 0;
constexpr COLORREF kWhite = RGB(242, 243, 246);
constexpr COLORREF kRed = RGB(232, 13, 38);
constexpr COLORREF kBlack = RGB(5, 6, 9);

HWND gMain = nullptr;
HWND gConsole = nullptr;
HWND gConsoleEdit = nullptr;
HWND gVerticalScroll = nullptr;
HWND gHorizontalScroll = nullptr;
HWND gScrollCorner = nullptr;
HWND gLaunchButton = nullptr;
HWND gConsoleButton = nullptr;
HWND gScanProbeButton = nullptr;
HWND gStopButton = nullptr;
HWND gClearButton = nullptr;
HWND gCopyButton = nullptr;
HANDLE gStopEvent = nullptr; // Parent's copy. Child inherits a separate handle reference.
RunMode gActiveMode = RunMode::None;
bool gStopRequested = false;
HFONT gUiFont = nullptr;
HFONT gMonoFont = nullptr;
HFONT gSmallMonoFont = nullptr;
HBRUSH gSilverBrush = nullptr;
HBRUSH gBlackBrush = nullptr;
std::unique_ptr<Gdiplus::Image> gLogo;
std::atomic<bool> gRunning{false};
std::thread gReader;
std::mutex gPendingMutex;
std::wstring gPending;
std::wstring gLog;
std::wstring gState = L"Console ready";
bool gLoadedConfirmed = false;
DWORD gLastExitCode = 0;

// Native Windows 11 owns the frame, caption buttons, activation state and
// rounded window corners. Only the client background / action buttons are
// drawn to match the OS' Fluent light/dark palette, not a Windows 7 skin.
void applyNativeFrame(HWND window) {
    // Values 20 and 33 are documented as DWMWA_USE_IMMERSIVE_DARK_MODE and
    // DWMWA_WINDOW_CORNER_PREFERENCE (Windows 11 SDK). Earlier Windows simply
    // ignore unsupported requests and retain their own frame rendering.
    constexpr auto darkAttr = static_cast<DWMWINDOWATTRIBUTE>(20);
    constexpr auto cornerAttr = static_cast<DWMWINDOWATTRIBUTE>(33);
    BOOL dark = gDark ? TRUE : FALSE;
    const DWORD round = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(window, darkAttr, &dark, sizeof(dark));
    DwmSetWindowAttribute(window, cornerAttr, &round, sizeof(round));
}

bool isWindowsDarkMode() {
    DWORD appsUseLightTheme = 1;
    DWORD size = sizeof(appsUseLightTheme);
    // Windows apps may use a different mode from the taskbar/system shell.
    const LSTATUS status = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD,
        nullptr, &appsUseLightTheme, &size);
    return status == ERROR_SUCCESS && appsUseLightTheme == 0;
}

void refreshWindowsPalette() {
    gDark = isWindowsDarkMode();
    gSurfaceColor = gDark ? RGB(32, 32, 32) : RGB(248, 249, 252);
    gFooterColor = gDark ? RGB(237, 237, 237) : RGB(34, 34, 37);
    if (gSilverBrush) DeleteObject(gSilverBrush);
    gSilverBrush = CreateSolidBrush(gSurfaceColor);
    if (gMain) {
        applyNativeFrame(gMain);
        InvalidateRect(gMain, nullptr, TRUE);
    }
    if (gConsole) {
        applyNativeFrame(gConsole);
        InvalidateRect(gConsole, nullptr, TRUE);
    }
    for (HWND button : {gLaunchButton, gConsoleButton, gScanProbeButton,
                         gStopButton, gClearButton, gCopyButton}) {
        if (button) InvalidateRect(button, nullptr, TRUE);
    }
}

Gdiplus::Color gdiColor(COLORREF c) {
    return Gdiplus::Color(255, GetRValue(c), GetGValue(c), GetBValue(c));
}

void roundedPath(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float radius) {
    float d = radius * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void drawWindows11Button(DRAWITEMSTRUCT* item) {
    if (!item || item->CtlType != ODT_BUTTON) return;
    HDC dc = item->hDC;
    const RECT r = item->rcItem;
    const bool disabled = (item->itemState & ODS_DISABLED) != 0;
    const bool pressed = (item->itemState & ODS_SELECTED) != 0;
    const bool focused = (item->itemState & ODS_FOCUS) != 0;
    const bool hovered = gHoveredButtons.count(item->hwndItem) > 0 && !disabled;
    const COLORREF bg = disabled ? (gDark ? RGB(41, 41, 41) : RGB(240, 241, 243))
        : pressed ? (gDark ? RGB(66, 66, 66) : RGB(225, 229, 233))
        : hovered ? (gDark ? RGB(59, 59, 59) : RGB(248, 249, 251))
        : (gDark ? RGB(50, 50, 50) : RGB(255, 255, 255));
    const COLORREF border = focused && !disabled ? RGB(0, 103, 192)
        : (gDark ? RGB(87, 87, 87) : RGB(207, 211, 216));
    const COLORREF foreground = disabled ? (gDark ? RGB(116, 116, 116) : RGB(151, 153, 156))
        : (gDark ? RGB(248, 248, 248) : RGB(28, 28, 30));
    FillRect(dc, &r, gSilverBrush);
    {
        // Do not mix GDI DrawText with a live GDI+ Graphics(dc) instance.
        Gdiplus::Graphics graphics(dc);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const float w = static_cast<float>(r.right - r.left);
        const float h = static_cast<float>(r.bottom - r.top);
        Gdiplus::GraphicsPath shape;
        roundedPath(shape, r.left + 1.5f, r.top + 1.5f, w - 3.0f, h - 3.0f, 8.0f);
        Gdiplus::SolidBrush background(gdiColor(bg));
        Gdiplus::Pen outline(gdiColor(border), focused ? 1.6f : 1.0f);
        graphics.FillPath(&background, &shape);
        graphics.DrawPath(&outline, &shape);
    }
    wchar_t caption[96]{};
    GetWindowTextW(item->hwndItem, caption, 96);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, foreground);
    HGDIOBJ oldFont = SelectObject(dc, gUiFont);
    RECT labelBounds = r;
    DrawTextW(dc, caption, -1, &labelBounds,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

LRESULT CALLBACK fluentButtonProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp,
                                   UINT_PTR, DWORD_PTR) {
    if (message == WM_MOUSEMOVE) {
        if (!gHoveredButtons.count(hwnd)) {
            gHoveredButtons.insert(hwnd);
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&track);
            InvalidateRect(hwnd, nullptr, TRUE);
        }
    } else if (message == WM_MOUSELEAVE) {
        gHoveredButtons.erase(hwnd);
        InvalidateRect(hwnd, nullptr, TRUE);
    } else if (message == WM_NCDESTROY) {
        gHoveredButtons.erase(hwnd);
        RemoveWindowSubclass(hwnd, fluentButtonProc, 1);
    }
    return DefSubclassProc(hwnd, message, wp, lp);
}

void applyFluentButton(HWND button) {
    if (!button) return;
    SetWindowSubclass(button, fluentButtonProc, 1, 0);
    SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(gUiFont), TRUE);
}

// The console is deliberately black even when Windows is in light mode.
// Plain EDIT non-client scrollbars do not reliably inherit the dark theme.
// Keep the EDIT scrollbars and their native scroll position/keyboard behavior,
// but cover their existing scrollbar pixels with slim dark-themed controls.
// This changes only scrollbar appearance, not the console edit geometry.
void refreshDarkScrollbars() {
    for (HWND bar : {gVerticalScroll, gHorizontalScroll, gScrollCorner}) {
        if (bar && IsWindow(bar)) InvalidateRect(bar, nullptr, FALSE);
    }
}

struct ScrollVisual {
    RECT track{};
    RECT thumb{};
    SCROLLINFO info{sizeof(SCROLLINFO)};
    bool enabled = false;
};

ScrollVisual scrollVisual(HWND bar, bool vertical) {
    ScrollVisual visual;
    RECT client{};
    GetClientRect(bar, &client);
    visual.track = client;
    // Visual inset, no extra layout space consumed.
    if (vertical) {
        visual.track.left += 3;
        visual.track.right -= 3;
        visual.track.top += 2;
        visual.track.bottom -= 2;
    } else {
        visual.track.left += 2;
        visual.track.right -= 2;
        visual.track.top += 3;
        visual.track.bottom -= 3;
    }
    visual.thumb = visual.track;
    if (!gConsoleEdit) return visual;
    visual.info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    if (!GetScrollInfo(gConsoleEdit, vertical ? SB_VERT : SB_HORZ, &visual.info))
        return visual;

    const int axisLength = vertical
        ? visual.track.bottom - visual.track.top
        : visual.track.right - visual.track.left;
    const int range = std::max(0, visual.info.nMax - visual.info.nMin + 1);
    const int page = static_cast<int>(visual.info.nPage);
    if (axisLength <= 0 || range <= 0 || page <= 0 || range <= page)
        return visual;

    const int thumbLength = std::clamp(
        static_cast<int>((static_cast<long long>(axisLength) * page) / range),
        std::min(20, axisLength), axisLength);
    const int movable = axisLength - thumbLength;
    const int scrollableRange = std::max(1, range - page);
    const int offset = static_cast<int>((static_cast<long long>(movable) *
        std::clamp(visual.info.nPos - visual.info.nMin, 0, scrollableRange)) /
        scrollableRange);
    if (vertical) {
        visual.thumb.top += offset;
        visual.thumb.bottom = visual.thumb.top + thumbLength;
    } else {
        visual.thumb.left += offset;
        visual.thumb.right = visual.thumb.left + thumbLength;
    }
    visual.enabled = true;
    return visual;
}

void drawDarkScrollbar(HWND window, HDC dc, bool vertical, bool corner) {
    RECT bounds{};
    GetClientRect(window, &bounds);
    const HBRUSH surface = CreateSolidBrush(RGB(20, 21, 24));
    FillRect(dc, &bounds, surface);
    DeleteObject(surface);
    if (corner) return;

    ScrollVisual visual = scrollVisual(window, vertical);
    if (!visual.enabled) return;
    const bool hovered = GetCapture() == window || gHoveredButtons.count(window) != 0;
    const COLORREF thumb = hovered ? RGB(130, 133, 139) : RGB(94, 97, 103);
    Gdiplus::Graphics graphics(dc);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath shape;
    const RECT t = visual.thumb;
    roundedPath(shape, static_cast<float>(t.left), static_cast<float>(t.top),
                static_cast<float>(t.right - t.left),
                static_cast<float>(t.bottom - t.top), 3.0f);
    Gdiplus::SolidBrush brush(gdiColor(thumb));
    graphics.FillPath(&brush, &shape);
}

void applyScrollbarStep(bool vertical, int request) {
    if (!gConsoleEdit) return;
    SendMessageW(gConsoleEdit, vertical ? WM_VSCROLL : WM_HSCROLL,
                 MAKEWPARAM(request, 0), 0);
    refreshDarkScrollbars();
}

void dragScrollbarThumb(HWND bar, bool vertical, int pointerAxis) {
    if (!gConsoleEdit) return;
    ScrollVisual visual = scrollVisual(bar, vertical);
    if (!visual.enabled) return;
    const int trackStart = vertical ? visual.track.top : visual.track.left;
    const int trackLength = vertical ? visual.track.bottom - visual.track.top
                                     : visual.track.right - visual.track.left;
    const int thumbLength = vertical ? visual.thumb.bottom - visual.thumb.top
                                     : visual.thumb.right - visual.thumb.left;
    const int movable = std::max(1, trackLength - thumbLength);
    const int position = std::clamp(pointerAxis - trackStart - gDragGrabOffset, 0, movable);
    const int scrollable = std::max(0, visual.info.nMax - visual.info.nMin + 1 -
                                      static_cast<int>(visual.info.nPage));
    const int target = visual.info.nMin + static_cast<int>(
        (static_cast<long long>(position) * scrollable) / movable);
    // Use EDIT's own native scrolling so text selection, keyboard navigation,
    // and the underlying scroll information stay in sync.
    if (target <= 0xFFFF) {
        SendMessageW(gConsoleEdit, vertical ? WM_VSCROLL : WM_HSCROLL,
                     MAKEWPARAM(SB_THUMBTRACK, target), 0);
    } else {
        SendMessageW(gConsoleEdit, EM_LINESCROLL,
                     vertical ? 0 : target - visual.info.nPos,
                     vertical ? target - visual.info.nPos : 0);
    }
    refreshDarkScrollbars();
}

LRESULT CALLBACK darkScrollbarProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    const int kind = static_cast<int>(GetWindowLongPtrW(window, GWLP_USERDATA));
    const bool vertical = kind == 1;
    switch (message) {
    case WM_NCCREATE: {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(window, GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        return TRUE;
    }
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(window, &ps);
        drawDarkScrollbar(window, dc, vertical, kind == 2);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (kind == 2) return 0;
        if (gHoveredButtons.insert(window).second) {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, window, 0};
            TrackMouseEvent(&track);
        }
        if (gDraggedScroll == window && GetCapture() == window) {
            dragScrollbarThumb(window, vertical,
                vertical ? GET_Y_LPARAM(lp) : GET_X_LPARAM(lp));
        }
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSELEAVE:
        gHoveredButtons.erase(window);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        if (kind == 2) return 0;
        const ScrollVisual visual = scrollVisual(window, vertical);
        if (!visual.enabled) return 0;
        const int axis = vertical ? GET_Y_LPARAM(lp) : GET_X_LPARAM(lp);
        const int start = vertical ? visual.thumb.top : visual.thumb.left;
        const int end = vertical ? visual.thumb.bottom : visual.thumb.right;
        if (axis >= start && axis < end) {
            gDraggedScroll = window;
            gDragGrabOffset = axis - start;
            SetCapture(window);
        } else {
            applyScrollbarStep(vertical, axis < start ? SB_PAGEUP : SB_PAGEDOWN);
        }
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONUP:
        if (gDraggedScroll == window) {
            gDraggedScroll = nullptr;
            if (GetCapture() == window) ReleaseCapture();
            applyScrollbarStep(vertical, SB_ENDSCROLL);
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (gDraggedScroll == window) gDraggedScroll = nullptr;
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    case WM_MOUSEWHEEL:
        if (gConsoleEdit) SendMessageW(gConsoleEdit, WM_MOUSEWHEEL, wp, lp);
        refreshDarkScrollbars();
        return 0;
    case WM_NCDESTROY:
        gHoveredButtons.erase(window);
        if (gDraggedScroll == window) gDraggedScroll = nullptr;
        break;
    }
    return DefWindowProcW(window, message, wp, lp);
}

LRESULT CALLBACK trackConsoleEditScroll(HWND window, UINT message, WPARAM wp, LPARAM lp,
                                       UINT_PTR, DWORD_PTR) {
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, trackConsoleEditScroll, 2);
        return DefSubclassProc(window, message, wp, lp);
    }
    const LRESULT result = DefSubclassProc(window, message, wp, lp);
    // Defer restacking until after DefSubclassProc returns so EDIT's native
    // scrollbar paint cannot immediately cover our dark overlay again.
    if (message == WM_NCPAINT || message == WM_STYLECHANGED ||
        message == WM_THEMECHANGED || message == WM_WINDOWPOSCHANGED) {
        if (HWND parent = GetParent(window))
            PostMessageW(parent, kRestoreDarkScrollbars, 0, 0);
    }
    if (message == WM_VSCROLL || message == WM_HSCROLL ||
        message == WM_MOUSEWHEEL || message == WM_KEYDOWN ||
        message == WM_KEYUP || message == WM_SETTEXT ||
        message == EM_REPLACESEL || message == EM_SCROLLCARET ||
        message == EM_LINESCROLL) {
        refreshDarkScrollbars();
    }
    return result;
}

void positionDarkScrollbars(HWND parent) {
    if (!gConsoleEdit || !gVerticalScroll || !gHorizontalScroll || !gScrollCorner)
        return;
    RECT edit{};
    GetWindowRect(gConsoleEdit, &edit);
    MapWindowPoints(HWND_DESKTOP, parent, reinterpret_cast<POINT*>(&edit), 2);
    const int sw = GetSystemMetrics(SM_CXVSCROLL);
    const int sh = GetSystemMetrics(SM_CYHSCROLL);
    const int width = std::max(0, static_cast<int>(edit.right - edit.left));
    const int height = std::max(0, static_cast<int>(edit.bottom - edit.top));
    SetWindowPos(gVerticalScroll, HWND_TOP, edit.right - sw, edit.top,
                 sw, std::max(0, height - sh), SWP_NOACTIVATE);
    SetWindowPos(gHorizontalScroll, HWND_TOP, edit.left, edit.bottom - sh,
                 std::max(0, width - sw), sh, SWP_NOACTIVATE);
    SetWindowPos(gScrollCorner, HWND_TOP, edit.right - sw, edit.bottom - sh,
                 sw, sh, SWP_NOACTIVATE);
    refreshDarkScrollbars();
}

// Native EDIT scrollbars are drawn in the EDIT non-client area. Windows can
// repaint that area *after* the overlaid scrollbar windows have first painted,
// leaving visible white bars until the user clicks them. Reassert the overlays
// after the EDIT has finished its native paint, and force their initial paint.
// This affects only sibling z-order and invalidation, not layout or controls.
void presentDarkScrollbars() {
    for (HWND bar : {gVerticalScroll, gHorizontalScroll, gScrollCorner}) {
        if (!bar || !IsWindow(bar)) continue;
        SetWindowPos(bar, HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        RedrawWindow(bar, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
    }
}

std::filesystem::path executableDirectory() {
    std::vector<wchar_t> path(32768);
    const DWORD count = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!count || count >= path.size()) return {};
    return std::filesystem::path(std::wstring(path.data(), count)).parent_path();
}

// The old injector writes ASCII/UTF-8 text. If a chunk is not independently
// valid UTF-8, decode it using the local Windows code page, never fabricate text.
std::wstring decodeChunk(const char* bytes, int length) {
    if (!bytes || length <= 0) return {};
    UINT page = CP_UTF8;
    int needed = MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, bytes, length, nullptr, 0);
    if (!needed) {
        page = CP_ACP;
        needed = MultiByteToWideChar(page, 0, bytes, length, nullptr, 0);
    }
    if (!needed) return L"[Output encoding error]\r\n";
    std::wstring decoded(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(page, page == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0,
                        bytes, length, decoded.data(), needed);
    std::wstring result;
    result.reserve(decoded.size() + decoded.size() / 12);
    for (size_t i = 0; i < decoded.size(); ++i) {
        if (decoded[i] == L'\n' && (i == 0 || decoded[i - 1] != L'\r')) result.push_back(L'\r');
        result.push_back(decoded[i]);
    }
    return result;
}

void postOutput(std::wstring text) {
    {
        std::lock_guard<std::mutex> lock(gPendingMutex);
        gPending.append(text);
    }
    if (gMain) PostMessageW(gMain, kOutputAvailable, 0, 0);
}

void flushOutput() {
    std::wstring text;
    {
        std::lock_guard<std::mutex> lock(gPendingMutex);
        text.swap(gPending);
    }
    if (text.empty()) return;
    gLog.append(text);
    constexpr size_t maxCharacters = 512 * 1024;
    bool trimmed = false;
    if (gLog.size() > maxCharacters) {
        gLog.erase(0, gLog.size() - maxCharacters);
        trimmed = true;
    }

    // These are diagnostic observations, not proof that unverified offsets work.
    if (gActiveMode == RunMode::Launch && (text.find(L"First successful menu frame") != std::wstring::npos ||
        text.find(L"DX11 renderer ready") != std::wstring::npos)) {
        gState = L"Renderer ready";
        gLoadedConfirmed = true;
    } else if (gActiveMode == RunMode::Launch && (text.find(L"DLL confirmation PASSED") != std::wstring::npos ||
               text.find(L"flux.dll loaded") != std::wstring::npos ||
               text.find(L"module load confirmed") != std::wstring::npos)) {
        gState = L"DLL loaded";
        gLoadedConfirmed = true;
    } else if (gActiveMode == RunMode::Launch && text.find(L"not present in CS2 module list") != std::wstring::npos) {
        gState = L"DLL load not confirmed";
        gLoadedConfirmed = false;
    } else if (gActiveMode == RunMode::Launch && text.find(L"CS2 detected") != std::wstring::npos && !gLoadedConfirmed) {
        gState = L"CS2 detected";
    }

    if (gConsoleEdit) {
        if (trimmed) {
            SetWindowTextW(gConsoleEdit, gLog.c_str());
        } else {
            SendMessageW(gConsoleEdit, EM_SETSEL, static_cast<WPARAM>(-1), -1);
            SendMessageW(gConsoleEdit, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
            // ES_READONLY behavior can vary by Windows edit-control version.
            // Ensure captured diagnostic text remains visible even if incremental
            // replacement was refused by the control.
            if (GetWindowTextLengthW(gConsoleEdit) != static_cast<int>(gLog.size())) {
                SetWindowTextW(gConsoleEdit, gLog.c_str());
            }
        }
        SendMessageW(gConsoleEdit, EM_SETSEL, static_cast<WPARAM>(-1), -1);
        SendMessageW(gConsoleEdit, EM_SCROLLCARET, 0, 0);
    }
    if (gCopyButton) EnableWindow(gCopyButton, !gLog.empty());
    if (gConsole) InvalidateRect(gConsole, nullptr, FALSE);
}

void readBackend(HANDLE readPipe, HANDLE process) {
    char bytes[4096];
    DWORD count = 0;
    while (ReadFile(readPipe, bytes, static_cast<DWORD>(sizeof(bytes)), &count, nullptr) && count > 0) {
        postOutput(decodeChunk(bytes, static_cast<int>(count)));
    }
    CloseHandle(readPipe);
    WaitForSingleObject(process, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    gRunning.store(false);
    if (gMain) PostMessageW(gMain, kProcessFinished, static_cast<WPARAM>(code), 0);
}

void updateControls() {
    const auto controls = flux::launcher::consoleControls(gRunning.load(), gActiveMode,
        gStopEvent != nullptr, gStopRequested, !gLog.empty(), gConsole != nullptr);
    if (gLaunchButton) EnableWindow(gLaunchButton, controls.launch);
    if (gConsoleButton) EnableWindow(gConsoleButton, controls.console);
    if (gScanProbeButton) EnableWindow(gScanProbeButton, controls.scanProbe);
    if (gStopButton) EnableWindow(gStopButton, controls.stop);
    if (gClearButton) EnableWindow(gClearButton, controls.clear);
    if (gCopyButton) EnableWindow(gCopyButton, controls.copy);
}

const wchar_t* modeName(RunMode mode) {
    switch (mode) {
    case RunMode::Launch: return L"Launch";
    case RunMode::ScanProbe: return L"Scan & Probe";
    default: return L"Unknown";
    }
}

// Only once when the user explicitly clicks Scan & Probe. Never steal focus
// repeatedly while collecting samples, and never read global menu keystrokes.
bool returnFocusToCs2AfterScanClick() noexcept {
    try {
        const auto games = observeCs2();
        if (games.size() != 1 || !games.front().visibleWindow) return false;
        struct GameWindow { DWORD pid; HWND best = nullptr; std::int64_t area = 0; } game{games.front().pid};
        EnumWindows([](HWND hwnd, LPARAM param) -> BOOL {
            auto& found = *reinterpret_cast<GameWindow*>(param);
            DWORD ownerPid = 0;
            GetWindowThreadProcessId(hwnd, &ownerPid);
            RECT client{};
            if (ownerPid == found.pid && IsWindowVisible(hwnd) &&
                GetWindow(hwnd, GW_OWNER) == nullptr && GetClientRect(hwnd, &client)) {
                const auto area = static_cast<std::int64_t>(client.right) * client.bottom;
                if (area > found.area) { found.area = area; found.best = hwnd; }
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&game));
        if (!game.best) return false;
        if (GetForegroundWindow() == game.best) return true;
        return SetForegroundWindow(game.best) != 0;
    } catch (...) { return false; } // Auto-scan must not depend on focus transfer.
}

bool startBackend(RunMode mode) {
    // The atomic lock and disabled buttons both prevent overlap, including
    // keyboard activation or a queued BN_CLICKED while another task is running.
    if (mode == RunMode::None || gRunning.exchange(true)) return false;
    const auto directory = executableDirectory();
    const auto executable = directory / L"FluxResearch.exe";
    if (!std::filesystem::exists(executable)) {
        gRunning.store(false);
        MessageBoxW(gMain,
            L"FluxResearch.exe was not found in its output folder.\n"
            L"Rebuild FLUX.sln using Debug x64.",
            L"FLUX Research", MB_OK | MB_ICONERROR);
        return false;
    }
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    HANDLE readPipe = nullptr;
    HANDLE writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &inherit, 0)) {
        gRunning.store(false);
        MessageBoxW(gMain, L"Unable to create the diagnostic output pipe.",
                    L"FLUX Research", MB_OK | MB_ICONERROR);
        return false;
    }
    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    // Only read-only operations support GUI Stop. This is an inherited Win32
    // manual-reset event; it is never a forced TerminateProcess call. The
    // hidden backend consumes the existing Cancellation event and flushes its JSONL.
    HANDLE stopEvent = nullptr;
    if (mode != RunMode::Launch) {
        stopEvent = CreateEventW(&inherit, TRUE, FALSE, nullptr);
        if (!stopEvent) {
            CloseHandle(readPipe);
            CloseHandle(writePipe);
            gRunning.store(false);
            MessageBoxW(gMain, L"Could not create the probe/diagnosis cancellation event.",
                        L"FLUX Research", MB_OK | MB_ICONERROR);
            return false;
        }
    }
    HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               &inherit, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW startup{sizeof(startup)};
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input == INVALID_HANDLE_VALUE ? nullptr : input;
    startup.hStdOutput = writePipe;
    startup.hStdError = writePipe;
    PROCESS_INFORMATION child{};
    std::wstring command = L"\"" + executable.wstring() + L"\" --flux-engine";
    if (mode == RunMode::ScanProbe) command += L" --scan-probe-cs2";
    if (stopEvent) {
        command += L" --flux-cancel-handle=" +
            std::to_wstring(reinterpret_cast<ULONG_PTR>(stopEvent));
    }
    const std::wstring workingDirectory = directory.wstring();
    const BOOL created = CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr,
                                        TRUE, CREATE_NO_WINDOW, nullptr,
                                        workingDirectory.c_str(), &startup, &child);
    const DWORD error = created ? ERROR_SUCCESS : GetLastError();
    if (stopEvent) (void)SetHandleInformation(stopEvent, HANDLE_FLAG_INHERIT, 0);
    if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
    CloseHandle(writePipe);
    if (!created) {
        CloseHandle(readPipe);
        if (stopEvent) CloseHandle(stopEvent);
        gRunning.store(false);
        MessageBoxW(gMain,
            (L"Windows could not start the FLUX backend (error " + std::to_wstring(error) +
             L").\nCheck the Code Integrity log if security blocked execution.").c_str(),
            L"FLUX Research", MB_OK | MB_ICONERROR);
        return false;
    }
    CloseHandle(child.hThread);
    if (gReader.joinable()) gReader.join(); // only completed prior session
    gActiveMode = mode;
    gStopRequested = false;
    gStopEvent = stopEvent;
    gLoadedConfirmed = false;
    gLastExitCode = 0;
    gState = std::wstring(modeName(mode)) + L" running";
    postOutput(L"\r\n[FLUX] Starting " + std::wstring(modeName(mode)) + L"...\r\n");
    updateControls();
    if (gConsole) InvalidateRect(gConsole, nullptr, FALSE);
    gReader = std::thread(readBackend, readPipe, child.hProcess);
    if (mode == RunMode::ScanProbe) {
        postOutput(L"[FLUX] Scan & Probe runs in the background. Insert only works while CS2 has focus.\r\n");
        if (!returnFocusToCs2AfterScanClick())
            postOutput(L"[FLUX] Switch to CS2 (Alt+Tab), release Insert, then press Insert again.\r\n");
    }
    return true;
}

void requestStop() {
    if (!gRunning.load() || gActiveMode == RunMode::Launch ||
        !gStopEvent || gStopRequested) return;
    gStopRequested = true;
    if (!SetEvent(gStopEvent)) {
        gStopRequested = false;
        MessageBoxW(gConsole, L"Unable to signal the current diagnostic run.",
                    L"FLUX Console", MB_OK | MB_ICONERROR);
        return;
    }
    gState = std::wstring(modeName(gActiveMode)) + L": stopping (waiting for report flush)";
    postOutput(L"[FLUX] Stop requested. Waiting for the backend to finish its report.\r\n");
    updateControls();
    if (gConsole) InvalidateRect(gConsole, nullptr, FALSE);
}

void clearConsole() {
    { std::lock_guard<std::mutex> lock(gPendingMutex); gPending.clear(); }
    gLog.clear();
    if (gConsoleEdit) SetWindowTextW(gConsoleEdit, L"");
    updateControls();
}

void copyConsole(HWND owner) {
    if (gLog.empty()) return;
    if (!OpenClipboard(owner)) {
        MessageBoxW(owner, L"Windows clipboard is busy. Try Copy again.", L"FLUX Console", MB_OK | MB_ICONWARNING);
        return;
    }
    const SIZE_T bytes = (gLog.size() + 1) * sizeof(wchar_t);
    HGLOBAL buffer = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (buffer) {
        void* contents = GlobalLock(buffer);
        if (contents) {
            std::memcpy(contents, gLog.c_str(), bytes);
            GlobalUnlock(buffer);
            if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, buffer)) buffer = nullptr;
        }
    }
    if (buffer) GlobalFree(buffer);
    CloseClipboard();
}

void drawLine(HDC dc, int x1, int y, int x2, COLORREF color, int width = 2) {
    HPEN pen = CreatePen(PS_SOLID, width, color);
    const HGDIOBJ oldPen = SelectObject(dc, pen);
    MoveToEx(dc, x1, y, nullptr);
    LineTo(dc, x2, y);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

void drawMain(HWND window, HDC dc) {
    RECT bounds{};
    GetClientRect(window, &bounds);
    FillRect(dc, &bounds, gSilverBrush);
    const RECT art{14, 13, bounds.right - 14, bounds.bottom - 103};
    FillRect(dc, &art, gBlackBrush);
    // Exactly one thin red outline, as in the user's compact screenshot.
    HPEN redPen = CreatePen(PS_SOLID, 2, kRed);
    const HGDIOBJ oldPen = SelectObject(dc, redPen);
    const HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, art.left, art.top, art.right, art.bottom);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(redPen);
    if (gLogo && gLogo->GetLastStatus() == Gdiplus::Ok) {
        Gdiplus::Graphics graphics(dc);
        graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        const int availableW = (art.right - art.left) - 6;
        const int availableH = (art.bottom - art.top) - 6;
        const int square = availableW < availableH ? availableW : availableH;
        graphics.DrawImage(gLogo.get(), Gdiplus::Rect(art.left + ((art.right - art.left) - square) / 2,
                           art.top + ((art.bottom - art.top) - square) / 2, square, square));
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, gFooterColor);
    SelectObject(dc, gUiFont);
    RECT footer{bounds.right - 160, bounds.bottom - 37, bounds.right - 18, bounds.bottom - 9};
    DrawTextW(dc, L"c4retro.com", -1, &footer, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
}

void positionButtons(HWND window) {
    RECT area{};
    GetClientRect(window, &area);
    const int outer = 14;
    const int gap = 12;
    const int width = (area.right - outer * 2 - gap) / 2;
    const int y = area.bottom - 86;
    MoveWindow(GetDlgItem(window, kLaunchId), outer, y, width, 40, TRUE);
    MoveWindow(GetDlgItem(window, kConsoleId), outer + width + gap, y, width, 40, TRUE);
}

void positionConsoleControls(HWND window) {
    RECT area{};
    GetClientRect(window, &area);
    constexpr int margin = 14;
    constexpr int gap = 8;
    const int width = (area.right - 2 * margin - 3 * gap) / 4; // Client width is known only at runtime.
    const int y = area.bottom - 55;
    const HWND buttons[]{gScanProbeButton, gStopButton, gClearButton, gCopyButton};
    for (int index = 0; index < 4; ++index) {
        if (buttons[index]) MoveWindow(buttons[index], margin + index * (width + gap),
                                      y, width, 38, TRUE);
    }
    if (gConsoleEdit) {
        MoveWindow(gConsoleEdit, 24, 79,
                   area.right > 49 ? area.right - 49 : 0,
                   area.bottom > 198 ? area.bottom - 198 : 0, TRUE);
        positionDarkScrollbars(window);
    }
}

void drawConsole(HWND window, HDC dc) {
    RECT bounds{};
    GetClientRect(window, &bounds);
    FillRect(dc, &bounds, gSilverBrush);
    RECT panel{12, 11, bounds.right - 12, bounds.bottom - 70};
    FillRect(dc, &panel, gBlackBrush);
    HPEN redPen = CreatePen(PS_SOLID, 2, kRed);
    const HGDIOBJ oldPen = SelectObject(dc, redPen);
    const HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, panel.left, panel.top, panel.right, panel.bottom);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(redPen);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, kWhite);
    SelectObject(dc, gMonoFont);
    std::wstring title = std::wstring(L"[FLUX] Research ") + kVersion;
    RECT first{25, 17, bounds.right - 24, 38};
    RECT second{25, 37, bounds.right - 24, 56};
    DrawTextW(dc, title.c_str(), -1, &first, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    DrawTextW(dc, L"[Flux] c4retro.com", -1, &second, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    drawLine(dc, 25, 67, bounds.right - 25, kRed);
    drawLine(dc, 25, bounds.bottom - 111, bounds.right - 25, kRed);
    SelectObject(dc, gSmallMonoFont);
    SetTextColor(dc, kRed);
    std::wstring state = gRunning.load() ? L"[>] " + gState : L"[i] " + gState;
    RECT bottom{25, bounds.bottom - 105, bounds.right - 25, bounds.bottom - 80};
    DrawTextW(dc, state.c_str(), -1, &bottom, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

LRESULT CALLBACK consoleProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
    case WM_CREATE: {
        gConsoleEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE |
                    ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL |
                    WS_VSCROLL | WS_HSCROLL | ES_NOHIDESEL,
                    24, 79, kConsoleClientW - 49, kConsoleClientH - 129,
                    window, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!gConsoleEdit) return -1;
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        auto button = [window, instance](const wchar_t* caption, int id) {
            HWND handle = CreateWindowExW(0, L"BUTTON", caption,
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                0, 0, 96, 38, window,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
            applyFluentButton(handle);
            return handle;
        };
        gScanProbeButton = button(L"Scan & Probe", kScanProbeId);
        gStopButton = button(L"Stop", kStopId);
        gClearButton = button(L"Clear", kClearId);
        gCopyButton = button(L"Copy", kCopyId);
        if (!gScanProbeButton || !gStopButton || !gClearButton || !gCopyButton) return -1;
        // Dark-only scrollbar overlays use the existing EDIT scroll positions.
        // They sit directly over its standard scrollbar strips: no resizing.
        gVerticalScroll = CreateWindowExW(0, kScrollClass, L"", WS_CHILD | WS_VISIBLE,
            0, 0, 0, 0, window, nullptr, instance, reinterpret_cast<void*>(1));
        gHorizontalScroll = CreateWindowExW(0, kScrollClass, L"", WS_CHILD | WS_VISIBLE,
            0, 0, 0, 0, window, nullptr, instance, reinterpret_cast<void*>(0));
        gScrollCorner = CreateWindowExW(0, kScrollClass, L"", WS_CHILD | WS_VISIBLE,
            0, 0, 0, 0, window, nullptr, instance, reinterpret_cast<void*>(2));
        if (!gVerticalScroll || !gHorizontalScroll || !gScrollCorner) return -1;
        SetWindowSubclass(gConsoleEdit, trackConsoleEditScroll, 2, 0);
        SendMessageW(gConsoleEdit, WM_SETFONT, reinterpret_cast<WPARAM>(gMonoFont), TRUE);
        SendMessageW(gConsoleEdit, EM_LIMITTEXT, 1024 * 1024, 0);
        SendMessageW(gConsoleEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
        SetWindowTextW(gConsoleEdit, gLog.empty() ?
            L"[i] Console ready. Click Scan & Probe and stop when finished.\r\n" : gLog.c_str());
        positionConsoleControls(window);
        updateControls();
        // WM_CREATE happens before the top-level console becomes visible.
        // The posted paint occurs after ShowWindow/UpdateWindow has drawn EDIT.
        PostMessageW(window, kRestoreDarkScrollbars, 0, 0);
        return 0;
    }
    case WM_DRAWITEM:
        drawWindows11Button(reinterpret_cast<DRAWITEMSTRUCT*>(lp));
        return TRUE;
    case WM_SETTINGCHANGE:
        refreshWindowsPalette();
        PostMessageW(window, kRestoreDarkScrollbars, 0, 0);
        return 0;
    case WM_SHOWWINDOW:
        if (wp) PostMessageW(window, kRestoreDarkScrollbars, 0, 0);
        break;
    case kRestoreDarkScrollbars:
        presentDarkScrollbars();
        return 0;
    case WM_SIZE:
        positionConsoleControls(window);
        PostMessageW(window, kRestoreDarkScrollbars, 0, 0);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    case WM_COMMAND:
        if (HIWORD(wp) == BN_CLICKED) {
            switch (LOWORD(wp)) {
            case kScanProbeId: startBackend(RunMode::ScanProbe); return 0;
            case kStopId: requestStop(); return 0;
            case kClearId: clearConsole(); return 0;
            case kCopyId: copyConsole(window); return 0;
            }
        }
        break;
    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lp);
        RECT minSize{0, 0, kConsoleClientW, 360};
        AdjustWindowRectEx(&minSize, WS_OVERLAPPEDWINDOW, FALSE, 0);
        info->ptMinTrackSize.x = minSize.right - minSize.left;
        info->ptMinTrackSize.y = minSize.bottom - minSize.top;
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        if (reinterpret_cast<HWND>(lp) == gConsoleEdit) {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetBkColor(dc, kBlack);
            SetTextColor(dc, kWhite);
            return reinterpret_cast<LRESULT>(gBlackBrush);
        }
        break;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(window, &ps);
        drawConsole(window, dc);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_CLOSE:
        if (gRunning.load()) {
            MessageBoxW(window, L"Click Stop to save the current research report before closing.",
                        L"FLUX Research", MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        gConsoleEdit = nullptr;
        gVerticalScroll = nullptr;
        gHorizontalScroll = nullptr;
        gScrollCorner = nullptr;
        gDraggedScroll = nullptr;
        gScanProbeButton = nullptr;
        gStopButton = nullptr;
        gClearButton = nullptr;
        gCopyButton = nullptr;
        gConsole = nullptr;
        updateControls();
        // End the hidden host message pump when Research closes.
        if (gMain) PostMessageW(gMain, WM_CLOSE, 0, 0);
        return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}

void showConsole() {
    if (gConsole) {
        ShowWindow(gConsole, SW_RESTORE);
        SetForegroundWindow(gConsole);
        return;
    }
    RECT mainRect{};
    GetWindowRect(gMain, &mainRect);
    RECT desired{0, 0, kConsoleClientW, kConsoleClientH};
    const DWORD style = WS_OVERLAPPEDWINDOW;
    AdjustWindowRectEx(&desired, style, FALSE, 0);
    const int width = desired.right - desired.left;
    const int height = desired.bottom - desired.top;
    HMONITOR monitor = MonitorFromWindow(gMain, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(monitor, &info);
    int x = mainRect.right + 16;
    if (x + width > info.rcWork.right) x = mainRect.left - width - 16;
    if (x < info.rcWork.left) x = info.rcWork.left;
    int y = mainRect.top;
    if (y + height > info.rcWork.bottom) y = info.rcWork.bottom - height;
    if (y < info.rcWork.top) y = info.rcWork.top;
    gConsole = CreateWindowExW(0, kConsoleClass, L"FLUX Research", style,
                              x, y, width, height, nullptr, nullptr,
                              GetModuleHandleW(nullptr), nullptr);
    if (gConsole) {
        applyNativeFrame(gConsole);
        // Grey out the main Console button for as long as this window exists.
        updateControls();
        ShowWindow(gConsole, SW_SHOW);
        UpdateWindow(gConsole);
    }
}

LRESULT CALLBACK mainProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
    case WM_CREATE:
        gMain = window;
        return 0;
    case WM_DRAWITEM:
        drawWindows11Button(reinterpret_cast<DRAWITEMSTRUCT*>(lp));
        return TRUE;
    case WM_SETTINGCHANGE:
        refreshWindowsPalette();
        return 0;
    case WM_SIZE:
        positionButtons(window);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(window, &ps);
        drawMain(window, dc);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_COMMAND:
        break;
    case kOutputAvailable:
        flushOutput();
        return 0;
    case kProcessFinished: {
        flushOutput();
        gLastExitCode = static_cast<DWORD>(wp);
        const RunMode finished = gActiveMode;
        const bool stopped = gStopRequested;
        if (finished == RunMode::Launch) {
            gState = gLoadedConfirmed ? L"Backend exited (DLL confirmed)" : L"Backend exited (check output)";
        } else if (gLastExitCode != 0) {
            gState = std::wstring(modeName(finished)) + L" failed (code " + std::to_wstring(gLastExitCode) + L")";
        } else if (stopped) {
            gState = std::wstring(modeName(finished)) + L" stopped";
        } else {
            gState = std::wstring(modeName(finished)) + L" finished";
        }
        postOutput(L"[FLUX] " + std::wstring(modeName(finished)) +
                   L" exited (code " + std::to_wstring(gLastExitCode) + L").\r\n");
        flushOutput();
        if (gStopEvent) { CloseHandle(gStopEvent); gStopEvent = nullptr; }
        gStopRequested = false;
        gActiveMode = RunMode::None;
        updateControls();
        if (gConsole) InvalidateRect(gConsole, nullptr, FALSE);
        return 0;
    }
    case WM_CLOSE:
        if (gRunning.load()) {
            MessageBoxW(window, L"The backend is still running. Close FLUX after the session finishes\n"
                               L"so its live diagnostic output isn't lost.",
                        L"FLUX Launcher", MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        if (gReader.joinable()) gReader.join();
        if (gStopEvent) { CloseHandle(gStopEvent); gStopEvent = nullptr; }
        // Do not re-enable buttons inside the parent during shutdown.
        gMain = nullptr;
        gConsoleButton = nullptr;
        gLaunchButton = nullptr;
        if (gConsole) DestroyWindow(gConsole);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    // FLUX Research owns diagnostics only. Hidden child runs read-only acquisition.
    int argumentCount = 0;
    LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (arguments) {
        const bool backendMode = argumentCount > 1 &&
            std::wstring_view(arguments[1]) == L"--flux-engine";
        if (backendMode) {
            const int result = fluxRunBackend(argumentCount - 1, arguments + 1);
            LocalFree(arguments);
            return result;
        }
        LocalFree(arguments);
    }
    INITCOMMONCONTROLSEX common{sizeof(common), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&common);
    Gdiplus::GdiplusStartupInput input{};
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return 1;
    gLogo = std::make_unique<Gdiplus::Image>((executableDirectory() / L"FluxLogo.png").c_str());
    if (!gLogo || gLogo->GetLastStatus() != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"FluxLogo.png was not found beside FluxResearch.exe.\n"
                              L"Build the GUI solution to copy its artwork.",
                    L"FLUX Research", MB_OK | MB_ICONERROR);
        gLogo.reset();
        Gdiplus::GdiplusShutdown(token);
        return 2;
    }
    gUiFont = CreateFontW(-18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Variable Text");
    gMonoFont = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    gSmallMonoFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    refreshWindowsPalette();
    gBlackBrush = CreateSolidBrush(kBlack);
    // A rebuilt, transparent, multi-size icon; not the opaque screenshot square.
    // Windows still owns window caption and active/inactive states.
    const int largeIconW = GetSystemMetrics(SM_CXICON);
    const int largeIconH = GetSystemMetrics(SM_CYICON);
    const int smallIconW = GetSystemMetrics(SM_CXSMICON);
    const int smallIconH = GetSystemMetrics(SM_CYSMICON);
    HICON largeIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(101),
        IMAGE_ICON, largeIconW, largeIconH, LR_DEFAULTCOLOR | LR_SHARED));
    HICON smallIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(101),
        IMAGE_ICON, smallIconW, smallIconH, LR_DEFAULTCOLOR | LR_SHARED));
    WNDCLASSEXW mainClass{sizeof(mainClass)};
    mainClass.lpfnWndProc = mainProc;
    mainClass.hInstance = instance;
    mainClass.hIcon = largeIcon;
    mainClass.hIconSm = smallIcon;
    mainClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    mainClass.hbrBackground = nullptr; // WM_PAINT owns the client surface.
    mainClass.lpszClassName = kMainClass;
    WNDCLASSEXW consoleClass = mainClass;
    consoleClass.lpfnWndProc = consoleProc;
    consoleClass.lpszClassName = kConsoleClass;
    WNDCLASSEXW scrollClass = mainClass;
    scrollClass.lpfnWndProc = darkScrollbarProc;
    scrollClass.lpszClassName = kScrollClass;
    scrollClass.hIcon = nullptr;
    scrollClass.hIconSm = nullptr;
    if (!RegisterClassExW(&mainClass) || !RegisterClassExW(&consoleClass) ||
        !RegisterClassExW(&scrollClass)) return 3;

    RECT desired{0, 0, kMainClientW, kMainClientH};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&desired, style, FALSE, 0);
    const int width = desired.right - desired.left;
    const int height = desired.bottom - desired.top;
    HMONITOR monitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(monitor, &info);
    const int x = info.rcWork.left + ((info.rcWork.right - info.rcWork.left - width) / 4);
    const int y = info.rcWork.top + ((info.rcWork.bottom - info.rcWork.top - height) / 2);
    HWND window = CreateWindowExW(0, kMainClass, L"FLUX Research Host", style,
                                 x, y, width, height, nullptr, nullptr, instance, nullptr);
    if (!window) return 4;
    applyNativeFrame(window);
    // No second launcher view: the existing research console IS the application.
    (void)show;
    ShowWindow(window, SW_HIDE);
    showConsole();
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    gLogo.reset();
    if (gUiFont) DeleteObject(gUiFont);
    if (gMonoFont) DeleteObject(gMonoFont);
    if (gSmallMonoFont) DeleteObject(gSmallMonoFont);
    if (gSilverBrush) DeleteObject(gSilverBrush);
    if (gBlackBrush) DeleteObject(gBlackBrush);
    Gdiplus::GdiplusShutdown(token);
    return static_cast<int>(msg.wParam);
}
