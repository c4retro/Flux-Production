// FLUX Injector v0.2.59.1
// Compact fixed-size borderless shell. Injection mechanics remain in AutoInject.cpp.
#include "AutoInject.h"

#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <dwmapi.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")

namespace {

constexpr wchar_t kClass[] = L"FluxAutomaticInjectorV0259";
constexpr wchar_t kVersion[] = L"v0.2.59.1";
constexpr int kLogoResourceId = 102;

constexpr int kClientW = 398;
constexpr int kClientH = 383;
constexpr UINT_PTR kStatusTimer = 1;

constexpr COLORREF kBackground = RGB(13, 13, 15);
constexpr COLORREF kText = RGB(238, 238, 241);
constexpr COLORREF kMuted = RGB(145, 145, 153);
constexpr COLORREF kRed = RGB(232, 47, 57);
constexpr COLORREF kGreen = RGB(76, 218, 92);

constexpr RECT kMinimizeRect{332, 12, 360, 40};
constexpr RECT kCloseRect{362, 12, 390, 40};

HWND gWindow = nullptr;
HANDLE gShutdown = nullptr;
std::thread gWorker;
std::mutex gStatusLock;

std::wstring gStatus = L"Waiting for Counter-Strike 2...";
std::wstring gDisplayedStatus;

std::unique_ptr<Gdiplus::Image> gLogo;
IStream* gLogoStream = nullptr;

HFONT gFluxFont = nullptr;
HFONT gInjectorFont = nullptr;
HFONT gSmallFont = nullptr;
HFONT gStatusFont = nullptr;

HBRUSH gBackgroundBrush = nullptr;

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

bool pointIn(const RECT& rect, POINT point) {
    return PtInRect(&rect, point) != FALSE;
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

std::unique_ptr<Gdiplus::Image> loadEmbeddedLogo(HINSTANCE instance) {
    HRSRC resource = FindResourceW(
        instance,
        MAKEINTRESOURCEW(kLogoResourceId),
        RT_RCDATA);

    if (!resource)
        return {};

    HGLOBAL loaded = LoadResource(instance, resource);
    if (!loaded)
        return {};

    const DWORD size = SizeofResource(instance, resource);
    const void* bytes = LockResource(loaded);
    if (!bytes || !size)
        return {};

    HGLOBAL copy = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!copy)
        return {};

    void* destination = GlobalLock(copy);
    if (!destination) {
        GlobalFree(copy);
        return {};
    }

    std::memcpy(destination, bytes, size);
    GlobalUnlock(copy);

    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(copy, TRUE, &stream))) {
        GlobalFree(copy);
        return {};
    }

    auto image = std::unique_ptr<Gdiplus::Image>(
        Gdiplus::Image::FromStream(stream, FALSE));

    if (!image || image->GetLastStatus() != Gdiplus::Ok) {
        image.reset();
        stream->Release();
        return {};
    }

    gLogoStream = stream;
    return image;
}

