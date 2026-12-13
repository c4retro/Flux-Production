// FLUX Injector v0.2.59.1
// Compact automatic loader shell. Presentation only; injection flow lives in AutoInject.cpp.
#include "AutoInject.h"
#include <windows.h>
#include <windowsx.h>
#include <objidl.h> // Required before GDI+ with WIN32_LEAN_AND_MEAN
#include <gdiplus.h>
#include <dwmapi.h>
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

constexpr int kClientW = 440;
constexpr int kClientH = 244;

constexpr UINT_PTR kStatusTimer = 1;

constexpr COLORREF kBackground = RGB(13, 13, 15);
constexpr COLORREF kPanel = RGB(18, 18, 21);
constexpr COLORREF kPanelRaised = RGB(24, 24, 28);
constexpr COLORREF kText = RGB(238, 238, 241);
constexpr COLORREF kMuted = RGB(145, 145, 153);
constexpr COLORREF kDivider = RGB(36, 36, 42);
constexpr COLORREF kRed = RGB(232, 47, 57);
constexpr COLORREF kGreen = RGB(76, 218, 92);
constexpr COLORREF kError = RGB(226, 88, 88);

constexpr RECT kMinimizeRect{374, 12, 402, 40};
constexpr RECT kCloseRect{404, 12, 432, 40};
constexpr RECT kBodyRect{18, 72, 422, 190};

HWND gWindow = nullptr;
HANDLE gShutdown = nullptr;
std::thread gWorker;
std::mutex gStatusLock;
std::wstring gStatus = L"Waiting for Counter-Strike 2...";
std::wstring gDisplayedStatus;
std::unique_ptr<Gdiplus::Image> gLogo;

HFONT gBrandFont = nullptr;
HFONT gTitleFont = nullptr;
HFONT gStatusFont = nullptr;
HFONT gUiFont = nullptr;
HFONT gSmallFont = nullptr;

HBRUSH gBackgroundBrush = nullptr;
HBRUSH gPanelBrush = nullptr;

bool pointIn(const RECT& rect, POINT point) {
    return PtInRect(&rect, point) != FALSE;
}

std::filesystem::path appDirectory() {
    std::vector<wchar_t> buffer(32768);
    const DWORD length =
        GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (!length || length >= buffer.size()) return {};
    return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
}

void requestSmallRoundedCorners(HWND hwnd) {
    constexpr DWORD DWMWA_WINDOW_CORNER_PREFERENCE = 33;
    constexpr int DWMWCP_ROUNDSMALL = 3;

    const int preference = DWMWCP_ROUNDSMALL;
    (void)DwmSetWindowAttribute(
        hwnd,
        static_cast<DWMWINDOWATTRIBUTE>(DWMWA_WINDOW_CORNER_PREFERENCE),
        &preference,
        sizeof(preference));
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

void fillRounded(HDC dc, const RECT& rect, COLORREF color, int radius = 10) {
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_NULL, 0, color);
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);

    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);

    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void outlineRounded(
    HDC dc,
    const RECT& rect,
    COLORREF color,
    int width = 1,
    int radius = 10) {

    HPEN pen = CreatePen(PS_SOLID, width, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));

    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);

    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

std::wstring primaryStatus(const std::wstring& detail) {
    if (detail.find(L"Multiple CS2") != std::wstring::npos)
        return L"CS2 Conflict";
    if (detail.find(L"failed") != std::wstring::npos ||
        detail.find(L"error") != std::wstring::npos ||
        detail.find(L"Error") != std::wstring::npos)
        return L"Failed";
    if (detail.find(L"FLUX active") != std::wstring::npos ||
        detail.find(L"FLUX ready") != std::wstring::npos ||
        detail.find(L"FLUX loaded") != std::wstring::npos ||
        detail.find(L"already loaded") != std::wstring::npos)
        return L"Ready!";
    if (detail.find(L"Loading FLUX") != std::wstring::npos)
        return L"Injecting";
    if (detail.find(L"CS2 found") != std::wstring::npos ||
        detail.find(L"CS2 detected") != std::wstring::npos ||
        detail.find(L"game readiness") != std::wstring::npos ||
        detail.find(L"DX11 modules") != std::wstring::npos)
        return L"CS2 Found";
    return L"Waiting for CS2";
}

