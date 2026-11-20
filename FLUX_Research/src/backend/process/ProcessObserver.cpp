#include "ProcessObserver.h"
#include <tlhelp32.h>

std::vector<ObservedProcess> observeCs2() {
    flux::win::UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snapshot) throw std::runtime_error(flux::win::win32Error("CreateToolhelp32Snapshot", GetLastError()));
    std::vector<ObservedProcess> result;
    PROCESSENTRY32W item{}; item.dwSize = sizeof(item);
    if (!Process32FirstW(snapshot.get(), &item)) {
        const DWORD code = GetLastError();
        if (code != ERROR_NO_MORE_FILES) throw std::runtime_error(flux::win::win32Error("Process32FirstW", code));
        return result;
    }
    do { if (_wcsicmp(item.szExeFile, L"cs2.exe") == 0) result.push_back({item.th32ProcessID, false}); }
    while (Process32NextW(snapshot.get(), &item));
    const DWORD code = GetLastError();
    if (code != ERROR_NO_MORE_FILES) throw std::runtime_error(flux::win::win32Error("Process32NextW", code));
    if (!result.empty()) {
        const auto callback = [](HWND window, LPARAM data) -> BOOL {
            DWORD pid = 0; GetWindowThreadProcessId(window, &pid);
            if (IsWindowVisible(window) && GetWindow(window, GW_OWNER) == nullptr) {
                for (auto& item : *reinterpret_cast<std::vector<ObservedProcess>*>(data)) if (item.pid == pid) item.visibleWindow = true;
            }
            return TRUE;
        };
        if (!EnumWindows(callback, reinterpret_cast<LPARAM>(&result))) throw std::runtime_error(flux::win::win32Error("EnumWindows", GetLastError()));
    }
    return result;
}
