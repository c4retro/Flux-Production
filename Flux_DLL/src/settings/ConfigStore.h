#pragma once
#include "Shared/Types/Settings.h"
#include <filesystem>

namespace flux {
enum class LoadResult { Loaded, Missing, Rejected };
class ConfigStore {
public:
    explicit ConfigStore(std::filesystem::path path) : path_(std::move(path)) {}
    const std::filesystem::path& path() const noexcept { return path_; }
    bool save(const Settings& settings, std::string& error) const;
    LoadResult load(Settings& settings, std::string& error) const;
private:
    std::filesystem::path path_;
};
}
