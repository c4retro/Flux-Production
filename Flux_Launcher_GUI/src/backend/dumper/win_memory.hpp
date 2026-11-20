#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <TlHelp32.h>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace flux {
struct ModuleInfo {
    std::wstring name, path;
    std::uint64_t base = 0;
    std::uint32_t image_size = 0;
};
struct SectionImage {
    std::string name;
    std::uint32_t rva = 0;
    std::vector<std::uint8_t> bytes;
};
class ProcessReader {
public:
    ProcessReader() = default;
    ~ProcessReader();
    ProcessReader(const ProcessReader&) = delete;
    ProcessReader& operator=(const ProcessReader&) = delete;
    bool attach(DWORD pid);
    bool read(std::uint64_t addr, void* buf, std::size_t size) const;
    template<typename T> std::optional<T> get(std::uint64_t addr) const {
        T result{};
        if (!read(addr, &result, sizeof(result))) return std::nullopt;
        return result;
    }
    std::string cstring(std::uint64_t addr, std::size_t limit = 128) const;
    std::vector<ModuleInfo> modules() const;
    std::vector<SectionImage> code_sections(const ModuleInfo& m) const;
    std::optional<std::uint32_t> export_rva(const ModuleInfo& module, const char* symbol) const;
    std::optional<std::uint64_t> resolve_rip(std::uint64_t ip) const;
    DWORD pid() const { return pid_; }
    static DWORD find_pid(const std::wstring& process_name);
private:
    HANDLE handle_ = nullptr;
    DWORD pid_ = 0;
};
std::string utf8(const std::wstring& text);
std::string sha256_file(const std::wstring& path);
std::string hex64(std::uint64_t value);
}
#endif
