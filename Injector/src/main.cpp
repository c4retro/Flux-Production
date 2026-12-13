// FLUX Injector v0.2.59.1
// Native fixed Windows frame with transparent vector artwork.
// Injection mechanics remain isolated in AutoInject.cpp.
#include "AutoInject.h"

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <dwmapi.h>

#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")

namespace {

constexpr wchar_t kClass[] = L"FluxAutomaticInjectorV0259";
constexpr wchar_t kVersion[] = L"v0.2.59.1";
constexpr int kClientW = 398;
constexpr int kClientH = 383;
constexpr UINT_PTR kStatusTimer = 1;

constexpr COLORREF kSurface = RGB(13, 13, 15);
constexpr COLORREF kText = RGB(238, 238, 241);
constexpr COLORREF kMuted = RGB(160, 160, 168);
constexpr COLORREF kRed = RGB(232, 47, 57);
constexpr COLORREF kGreen = RGB(76, 218, 92);

HWND gWindow = nullptr;
HANDLE gShutdown = nullptr;
std::thread gWorker;
std::mutex gStatusLock;

std::wstring gStatus = L"Waiting for Counter-Strike 2...";
std::wstring gDisplayedStatus;

HFONT gFluxFont = nullptr;
HFONT gInjectorFont = nullptr;
HFONT gStatusFont = nullptr;
HFONT gFooterFont = nullptr;
HFONT gBinaryFont = nullptr;

HBRUSH gSurfaceBrush = nullptr;
HICON gAppIcon = nullptr;

enum class DisplayState {
    Waiting,
    Found,
    Injecting,
    Ready
};

std::filesystem::path appDirectory() {
    std::vector<wchar_t> buffer(32768);
    const DWORD length = GetModuleFileNameW(
        nullptr,
        buffer.data(),
        static_cast<DWORD>(buffer.size()));

    if (!length || length >= buffer.size())
        return {};

    return std::filesystem::path(
        std::wstring(buffer.data(), length)).parent_path();
}

DisplayState displayStateFor(const std::wstring& raw) {
    if (raw.find(L"FLUX ready") != std::wstring::npos ||
        raw.find(L"FLUX active") != std::wstring::npos ||
        raw.find(L"already loaded") != std::wstring::npos) {
        return DisplayState::Ready;
    }

    if (raw.find(L"Loading FLUX") != std::wstring::npos ||
        raw.find(L"FLUX loaded") != std::wstring::npos ||
        raw.find(L"Check game renderer") != std::wstring::npos) {
        return DisplayState::Injecting;
    }

    if (raw.find(L"CS2 found") != std::wstring::npos ||
        raw.find(L"CS2 detected") != std::wstring::npos ||
        raw.find(L"Multiple CS2") != std::wstring::npos ||
        raw.find(L"Load failed") != std::wstring::npos) {
        return DisplayState::Found;
    }

    return DisplayState::Waiting;
}

const wchar_t* displayText(DisplayState state) {
    switch (state) {
    case DisplayState::Waiting:   return L"Waiting for CS2";
    case DisplayState::Found:     return L"Found CS2";
    case DisplayState::Injecting: return L"Injecting";
    case DisplayState::Ready:     return L"Ready!";
    }

    return L"Waiting for CS2";
}

COLORREF displayColor(DisplayState state) {
    return state == DisplayState::Ready ? kGreen : kText;
}

void requestNativeDarkFrame(HWND hwnd) {
    constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE = 20;
    const BOOL enabled = TRUE;

    (void)DwmSetWindowAttribute(
        hwnd,
        static_cast<DWMWINDOWATTRIBUTE>(DWMWA_USE_IMMERSIVE_DARK_MODE),
        &enabled,
        sizeof(enabled));
}

void drawText(
    HDC dc,
    const wchar_t* text,
    RECT rect,
    HFONT font,
    COLORREF color,
    UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);

    HGDIOBJ oldFont = SelectObject(dc, font);
    DrawTextW(dc, text, -1, &rect, format);
    SelectObject(dc, oldFont);
}

