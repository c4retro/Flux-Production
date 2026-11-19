#include "Support.h"
#include <shlobj.h>
#include <cstdio>
#include <limits>
#include <vector>

namespace flux::win {
std::filesystem::path appDirectory() {
    PWSTR raw = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &raw);
    if (FAILED(result)) throw std::runtime_error(hrError("SHGetKnownFolderPath", result));
    std::filesystem::path path;
    try { path = std::filesystem::path(raw) / L"Flux"; }
    catch (...) { CoTaskMemFree(raw); throw; }
    CoTaskMemFree(raw);
    return path;
}
std::filesystem::path moduleDirectory() {
    std::vector<wchar_t> buffer(512);
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (!length) throw std::runtime_error(win32Error("GetModuleFileNameW", GetLastError()));
        if (length < buffer.size()) return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
        if (buffer.size() >= 32768) throw std::runtime_error("executable path exceeds supported length");
        buffer.resize(buffer.size() * 2);
    }
}
std::wstring wide(std::string_view text) {
    if (text.empty()) return {};
    if (text.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)())) throw std::runtime_error("UTF-8 text too long");
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (!count) throw std::runtime_error(win32Error("MultiByteToWideChar", GetLastError()));
    std::wstring output(static_cast<std::size_t>(count), L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), output.data(), count))
        throw std::runtime_error(win32Error("MultiByteToWideChar", GetLastError()));
    return output;
}
std::string utf8(std::wstring_view text) {
    if (text.empty()) return {};
    if (text.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)())) throw std::runtime_error("wide text too long");
    const int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (!count) throw std::runtime_error(win32Error("WideCharToMultiByte", GetLastError()));
    std::string output(static_cast<std::size_t>(count), '\0');
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), output.data(), count, nullptr, nullptr))
        throw std::runtime_error(win32Error("WideCharToMultiByte", GetLastError()));
    return output;
}
std::string win32Error(std::string_view operation, DWORD code) {
    wchar_t* message = nullptr;
    const DWORD size = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, 0, reinterpret_cast<wchar_t*>(&message), 0, nullptr);
    std::string detail;
    if (size && message) {
        try { detail = utf8(std::wstring_view(message, size)); }
        catch (...) { LocalFree(message); throw; }
        LocalFree(message);
        while (!detail.empty() && (detail.back() == '\r' || detail.back() == '\n')) detail.pop_back();
    }
    return std::string(operation) + " failed (Win32 " + std::to_string(code) + "): " + detail;
}
std::string hrError(std::string_view operation, HRESULT result) {
    char hex[16]{};
    std::snprintf(hex, sizeof(hex), "0x%08lX", static_cast<unsigned long>(result));
    return std::string(operation) + " failed (HRESULT " + hex + ")";
}
void checkHr(HRESULT result, const char* operation) { if (FAILED(result)) throw std::runtime_error(hrError(operation, result)); }

std::wstring quoteArgument(std::wstring_view argument) {
    std::wstring output = L"\"";
    std::size_t slashes = 0;
    for (const wchar_t c : argument) {
        if (c == L'\\') { ++slashes; continue; }
        if (c == L'"') { output.append(slashes * 2 + 1, L'\\'); output += c; }
        else { output.append(slashes, L'\\'); output += c; }
        slashes = 0;
    }
    output.append(slashes * 2, L'\\'); output += L'"';
    return output;
}
void Logger::open(const std::filesystem::path& directory, const char* prefix) {
    std::filesystem::create_directories(directory);
    path_ = directory / (std::string(prefix) + "-" + std::to_string(GetCurrentProcessId()) + ".log");
    stream_.open(path_, std::ios::out | std::ios::app | std::ios::binary);
    if (!stream_) throw std::runtime_error("cannot open log: " + utf8(path_.wstring()));
    write("session started");
}
void Logger::write(std::string_view text) noexcept {
    try {
        std::lock_guard lock(mutex_);
        SYSTEMTIME now{}; GetSystemTime(&now);
        char stamp[48]{};
        std::snprintf(stamp, sizeof(stamp), "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ ",
            static_cast<unsigned>(now.wYear), static_cast<unsigned>(now.wMonth), static_cast<unsigned>(now.wDay),
            static_cast<unsigned>(now.wHour), static_cast<unsigned>(now.wMinute), static_cast<unsigned>(now.wSecond), static_cast<unsigned>(now.wMilliseconds));
        stream_ << stamp << text << '\n'; stream_.flush();
        const std::string debug = std::string(stamp) + std::string(text) + '\n';
        OutputDebugStringA(debug.c_str());
    } catch (...) { OutputDebugStringA("Flux log write failed\n"); }
}
void Logger::close() noexcept { try { std::lock_guard lock(mutex_); stream_.close(); } catch (...) {} }
}
