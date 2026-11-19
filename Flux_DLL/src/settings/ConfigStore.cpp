#include "ConfigStore.h"
#include <atomic>
#include <cerrno>
#include <chrono>
#include <fstream>
#include <system_error>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace flux {
namespace {
std::atomic<unsigned long long> sequence{0};
struct TempFile {
    std::filesystem::path path;
    bool owned = false;
    ~TempFile() { std::error_code ignored; if (owned && !path.empty()) std::filesystem::remove(path, ignored); }
};
std::string ioError(const char* operation, int code) {
    return std::string(operation) + " (OS code " + std::to_string(code) + ")";
}
}

bool ConfigStore::save(const Settings& settings, std::string& error) const {
    if (!validate(settings, error)) return false;
    try {
        if (path_.empty() || path_.filename().empty()) { error = "settings filename is empty"; return false; }
        const auto parent = path_.parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        TempFile temp{path_};
        temp.path += ".tmp." + std::to_string(nonce) + "." + std::to_string(sequence.fetch_add(1));
        const std::string bytes = serialize(settings);
#ifdef _WIN32
        const HANDLE file = CreateFileW(temp.path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
        if (file == INVALID_HANDLE_VALUE) { error = ioError("create temporary configuration", static_cast<int>(GetLastError())); return false; }
        temp.owned = true;
        DWORD written = 0;
        const bool wrote = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) != FALSE;
        DWORD failure = wrote ? ERROR_SUCCESS : GetLastError();
        const bool flushed = wrote && written == bytes.size() && FlushFileBuffers(file) != FALSE;
        if (!flushed && failure == ERROR_SUCCESS) failure = written == bytes.size() ? GetLastError() : ERROR_WRITE_FAULT;
        const bool closed = CloseHandle(file) != FALSE;
        if (!closed && failure == ERROR_SUCCESS) failure = GetLastError();
        if (!flushed || !closed) { error = ioError("write/flush configuration", static_cast<int>(failure)); return false; }
        if (!MoveFileExW(temp.path.c_str(), path_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            error = ioError("replace configuration", static_cast<int>(GetLastError())); return false;
        }
#else
        const int file = ::open(temp.path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (file < 0) { error = ioError("create temporary configuration", errno); return false; }
        temp.owned = true;
        std::size_t done = 0;
        int failure = 0;
        while (done < bytes.size()) {
            const auto count = ::write(file, bytes.data() + done, bytes.size() - done);
            if (count < 0 && errno == EINTR) continue;
            if (count <= 0) { failure = count < 0 ? errno : EIO; break; }
            done += static_cast<std::size_t>(count);
        }
        if (!failure && ::fsync(file) != 0) failure = errno;
        if (::close(file) != 0 && !failure) failure = errno;
        if (failure) { error = ioError("write/flush configuration", failure); return false; }
        if (::rename(temp.path.c_str(), path_.c_str()) != 0) { error = ioError("replace configuration", errno); return false; }
#endif
        temp.path.clear();
        error.clear(); return true;
    } catch (const std::exception& e) { error = e.what(); return false; }
}

LoadResult ConfigStore::load(Settings& settings, std::string& error) const {
    try {
        std::error_code ec;
        const bool exists = std::filesystem::exists(path_, ec);
        if (ec) { error = ec.message(); return LoadResult::Rejected; }
        if (!exists) { error = "configuration does not exist; settings unchanged"; return LoadResult::Missing; }
        if (!std::filesystem::is_regular_file(path_)) { error = "configuration is not a regular file"; return LoadResult::Rejected; }
        // Allocate before opening a native handle, so allocation failure
        // cannot leak that handle. The Windows read shares delete access,
        // allowing concurrent atomic replacement of an open profile.
        std::string bytes(kMaxConfigBytes + 1, '\0');
#ifdef _WIN32
        const HANDLE file = CreateFileW(path_.c_str(), GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) { error = ioError("open configuration", static_cast<int>(GetLastError())); return LoadResult::Rejected; }
        DWORD count = 0;
        const bool read = ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) != FALSE;
        const DWORD code = read ? ERROR_SUCCESS : GetLastError();
        CloseHandle(file);
        if (!read) { error = ioError("read configuration", static_cast<int>(code)); return LoadResult::Rejected; }
        bytes.resize(count);
#else
        std::ifstream in(path_, std::ios::binary);
        if (!in) { error = "cannot open configuration for reading"; return LoadResult::Rejected; }
        // Bounded read remains safe even if another writer grows/replaces the file.
        in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        const auto count = in.gcount();
        if (in.bad() || (!in.eof() && in.fail())) { error = "configuration read failed"; return LoadResult::Rejected; }
        bytes.resize(static_cast<std::size_t>(count));
#endif
        return deserialize(bytes, settings, error) ? LoadResult::Loaded : LoadResult::Rejected;
    } catch (const std::exception& e) { error = e.what(); return LoadResult::Rejected; }
}
}
