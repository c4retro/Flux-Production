// FLUX Injector v0.2.59: automatic CS2 wait/load. No console, no buttons.
// The approved GDI+/Win11 icon, logo, red frame, and light/dark palette remain.
#include "AutoInject.h"
#include <windows.h>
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
constexpr int kClientW = 398;
constexpr int kClientH = 383;
constexpr UINT_PTR kStatusTimer = 1;
HWND gWindow = nullptr;
HANDLE gShutdown = nullptr;
std::thread gWorker;
std::mutex gStatusLock;
std::wstring gStatus = L"Waiting for Counter-Strike 2...";
std::wstring gDisplayedStatus;
std::unique_ptr<Gdiplus::Image> gLogo;
HFONT gFont = nullptr;
HBRUSH gSurfaceBrush = nullptr;
HBRUSH gBlackBrush = nullptr;
COLORREF gSurface = RGB(248, 249, 252);
COLORREF gText = RGB(34, 34, 37);
bool gDark = false;

std::filesystem::path appDirectory() {
    std::vector<wchar_t> buffer(32768);
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (!length || length >= buffer.size()) return {};
    return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
}
bool windowsDark() {
    DWORD preference = 1, size = sizeof(preference);
    return RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &preference, &size) == ERROR_SUCCESS &&
        preference == 0;
}
void palette(HWND hwnd) {
    gDark = windowsDark();
    gSurface = gDark ? RGB(32, 32, 32) : RGB(248, 249, 252);
    gText = gDark ? RGB(237, 237, 237) : RGB(34, 34, 37);
    if (gSurfaceBrush) DeleteObject(gSurfaceBrush);
    gSurfaceBrush = CreateSolidBrush(gSurface);
    const auto darkAttr = static_cast<DWMWINDOWATTRIBUTE>(20);
    const auto cornerAttr = static_cast<DWMWINDOWATTRIBUTE>(33);
    const BOOL dark = gDark ? TRUE : FALSE;
    const DWORD round = 2;
    DwmSetWindowAttribute(hwnd, darkAttr, &dark, sizeof(dark));
    DwmSetWindowAttribute(hwnd, cornerAttr, &round, sizeof(round));
    InvalidateRect(hwnd, nullptr, TRUE);
}
void paint(HWND hwnd, HDC dc) {
    RECT bounds{};
    GetClientRect(hwnd, &bounds);
    FillRect(dc, &bounds, gSurfaceBrush);
    const RECT art{14, 13, bounds.right - 14, bounds.bottom - 64};
    FillRect(dc, &art, gBlackBrush);
    HPEN red = CreatePen(PS_SOLID, 2, RGB(232, 13, 38));
    const HGDIOBJ previousPen = SelectObject(dc, red);
    const HGDIOBJ previousBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, art.left, art.top, art.right, art.bottom);
    SelectObject(dc, previousBrush);
    SelectObject(dc, previousPen);
    DeleteObject(red);
    if (gLogo && gLogo->GetLastStatus() == Gdiplus::Ok) {
        Gdiplus::Graphics graphics(dc);
        graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        const int width = art.right - art.left - 6;
        const int height = art.bottom - art.top - 6;
        const int square = width < height ? width : height;
        graphics.DrawImage(gLogo.get(), Gdiplus::Rect(
            art.left + (art.right - art.left - square) / 2,
            art.top + (art.bottom - art.top - square) / 2,
            square, square));
    }
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, gFont);
    SetTextColor(dc, gText);
    RECT state{18, bounds.bottom - 57, bounds.right - 18, bounds.bottom - 30};
    DrawTextW(dc, gDisplayedStatus.c_str(), -1, &state,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT footer{bounds.right - 165, bounds.bottom - 26, bounds.right - 18, bounds.bottom - 6};
    DrawTextW(dc, L"c4retro.com", -1, &footer,
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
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
            { std::lock_guard<std::mutex> guard(gStatusLock); next = gStatus; }
            if (next != gDisplayedStatus) {
                gDisplayedStatus = std::move(next);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    case WM_SETTINGCHANGE:
        palette(hwnd);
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
        if (gShutdown) SetEvent(gShutdown);
        gWindow = nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    // Duplicate GUI processes cannot race to inject the same game.
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\FLUX.Injector.GUI.v0.2.59");
    if (!mutex) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(mutex); return 0; }
    Gdiplus::GdiplusStartupInput startup{};
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &startup, nullptr) != Gdiplus::Ok) {
        CloseHandle(mutex);
        return 2;
    }
    const auto directory = appDirectory();
    gLogo = std::make_unique<Gdiplus::Image>((directory / L"FluxLogo.png").c_str());
    if (!gLogo || gLogo->GetLastStatus() != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"FluxLogo.png was not found beside FluxInjector.exe. Rebuild the solution.",
                    L"FLUX Injector", MB_OK | MB_ICONERROR);
        gLogo.reset();
        Gdiplus::GdiplusShutdown(token);
        CloseHandle(mutex);
        return 3;
    }
    gFont = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Variable Text");
    gBlackBrush = CreateSolidBrush(RGB(5, 6, 9));
    WNDCLASSEXW klass{sizeof(klass)};
    klass.lpfnWndProc = windowProc;
    klass.hInstance = instance;
    klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    klass.hIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
                              GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR | LR_SHARED));
    klass.hIconSm = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
                              GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED));
    klass.lpszClassName = kClass;
    if (!RegisterClassExW(&klass)) return 4;
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT size{0, 0, kClientW, kClientH};
    AdjustWindowRectEx(&size, style, FALSE, 0);
    const int width = size.right - size.left, height = size.bottom - size.top;
    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY), &info);
    const int x = info.rcWork.left + (info.rcWork.right - info.rcWork.left - width) / 4;
    const int y = info.rcWork.top + (info.rcWork.bottom - info.rcWork.top - height) / 2;
    HWND hwnd = CreateWindowExW(0, kClass, (std::wstring(L"FLUX Injector ") + kVersion).c_str(),
                                style, x, y, width, height, nullptr, nullptr, instance, nullptr);
    if (!hwnd) return 5;
    palette(hwnd);
    gDisplayedStatus = gStatus;
    gShutdown = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!gShutdown) { DestroyWindow(hwnd); return 6; }
    gWorker = std::thread([directory] {
        injector::runAutoInject(gShutdown, directory, [](const std::wstring& text) {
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
    if (gFont) DeleteObject(gFont);
    if (gSurfaceBrush) DeleteObject(gSurfaceBrush);
    if (gBlackBrush) DeleteObject(gBlackBrush);
    Gdiplus::GdiplusShutdown(token);
    CloseHandle(mutex);
    return static_cast<int>(message.wParam);
}
