#pragma once
// Self-contained, UTF-8 JSON serializer; no external dependencies.
#include <cstdint>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace flux {
class Json {
public:
    using Object = std::map<std::string, Json>;
    using Array = std::vector<Json>;
    using Value = std::variant<std::nullptr_t, bool, std::int64_t, std::uint64_t, std::string, Object, Array>;
    Json() : value_(nullptr) {}
    Json(std::nullptr_t) : value_(nullptr) {}
    Json(bool v) : value_(v) {}
    Json(int v) : value_(std::int64_t(v)) {}
    Json(unsigned v) : value_(std::uint64_t(v)) {}
    Json(long v) : value_(std::int64_t(v)) {}
    Json(unsigned long v) : value_(std::uint64_t(v)) {}
    Json(long long v) : value_(std::int64_t(v)) {}
    Json(unsigned long long v) : value_(std::uint64_t(v)) {}
    Json(const char* v) : value_(std::string(v ? v : "")) {}
    Json(std::string v) : value_(std::move(v)) {}
    Json(Object v) : value_(std::move(v)) {}
    Json(Array v) : value_(std::move(v)) {}
    static Json object() { return Object{}; }
    static Json array() { return Array{}; }
    Json& operator[](const std::string& key) {
        if (!std::holds_alternative<Object>(value_)) value_ = Object{};
        return std::get<Object>(value_)[key];
    }
    void push(Json entry) {
        if (!std::holds_alternative<Array>(value_)) value_ = Array{};
        std::get<Array>(value_).push_back(std::move(entry));
    }
    std::string dump(int indent = 2) const {
        std::string result;
        serialize(result, indent, 0);
        result.push_back('\n');
        return result;
    }
    bool is_empty_object() const {
        return std::holds_alternative<Object>(value_) && std::get<Object>(value_).empty();
    }
private:
    static void quoted(std::string& out, const std::string& str) {
        out.push_back('"');
        constexpr char hex[] = "0123456789abcdef";
        for (const unsigned char c : str) {
            switch(c) {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20) {
                        out += "\\u00"; out.push_back(hex[c >> 4]); out.push_back(hex[c & 15]);
                    } else out.push_back(static_cast<char>(c));
            }
        }
        out.push_back('"');
    }
    static void pad(std::string& result, int indent, int depth) {
        if (indent > 0) result.append(std::size_t(indent * depth), ' ');
    }
    void serialize(std::string& out, int indent, int depth) const {
        if (std::holds_alternative<std::nullptr_t>(value_)) { out += "null"; return; }
        if (const auto* p = std::get_if<bool>(&value_)) { out += (*p ? "true" : "false"); return; }
        if (const auto* p = std::get_if<std::int64_t>(&value_)) { out += std::to_string(*p); return; }
        if (const auto* p = std::get_if<std::uint64_t>(&value_)) { out += std::to_string(*p); return; }
        if (const auto* p = std::get_if<std::string>(&value_)) { quoted(out, *p); return; }
        if (const auto* p = std::get_if<Object>(&value_)) {
            out.push_back('{');
            for (auto it = p->begin(); it != p->end(); ++it) {
                if (it != p->begin()) out.push_back(',');
                if (indent > 0) { out.push_back('\n'); pad(out, indent, depth+1); }
                quoted(out, it->first); out += indent > 0 ? ": " : ":";
                it->second.serialize(out, indent, depth+1);
            }
            if (!p->empty() && indent > 0) { out.push_back('\n'); pad(out, indent, depth); }
            out.push_back('}'); return;
        }
        const auto& a = std::get<Array>(value_);
        out.push_back('[');
        for (std::size_t i=0; i<a.size(); ++i) {
            if (i) out.push_back(',');
            if (indent > 0) { out.push_back('\n'); pad(out, indent, depth+1); }
            a[i].serialize(out, indent, depth+1);
        }
        if (!a.empty() && indent > 0) { out.push_back('\n'); pad(out, indent, depth); }
        out.push_back(']');
    }
    Value value_;
};
} // namespace flux
