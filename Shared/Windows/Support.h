#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <stdexcept>
#include <utility>
#include <mutex>

namespace flux::win {
class UniqueHandle {
public:
    UniqueHandle() = default;
    explicit UniqueHandle(HANDLE handle) noexcept : handle_(handle) {}
    ~UniqueHandle() { reset(); }
    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;
    UniqueHandle(UniqueHandle&& other) noexcept : handle_(other.release()) {}
    UniqueHandle& operator=(UniqueHandle&& other) noexcept { if (this != &other) reset(other.release()); return *this; }
    HANDLE get() const noexcept { return handle_; }
    explicit operator bool() const noexcept { return handle_ && handle_ != INVALID_HANDLE_VALUE; }
    HANDLE release() noexcept { const auto old = handle_; handle_ = nullptr; return old; }
    void reset(HANDLE value = nullptr) noexcept { if (*this) CloseHandle(handle_); handle_ = value; }
private:
    HANDLE handle_ = nullptr;
};
std::filesystem::path appDirectory();
std::filesystem::path moduleDirectory();
std::wstring wide(std::string_view text);
std::string utf8(std::wstring_view text);
std::string win32Error(std::string_view operation, DWORD code);
std::string hrError(std::string_view operation, HRESULT result);
void checkHr(HRESULT result, const char* operation);
std::wstring quoteArgument(std::wstring_view argument);
class Logger {
public:
    void open(const std::filesystem::path& directory, const char* prefix);
    void write(std::string_view text) noexcept;
    void close() noexcept;
    const std::filesystem::path& path() const noexcept { return path_; }
private:
    std::filesystem::path path_;
    std::ofstream stream_;
    std::mutex mutex_;
};
}