COLORREF primaryStatusColor(const std::wstring& primary) {
    if (primary == L"Ready!") return kGreen;
    if (primary == L"Failed" || primary == L"CS2 Conflict") return kError;
    return kText;
}

void drawLogo(HDC dc) {
    if (!gLogo || gLogo->GetLastStatus() != Gdiplus::Ok) return;

    Gdiplus::Graphics graphics(dc);
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    graphics.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);

    const int boxX = kBodyRect.left + 18;
    const int boxY = kBodyRect.top + 18;
    const int boxW = 78;
    const int boxH = 78;

    const UINT sourceW = gLogo->GetWidth();
    const UINT sourceH = gLogo->GetHeight();
    if (!sourceW || !sourceH) return;

    const double scaleX = static_cast<double>(boxW) / sourceW;
    const double scaleY = static_cast<double>(boxH) / sourceH;
    const double scale = scaleX < scaleY ? scaleX : scaleY;

    const int drawW = static_cast<int>(sourceW * scale);
    const int drawH = static_cast<int>(sourceH * scale);
    const int drawX = boxX + (boxW - drawW) / 2;
    const int drawY = boxY + (boxH - drawH) / 2;

    graphics.DrawImage(gLogo.get(), Gdiplus::Rect(drawX, drawY, drawW, drawH));
}