void drawSyringeArtwork(HDC dc) {
    Gdiplus::Graphics graphics(dc);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

    const Gdiplus::Color silverLight(255, 242, 242, 244);
    const Gdiplus::Color silverMid(255, 174, 177, 183);
    const Gdiplus::Color silverDark(255, 66, 68, 73);
    const Gdiplus::Color black(255, 7, 7, 9);
    const Gdiplus::Color red(255, 232, 47, 57);

    // Plunger cap.
    {
        Gdiplus::Rect cap(165, 24, 68, 13);
        Gdiplus::LinearGradientBrush brush(
            cap,
            silverLight,
            silverDark,
            Gdiplus::LinearGradientModeVertical);

        Gdiplus::Pen edge(Gdiplus::Color(255, 25, 25, 29), 1.5f);
        graphics.FillRectangle(&brush, cap);
        graphics.DrawRectangle(&edge, cap);
    }

    // Red plunger accent.
    {
        Gdiplus::SolidBrush accent(red);
        graphics.FillRectangle(&accent, 177, 37, 44, 7);
    }

    // Twin plunger rails.
    {
        Gdiplus::Pen light(silverLight, 5.0f);
        Gdiplus::Pen shadow(silverDark, 1.0f);
        graphics.DrawLine(&light, 184, 43, 184, 67);
        graphics.DrawLine(&light, 214, 43, 214, 67);
        graphics.DrawLine(&shadow, 187, 43, 187, 67);
        graphics.DrawLine(&shadow, 217, 43, 217, 67);
    }

    // Upper barrel flange.
    {
        Gdiplus::Rect flange(158, 62, 82, 17);
        Gdiplus::LinearGradientBrush brush(
            flange,
            silverLight,
            silverDark,
            Gdiplus::LinearGradientModeVertical);

        Gdiplus::Pen edge(Gdiplus::Color(255, 25, 25, 29), 1.5f);
        graphics.FillRectangle(&brush, flange);
        graphics.DrawRectangle(&edge, flange);
    }

    // Main barrel.
    {
        Gdiplus::Rect barrel(169, 76, 60, 108);
        Gdiplus::SolidBrush inside(black);
        Gdiplus::Pen silver(silverLight, 5.0f);
        Gdiplus::Pen edge(Gdiplus::Color(255, 25, 25, 29), 1.5f);

        graphics.FillRectangle(&inside, barrel);
        graphics.DrawRectangle(&silver, barrel);
        graphics.DrawRectangle(&edge, Gdiplus::Rect(166, 73, 66, 114));
    }

    // Binary "payload" inside the barrel.
    constexpr const wchar_t* rows[] = {
        L"101",
        L"010",
        L"110",
        L"001",
        L"101"
    };

    constexpr COLORREF rowColors[] = {
        kRed,
        kText,
        kRed,
        kText,
        kRed
    };

    for (int i = 0; i < 5; ++i) {
        RECT row{
            173,
            82 + i * 19,
            226,
            101 + i * 19
        };

        drawText(
            dc,
            rows[i],
            row,
            gBinaryFont,
            rowColors[i],
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // Lower silver hub.
    {
        Gdiplus::Rect hub(182, 184, 34, 18);
        Gdiplus::LinearGradientBrush brush(
            hub,
            silverLight,
            silverDark,
            Gdiplus::LinearGradientModeVertical);

        Gdiplus::Pen edge(Gdiplus::Color(255, 25, 25, 29), 1.5f);
        graphics.FillRectangle(&brush, hub);
        graphics.DrawRectangle(&edge, hub);
    }

    // Silver needle, intentionally no red tip.
    {
        Gdiplus::PointF needle[] = {
            Gdiplus::PointF(192.0f, 202.0f),
            Gdiplus::PointF(206.0f, 202.0f),
            Gdiplus::PointF(200.0f, 236.0f),
            Gdiplus::PointF(198.0f, 236.0f)
        };

        Gdiplus::LinearGradientBrush brush(
            Gdiplus::Rect(192, 202, 14, 34),
            silverLight,
            silverDark,
            Gdiplus::LinearGradientModeHorizontal);

        Gdiplus::Pen edge(Gdiplus::Color(255, 25, 25, 29), 1.0f);
        graphics.FillPolygon(&brush, needle, 4);
        graphics.DrawPolygon(&edge, needle, 4);
    }

    // FLUX / Injector wordmark.
    RECT fluRect{104, 226, 253, 278};
    drawText(
        dc,
        L"FLU",
        fluRect,
        gFluxFont,
        kText,
        DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    RECT xRect{250, 226, 300, 278};
    drawText(
        dc,
        L"X",
        xRect,
        gFluxFont,
        kRed,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT injectorRect{118, 271, 280, 299};
    drawText(
        dc,
        L"Injector",
        injectorRect,
        gInjectorFont,
        kRed,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

HICON createSyringeIcon() {
    Gdiplus::Bitmap bitmap(
        32,
        32,
        PixelFormat32bppARGB);

    Gdiplus::Graphics graphics(&bitmap);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.Clear(Gdiplus::Color(0, 0, 0, 0));

    const Gdiplus::Color silver(255, 235, 235, 238);
    const Gdiplus::Color dark(255, 38, 39, 43);
    const Gdiplus::Color red(255, 232, 47, 57);

    Gdiplus::Pen outline(dark, 1.0f);
    Gdiplus::SolidBrush silverBrush(silver);
    Gdiplus::SolidBrush darkBrush(Gdiplus::Color(255, 11, 11, 13));
    Gdiplus::SolidBrush redBrush(red);

    graphics.FillRectangle(&silverBrush, 10, 2, 12, 3);
    graphics.FillRectangle(&redBrush, 12, 5, 8, 2);
    graphics.FillRectangle(&silverBrush, 14, 7, 4, 4);

    graphics.FillRectangle(&darkBrush, 10, 10, 12, 12);
    graphics.DrawRectangle(&outline, 10, 10, 12, 12);

    graphics.FillRectangle(&redBrush, 12, 15, 8, 5);

    graphics.FillRectangle(&silverBrush, 13, 22, 6, 3);

    Gdiplus::PointF needle[] = {
        Gdiplus::PointF(14.5f, 25.0f),
        Gdiplus::PointF(17.5f, 25.0f),
        Gdiplus::PointF(16.0f, 31.0f)
    };

    graphics.FillPolygon(&silverBrush, needle, 3);
    graphics.DrawPolygon(&outline, needle, 3);

    HICON icon = nullptr;
    if (bitmap.GetHICON(&icon) != Gdiplus::Ok)
        return nullptr;

    return icon;
}

void paint(HWND hwnd, HDC paintDc) {
    RECT bounds{};
    GetClientRect(hwnd, &bounds);

    HDC dc = CreateCompatibleDC(paintDc);
    HBITMAP bitmap = CreateCompatibleBitmap(
        paintDc,
        bounds.right,
        bounds.bottom);

    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);

    FillRect(dc, &bounds, gSurfaceBrush);

    drawSyringeArtwork(dc);

    const DisplayState state =
        displayStateFor(gDisplayedStatus);

    // Deliberately smaller than the earlier concept render.
    RECT statusRect{
        32,
        304,
        bounds.right - 32,
        334
    };

    drawText(
        dc,
        displayText(state),
        statusRect,
        gStatusFont,
        displayColor(state),
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    RECT footer{
        bounds.right - 154,
        bounds.bottom - 32,
        bounds.right - 12,
        bounds.bottom - 8
    };

    drawText(
        dc,
        L"c4retro.com",
        footer,
        gFooterFont,
        kMuted,
        DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    BitBlt(
        paintDc,
        0,
        0,
        bounds.right,
        bounds.bottom,
        dc,
        0,
        0,
        SRCCOPY);

    SelectObject(dc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

LRESULT CALLBACK windowProc(
    HWND hwnd,
    UINT message,
    WPARAM wp,
    LPARAM lp) {

    switch (message) {
    case WM_CREATE:
        gWindow = hwnd;
        requestNativeDarkFrame(hwnd);
        SetTimer(hwnd, kStatusTimer, 160, nullptr);
        return 0;

    case WM_TIMER:
        if (wp == kStatusTimer) {
            std::wstring next;

            {
                std::lock_guard<std::mutex> guard(gStatusLock);
                next = gStatus;
            }

            if (next != gDisplayedStatus) {
                gDisplayedStatus = std::move(next);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        paint(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, kStatusTimer);

        if (gShutdown)
            SetEvent(gShutdown);

        gWindow = nullptr;
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(
        hwnd,
        message,
        wp,
        lp);
}

} // namespace

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int show) {

    HANDLE mutex = CreateMutexW(
        nullptr,
        TRUE,
        L"Local\\FLUX.Injector.GUI.v0.2.59");

    if (!mutex)
        return 1;

    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return 0;
    }

    Gdiplus::GdiplusStartupInput startup{};
    ULONG_PTR token = 0;

    if (Gdiplus::GdiplusStartup(
            &token,
            &startup,
            nullptr) != Gdiplus::Ok) {
        CloseHandle(mutex);
        return 2;
    }

    gFluxFont = CreateFontW(
        -43, 0, 0, 0,
        FW_BOLD,
        TRUE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI Variable Display");

    gInjectorFont = CreateFontW(
        -22, 0, 0, 0,
        FW_BOLD,
        TRUE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI Variable Display");

    gStatusFont = CreateFontW(
        -16, 0, 0, 0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI Variable Text");

    gFooterFont = CreateFontW(
        -13, 0, 0, 0,
        FW_NORMAL,
        TRUE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI Variable Text");

    gBinaryFont = CreateFontW(
        -17, 0, 0, 0,
        FW_BOLD,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        FIXED_PITCH | FF_MODERN,
        L"Cascadia Mono");

    gSurfaceBrush = CreateSolidBrush(kSurface);
    gAppIcon = createSyringeIcon();

    WNDCLASSEXW klass{sizeof(klass)};
    klass.lpfnWndProc = windowProc;
    klass.hInstance = instance;
    klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    klass.hIcon = gAppIcon;
    klass.hIconSm = gAppIcon;
    klass.hbrBackground = gSurfaceBrush;
    klass.lpszClassName = kClass;

    if (!RegisterClassExW(&klass)) {
        if (gAppIcon)
            DestroyIcon(gAppIcon);

        Gdiplus::GdiplusShutdown(token);
        CloseHandle(mutex);
        return 4;
    }

    // Native Windows title bar / frame, fixed-size, minimize + close only.
    const DWORD style =
        WS_OVERLAPPED |
        WS_CAPTION |
        WS_SYSMENU |
        WS_MINIMIZEBOX;

    RECT size{
        0,
        0,
        kClientW,
        kClientH
    };

    AdjustWindowRectEx(
        &size,
        style,
        FALSE,
        0);

    const int width =
        size.right - size.left;

    const int height =
        size.bottom - size.top;

    MONITORINFO info{sizeof(info)};

    GetMonitorInfoW(
        MonitorFromPoint(
            POINT{0, 0},
            MONITOR_DEFAULTTOPRIMARY),
        &info);

    const int x =
        info.rcWork.left +
        (info.rcWork.right - info.rcWork.left - width) / 4;

    const int y =
        info.rcWork.top +
        (info.rcWork.bottom - info.rcWork.top - height) / 2;

    const std::wstring caption =
        std::wstring(L"FLUX Injector ") +
        kVersion;

    HWND hwnd = CreateWindowExW(
        0,
        kClass,
        caption.c_str(),
        style,
        x,
        y,
        width,
        height,
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (!hwnd) {
        if (gAppIcon)
            DestroyIcon(gAppIcon);

        Gdiplus::GdiplusShutdown(token);
        CloseHandle(mutex);
        return 5;
    }

    requestNativeDarkFrame(hwnd);

    gDisplayedStatus = gStatus;

    gShutdown = CreateEventW(
        nullptr,
        TRUE,
        FALSE,
        nullptr);

    if (!gShutdown) {
        DestroyWindow(hwnd);
        return 6;
    }

    const auto directory =
        appDirectory();

    gWorker = std::thread([directory] {
        injector::runAutoInject(
            gShutdown,
            directory,
            [](const std::wstring& text) {
                std::lock_guard<std::mutex> guard(
                    gStatusLock);

                gStatus = text;
            });
    });

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG message{};

    while (GetMessageW(
               &message,
               nullptr,
               0,
               0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (gShutdown)
        SetEvent(gShutdown);

    if (gWorker.joinable())
        gWorker.join();

    if (gShutdown)
        CloseHandle(gShutdown);

    if (gFluxFont)
        DeleteObject(gFluxFont);

    if (gInjectorFont)
        DeleteObject(gInjectorFont);

    if (gStatusFont)
        DeleteObject(gStatusFont);

    if (gFooterFont)
        DeleteObject(gFooterFont);

    if (gBinaryFont)
        DeleteObject(gBinaryFont);

    if (gSurfaceBrush)
        DeleteObject(gSurfaceBrush);

    if (gAppIcon)
        DestroyIcon(gAppIcon);

    Gdiplus::GdiplusShutdown(token);
    CloseHandle(mutex);

    return static_cast<int>(
        message.wParam);
}
