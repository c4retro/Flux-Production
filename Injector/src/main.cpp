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
constexpr int kLogoResourceId = 102;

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

HFONT gStatusFont = nullptr;
HFONT gFooterFont = nullptr;

HBRUSH gSurfaceBrush = nullptr;
HICON gAppIcon = nullptr;
IStream* gLogoStream = nullptr;
Gdiplus::Bitmap* gLogoBitmap = nullptr;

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

bool loadEmbeddedLogo(HINSTANCE instance) {
    HRSRC resource = FindResourceW(
        instance,
        MAKEINTRESOURCEW(kLogoResourceId),
        RT_RCDATA);

    if (!resource)
        return false;

    HGLOBAL loaded = LoadResource(instance, resource);
    const DWORD size = SizeofResource(instance, resource);
    const void* bytes = loaded ? LockResource(loaded) : nullptr;

    if (!bytes || size == 0)
        return false;

    HGLOBAL copy = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!copy)
        return false;

    void* destination = GlobalLock(copy);
    if (!destination) {
        GlobalFree(copy);
        return false;
    }

    CopyMemory(destination, bytes, size);
    GlobalUnlock(copy);

    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(copy, TRUE, &stream))) {
        GlobalFree(copy);
        return false;
    }

    auto* bitmap = Gdiplus::Bitmap::FromStream(stream, FALSE);
    if (!bitmap || bitmap->GetLastStatus() != Gdiplus::Ok) {
        delete bitmap;
        stream->Release();
        return false;
    }

    gLogoStream = stream;
    gLogoBitmap = bitmap;
    return true;
}

void drawApprovedLogo(HDC dc, const RECT& bounds) {
    if (!gLogoBitmap)
        return;

    Gdiplus::Graphics graphics(dc);
    graphics.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    graphics.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

    // Keep the approved artwork as one centered unit. The PNG already owns
    // the syringe / FLUX / Injector alignment, so never position those pieces
    // independently in GDI again.
    constexpr int drawWidth = 244;
    constexpr int drawHeight = 266;
    constexpr int drawTop = 16;

    const int clientWidth = bounds.right - bounds.left;
    const int drawLeft = bounds.left + (clientWidth - drawWidth) / 2;

    graphics.DrawImage(
        gLogoBitmap,
        Gdiplus::Rect(
            drawLeft,
            drawTop,
            drawWidth,
            drawHeight));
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

    drawApprovedLogo(dc, bounds);

    const DisplayState state =
        displayStateFor(gDisplayedStatus);

    // Deliberately smaller than the earlier concept render.
    RECT statusRect{
        32,
        292,
        bounds.right - 32,
        322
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

    gSurfaceBrush = CreateSolidBrush(kSurface);

    if (!loadEmbeddedLogo(instance)) {
        if (gSurfaceBrush)
            DeleteObject(gSurfaceBrush);

        Gdiplus::GdiplusShutdown(token);
        CloseHandle(mutex);
        return 3;
    }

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

    gWorker = std::thread([directory, hwnd] {
        const auto reason = injector::runAutoInject(
            gShutdown,
            directory,
            [](const std::wstring& text) {
                std::lock_guard<std::mutex> guard(
                    gStatusLock);

                gStatus = text;
            });

        if (reason == injector::AutoInjectExitReason::GameExited)
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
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

    if (gStatusFont)
        DeleteObject(gStatusFont);

    if (gFooterFont)
        DeleteObject(gFooterFont);

    if (gSurfaceBrush)
        DeleteObject(gSurfaceBrush);

    if (gAppIcon)
        DestroyIcon(gAppIcon);

    delete gLogoBitmap;
    gLogoBitmap = nullptr;

    if (gLogoStream) {
        gLogoStream->Release();
        gLogoStream = nullptr;
    }

    Gdiplus::GdiplusShutdown(token);
    CloseHandle(mutex);

    return static_cast<int>(
        message.wParam);
}