void paint(HWND hwnd, HDC paintDc) {
    RECT client{};
    GetClientRect(hwnd, &client);

    HDC dc = CreateCompatibleDC(paintDc);
    HBITMAP bitmap = CreateCompatibleBitmap(paintDc, client.right, client.bottom);
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);

    FillRect(dc, &client, gBackgroundBrush);

    // Header branding follows the compact FLUX Lab visual language.
    RECT brand{18, 7, 113, 59};
    drawText(dc, L"FLUX", brand, gBrandFont, kText);

    RECT injector{105, 15, 190, 55};
    drawText(dc, L"Injector", injector, gTitleFont, kRed);

    HPEN accent = CreatePen(PS_SOLID, 2, kRed);
    HGDIOBJ oldAccent = SelectObject(dc, accent);
    MoveToEx(dc, 199, 16, nullptr);
    LineTo(dc, 199, 52);
    SelectObject(dc, oldAccent);
    DeleteObject(accent);

    RECT version{215, 14, 324, 54};
    drawText(dc, kVersion, version, gUiFont, kMuted);

    drawText(
        dc,
        L"\u2212",
        kMinimizeRect,
        gTitleFont,
        kText,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    drawText(
        dc,
        L"\u00D7",
        kCloseRect,
        gTitleFont,
        kText,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    fillRounded(dc, kBodyRect, kPanel, 10);
    outlineRounded(dc, kBodyRect, kDivider, 1, 10);

    drawLogo(dc);

    HPEN divider = CreatePen(PS_SOLID, 1, kDivider);
    HGDIOBJ oldDivider = SelectObject(dc, divider);
    MoveToEx(dc, 124, kBodyRect.top + 14, nullptr);
    LineTo(dc, 124, kBodyRect.bottom - 14);
    SelectObject(dc, oldDivider);
    DeleteObject(divider);

    RECT label{146, kBodyRect.top + 14, 300, kBodyRect.top + 38};
    drawText(dc, L"STATUS", label, gSmallFont, kMuted);

    const std::wstring primary = primaryStatus(gDisplayedStatus);
    const COLORREF stateColor = primaryStatusColor(primary);

    HBRUSH stateBrush = CreateSolidBrush(stateColor);
    HGDIOBJ oldStateBrush = SelectObject(dc, stateBrush);
    HGDIOBJ oldStatePen = SelectObject(dc, GetStockObject(NULL_PEN));
    Ellipse(dc, 148, kBodyRect.top + 48, 160, kBodyRect.top + 60);
    SelectObject(dc, oldStatePen);
    SelectObject(dc, oldStateBrush);
    DeleteObject(stateBrush);

    RECT state{171, kBodyRect.top + 37, 400, kBodyRect.top + 72};
    drawText(dc, primary.c_str(), state, gStatusFont, stateColor);

    RECT detail{146, kBodyRect.top + 71, 400, kBodyRect.bottom - 12};
    drawText(
        dc,
        gDisplayedStatus.c_str(),
        detail,
        gSmallFont,
        kMuted,
        DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);

    RECT footerLeft{18, 202, 238, 230};
    drawText(dc, L"Automatic CS2 loader", footerLeft, gSmallFont, kMuted);

    RECT footerRight{252, 202, 422, 230};
    drawText(
        dc,
        L"c4retro.com",
        footerRight,
        gUiFont,
        kText,
        DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    BitBlt(paintDc, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);

    SelectObject(dc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
    case WM_CREATE:
        gWindow = hwnd;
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
        POINT point{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};

        if (pointIn(kMinimizeRect, point)) {
            ShowWindow(hwnd, SW_MINIMIZE);
            return 0;
        }

        if (pointIn(kCloseRect, point)) {
            SendMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }

        if (point.y < 64) {
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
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
        if (gShutdown) SetEvent(gShutdown);
        gWindow = nullptr;
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, message, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    // Duplicate GUI processes cannot race to inject the same game.
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\FLUX.Injector.GUI.v0.2.59");
    if (!mutex) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return 0;
    }

    Gdiplus::GdiplusStartupInput startup{};
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &startup, nullptr) != Gdiplus::Ok) {
        CloseHandle(mutex);
        return 2;
    }

    const auto directory = appDirectory();
    gLogo = std::make_unique<Gdiplus::Image>((directory / L"FluxLogo.png").c_str());
    if (!gLogo || gLogo->GetLastStatus() != Gdiplus::Ok) {
        MessageBoxW(
            nullptr,
            L"FluxLogo.png was not found beside FluxInjector.exe. Rebuild the solution.",
            L"FLUX Injector",
            MB_OK | MB_ICONERROR);

        gLogo.reset();
        Gdiplus::GdiplusShutdown(token);
        CloseHandle(mutex);
        return 3;
    }

    gBrandFont = CreateFontW(
        -34, 0, 0, 0, FW_BOLD, TRUE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Variable Display");

    gTitleFont = CreateFontW(
        -20, 0, 0, 0, FW_BOLD, TRUE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Variable Display");

    gStatusFont = CreateFontW(
        -20, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Variable Text");

    gUiFont = CreateFontW(
        -15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Variable Text");

    gSmallFont = CreateFontW(
        -13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Variable Text");

    gBackgroundBrush = CreateSolidBrush(kBackground);
    gPanelBrush = CreateSolidBrush(kPanel);

    WNDCLASSEXW klass{sizeof(klass)};
    klass.lpfnWndProc = windowProc;
    klass.hInstance = instance;
    klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    klass.hIcon = static_cast<HICON>(LoadImageW(
        instance,
        MAKEINTRESOURCEW(101),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),
        GetSystemMetrics(SM_CYICON),
        LR_DEFAULTCOLOR | LR_SHARED));
    klass.hIconSm = static_cast<HICON>(LoadImageW(
        instance,
        MAKEINTRESOURCEW(101),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR | LR_SHARED));
    klass.lpszClassName = kClass;

    if (!RegisterClassExW(&klass)) return 4;

    const DWORD style = WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX;

    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(
        MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY),
        &info);

    const int x =
        info.rcWork.left + (info.rcWork.right - info.rcWork.left - kClientW) / 4;
    const int y =
        info.rcWork.top + (info.rcWork.bottom - info.rcWork.top - kClientH) / 2;

    HWND hwnd = CreateWindowExW(
        0,
        kClass,
        L"FLUX Injector",
        style,
        x,
        y,
        kClientW,
        kClientH,
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (!hwnd) return 5;

    requestSmallRoundedCorners(hwnd);

    gDisplayedStatus = gStatus;
    gShutdown = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!gShutdown) {
        DestroyWindow(hwnd);
        return 6;
    }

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

    if (gShutdown) SetEvent(gShutdown);
    if (gWorker.joinable()) gWorker.join();
    if (gShutdown) CloseHandle(gShutdown);

    gLogo.reset();

    if (gBrandFont) DeleteObject(gBrandFont);
    if (gTitleFont) DeleteObject(gTitleFont);
    if (gStatusFont) DeleteObject(gStatusFont);
    if (gUiFont) DeleteObject(gUiFont);
    if (gSmallFont) DeleteObject(gSmallFont);

    if (gBackgroundBrush) DeleteObject(gBackgroundBrush);
    if (gPanelBrush) DeleteObject(gPanelBrush);

    Gdiplus::GdiplusShutdown(token);
    CloseHandle(mutex);
    return static_cast<int>(message.wParam);
}
