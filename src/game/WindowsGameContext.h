#pragma once
#include "GameContext.h"
#include "Shared/Windows/Support.h"

namespace flux::game {
class WindowsReadOnlyMemory final : public ReadOnlyMemory {
public:
    explicit WindowsReadOnlyMemory(DWORD pid);
    bool readable(std::uint64_t address,std::size_t size) const noexcept override;
    bool read(std::uint64_t address,std::span<std::byte> bytes) const noexcept override;
private:
    win::UniqueHandle process_;
};
struct InstalledGame {
    GameVersion version;
    std::filesystem::path executable;
    std::string backend, reason;
};
std::string sha256File(const std::filesystem::path& path);
// Win32 may report ERROR_BAD_LENGTH while a target process is loading modules.
// Retry only that transient error; do not retry access failures or other errors.
win::UniqueHandle snapshotGameModules(DWORD pid);
InstalledGame inspectInstalledGame(DWORD pid);
// Read-only, bounded PE section snapshot. No scanning outside the named image.
bool snapshotSection(const WindowsReadOnlyMemory&,const ModuleInfo&,std::string_view section,std::vector<std::byte>& bytes,std::uint64_t& base,std::string& error);
}
