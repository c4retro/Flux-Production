#pragma once
#ifdef _WIN32
#include "json.hpp"
#include "pattern.hpp"
#include "win_memory.hpp"
#include <filesystem>
#include <functional>
#include <utility>
#include <map>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>
namespace flux {
struct Spec { const char* module; const char* name; const char* signature; bool value_in_module; };
struct ScanResult {
    std::uint32_t match_rva = 0;
    std::vector<std::uint32_t> captured;
    std::size_t hits = 0;
};
class Dumper {
public:
    Dumper(const ProcessReader& proc, std::vector<ModuleInfo> modules,
           std::filesystem::path output_dir);
    void run(bool do_schemas, bool do_interfaces, bool do_buttons);
    void set_cancel_checker(std::function<bool()> checker) { cancel_checker_ = std::move(checker); }
private:
    void abort_if_cancelled() const;
    std::function<bool()> cancel_checker_;
    const ProcessReader& proc_;
    std::filesystem::path output_;
    std::map<std::string,ModuleInfo> mods_;
    std::map<std::string,std::vector<SectionImage>> code_cache_;
    std::map<std::string,std::map<std::string,std::uint32_t>> offset_values_;
    Json diagnostics_ = Json::array();
    Json stages_ = Json::object();
    std::map<std::string,Json> schemas_;
    std::map<std::string,std::map<std::string,std::map<std::string,std::uint32_t>>> schema_fields_;
    std::optional<ScanResult> pattern(const std::string& module, const std::string& signature);
    void offsets();
    void schema();
    void interfaces();
    void buttons();
    std::vector<std::uint64_t> hash_elements(std::uint64_t hash_address,std::size_t max_elements = 25000) const;
    void write(const std::string& file, const Json& data) const;
    void write(const std::string& file, const std::string& data) const;
    void write_headers() const;
    static std::string safe_identifier(std::string value);
    const ModuleInfo* module(const std::string& name) const;
};
}
#endif