void requestWindowTreatment(HWND hwnd) {
    constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE = 20;
    constexpr DWORD DWMWA_WINDOW_CORNER_PREFERENCE = 33;
    constexpr int DWMWCP_ROUNDSMALL = 3;

    const BOOL dark = TRUE;
    const int corner = DWMWCP_ROUNDSMALL;

    (void)DwmSetWindowAttribute(
        hwnd,
        static_cast<DWMWINDOWATTRIBUTE>(DWMWA_USE_IMMERSIVE_DARK_MODE),
        &dark,
        sizeof(dark));

    (void)DwmSetWindowAttribute(
        hwnd,
        static_cast<DWMWINDOWATTRIBUTE>(DWMWA_WINDOW_CORNER_PREFERENCE),
        &corner,
        sizeof(corner));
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

void drawLogo(HDC dc, const RECT& area) {
    if (!gLogo || gLogo->GetLastStatus() != Gdiplus::Ok)
        return;

    const UINT sourceW = gLogo->GetWidth();
    const UINT sourceH = gLogo->GetHeight();

    if (!sourceW || !sourceH)
        return;

    const int maxW = area.right - area.left;
    const int maxH = area.bottom - area.top;

    const double scale = std::min(
        static_cast<double>(maxW) / sourceW,
        static_cast<double>(maxH) / sourceH);

    const int drawW = std::max(
        1,
        static_cast<int>(sourceW * scale));

    const int drawH = std::max(
        1,
        static_cast<int>(sourceH * scale));

    const int x = area.left + (maxW - drawW) / 2;
    const int y = area.top + (maxH - drawH) / 2;

    Gdiplus::Graphics graphics(dc);
    graphics.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    graphics.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);

    graphics.DrawImage(
        gLogo.get(),
        Gdiplus::Rect(x, y, drawW, drawH));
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

    FillRect(dc, &bounds, gBackgroundBrush);

    RECT fluxRect{18, 7, 100, 51};
    drawText(
        dc,
        L"FLUX",
        fluxRect,
        gFluxFont,
        kText);

    RECT injectorRect{96, 11, 188, 49};
    drawText(
        dc,
        L"Injector",
        injectorRect,
        gInjectorFont,
        kRed);

    HPEN accent = CreatePen(PS_SOLID, 2, kRed);
    HGDIOBJ oldPen = SelectObject(dc, accent);
    MoveToEx(dc, 194, 15, nullptr);
    LineTo(dc, 194, 45);
    SelectObject(dc, oldPen);
    DeleteObject(accent);

    RECT versionRect{206, 10, 300, 50};
    drawText(
        dc,
        kVersion,
        versionRect,
        gSmallFont,
        kMuted);

    drawText(
        dc,
        L"\u2212",
        kMinimizeRect,
        gInjectorFont,
        kText,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    drawText(
        dc,
        L"\u00D7",
        kCloseRect,
        gInjectorFont,
        kText,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    const RECT logoArea{72, 64, 326, 266};
    drawLogo(dc, logoArea);

    const DisplayState state =
        displayStateFor(gDisplayedStatus);

    RECT statusRect{24, 276, bounds.right - 24, 316};
    drawText(
        dc,
        displayText(state),
        statusRect,
        gStatusFont,
        displayColor(state),
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    RECT footer{bounds.right - 166, 344, bounds.right - 16, 370};
    drawText(
        dc,
        L"c4retro.com",
        footer,
        gSmallFont,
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
        requestWindowTreatment(hwnd);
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

    case WM_LBUTTONDOWN: {
        POINT point{
            GET_X_LPARAM(lp),
            GET_Y_LPARAM(lp)
        };

        if (pointIn(kMinimizeRect, point)) {
            ShowWindow(hwnd, SW_MINIMIZE);
            return 0;
        }

        if (pointIn(kCloseRect, point)) {
            SendMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }

        if (point.y < 56) {
            ReleaseCapture();
            SendMessageW(
                hwnd,
                WM_NCLBUTTONDOWN,
                HTCAPTION,
                0);
        }

        return 0;
    }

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

    return DefWindowProcW(hwnd, message, wp, lp);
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

    gLogo = loadEmbeddedLogo(instance);

    if (!gLogo || gLogo->GetLastStatus() != Gdiplus::Ok) {
        MessageBoxW(
            nullptr,
            L"The embedded FLUX Injector logo resource could not be loaded.",
            L"FLUX Injector",
            MB_OK | MB_ICONERROR);

        gLogo.reset();

        if (gLogoStream) {
            gLogoStream->Release();
            gLogoStream = nullptr;
        }

        Gdiplus::GdiplusShutdown(token);
        CloseHandle(mutex);
        return 3;
    }

    gFluxFont = CreateFontW(
        -29, 0, 0, 0,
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
        -21, 0, 0, 0,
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

    gSmallFont = CreateFontW(
        -14, 0, 0, 0,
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

    gStatusFont = CreateFontW(
        -18, 0, 0, 0,
        FW_SEMIBOLD,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI Variable Text");

    gBackgroundBrush = CreateSolidBrush(kBackground);

    WNDCLASSEXW klass{sizeof(klass)};
    klass.lpfnWndProc = windowProc;
    klass.hInstance = instance;
    klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);

    klass.hIcon = static_cast<HICON>(
        LoadImageW(
            instance,
            MAKEINTRESOURCEW(101),
            IMAGE_ICON,
            GetSystemMetrics(SM_CXICON),
            GetSystemMetrics(SM_CYICON),
            LR_DEFAULTCOLOR | LR_SHARED));

    klass.hIconSm = static_cast<HICON>(
        LoadImageW(
            instance,
            MAKEINTRESOURCEW(101),
            IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON),
            GetSystemMetrics(SM_CYSMICON),
            LR_DEFAULTCOLOR | LR_SHARED));

    klass.lpszClassName = kClass;

    if (!RegisterClassExW(&klass)) {
        Gdiplus::GdiplusShutdown(token);
        CloseHandle(mutex);
        return 4;
    }

    const DWORD style =
        WS_POPUP |
        WS_SYSMENU |
        WS_MINIMIZEBOX;

    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(
        MonitorFromPoint(
            POINT{0, 0},
            MONITOR_DEFAULTTOPRIMARY),
        &info);

    const int x =
        info.rcWork.left +
        (info.rcWork.right - info.rcWork.left - kClientW) / 4;

    const int y =
        info.rcWork.top +
        (info.rcWork.bottom - info.rcWork.top - kClientH) / 2;

    HWND hwnd = CreateWindowExW(
        0,
        kClass,
        (std::wstring(L"FLUX Injector ") + kVersion).c_str(),
        style,
        x,
        y,
        kClientW,
        kClientH,
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (!hwnd) {
        Gdiplus::GdiplusShutdown(token);
        CloseHandle(mutex);
        return 5;
    }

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

    const auto directory = appDirectory();

    gWorker = std::thread([directory] {
        injector::runAutoInject(
            gShutdown,
            directory,
            [](const std::wstring& text) {
                std::lock_guard<std::mutex> guard(gStatusLock);
                gStatus = text;
            });
    });

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG message{};

    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (gShutdown)
        SetEvent(gShutdown);

    if (gWorker.joinable())
        gWorker.join();

    if (gShutdown)
        CloseHandle(gShutdown);

    gLogo.reset();

    if (gLogoStream) {
        gLogoStream->Release();
        gLogoStream = nullptr;
    }

    if (gFluxFont)
        DeleteObject(gFluxFont);

    if (gInjectorFont)
        DeleteObject(gInjectorFont);

    if (gSmallFont)
        DeleteObject(gSmallFont);

    if (gStatusFont)
        DeleteObject(gStatusFont);

    if (gBackgroundBrush)
        DeleteObject(gBackgroundBrush);

    Gdiplus::GdiplusShutdown(token);
    CloseHandle(mutex);

    return static_cast<int>(message.wParam);
}
