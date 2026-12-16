#include "Shared/Types/Settings.h"
#include <array>
#include <charconv>
#include <cstdint>
#include <set>
#include <sstream>
#include <locale>

namespace flux {
namespace {
struct Field {
    std::string_view name;
    bool Settings::* boolean;
    int Settings::* integer;
};
constexpr std::array fields{
    Field{"aimbot", &Settings::aimbot, nullptr},
    Field{"aim_enabled", &Settings::aimEnabled, nullptr},
    Field{"auto_aim", &Settings::autoAim, nullptr},
    Field{"fire_key", nullptr, &Settings::fireKey},
    Field{"aim_key", nullptr, &Settings::aimKey},
    Field{"bone_target", nullptr, &Settings::boneTarget},
    Field{"smoothing", nullptr, &Settings::smoothing},
    Field{"auto_fire", &Settings::autoFire, nullptr},
    Field{"no_recoil", &Settings::noRecoil, nullptr},
    Field{"no_spread", &Settings::noSpread, nullptr},
    Field{"fov", nullptr, &Settings::fov},
    Field{"aim_players", nullptr, &Settings::aimPlayers},
    Field{"esp", &Settings::esp, nullptr},
    Field{"box", &Settings::box, nullptr},
    Field{"glow", &Settings::glow, nullptr},
    Field{"xray", &Settings::xray, nullptr},
    Field{"triggerbot", &Settings::triggerbot, nullptr},
    Field{"esp_range", nullptr, &Settings::espRange},
    Field{"esp_players", nullptr, &Settings::espPlayers},
    Field{"health", &Settings::health, nullptr},
    Field{"armor", &Settings::armor, nullptr},
    Field{"player_name", &Settings::playerName, nullptr},
    Field{"weapon", &Settings::weapon, nullptr},
    Field{"walk_bot", &Settings::walkBot, nullptr},
    Field{"bunny_hop", &Settings::bunnyHop, nullptr},
    Field{"skittles", &Settings::skittles, nullptr},
    Field{"no_flash", &Settings::noFlash, nullptr},
    Field{"no_smoke", &Settings::noSmoke, nullptr},
    Field{"resolver", &Settings::resolver, nullptr},
    Field{"anti_aim", &Settings::antiAim, nullptr},
    Field{"radar", &Settings::radar, nullptr},
    Field{"branding", &Settings::branding, nullptr},
    Field{"accent_color", nullptr, &Settings::accentColor}
};

// A bounded parser for this deliberately flat scalar schema, not a general
// JSON library. No numeric coercion, comments, duplicate keys or trailing data.
class Reader {
public:
    explicit Reader(std::string_view text) : text_(text) {}
    bool take(char c) {
        space();
        if (position_ < text_.size() && text_[position_] == c) {
            ++position_;
            return true;
        }
        return false;
    }
    bool end() {
        space();
        return position_ == text_.size();
    }
    bool key(std::string& value) {
        if (!take('"')) return false;
        value.clear();
        while (position_ < text_.size()) {
            const auto c = static_cast<unsigned char>(text_[position_++]);
            if (c == '"') return true;
            if (c < 0x20 || c > 0x7f) return false;
            if (c != '\\') {
                value.push_back(static_cast<char>(c));
                continue;
            }
            if (position_ == text_.size()) return false;
            const char escape = text_[position_++];
            switch (escape) {
            case '"': case '\\': case '/': value.push_back(escape); break;
            case 'b': value.push_back('\b'); break;
            case 'f': value.push_back('\f'); break;
            case 'n': value.push_back('\n'); break;
            case 'r': value.push_back('\r'); break;
            case 't': value.push_back('\t'); break;
            case 'u': {
                if (text_.size() - position_ < 4) return false;
                unsigned code = 0;
                for (int i = 0; i < 4; ++i) {
                    const char h = text_[position_++];
                    unsigned digit = 0;
                    if (h >= '0' && h <= '9') digit = static_cast<unsigned>(h - '0');
                    else if (h >= 'a' && h <= 'f') digit = static_cast<unsigned>(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') digit = static_cast<unsigned>(h - 'A' + 10);
                    else return false;
                    code = code * 16 + digit;
                }
                // All schema names are ASCII. Other keys cannot be valid.
                if (code < 0x20 || code > 0x7f) return false;
                value.push_back(static_cast<char>(code));
                break;
            }
            default: return false;
            }
        }
        return false;
    }
    bool boolean(bool& value) {
        space();
        if (text_.substr(position_, 4) == "true") {
            position_ += 4;
            value = true;
            return true;
        }
        if (text_.substr(position_, 5) == "false") {
            position_ += 5;
            value = false;
            return true;
        }
        return false;
    }
    bool integer(int& value) {
        space();
        const std::size_t start = position_;
        if (position_ < text_.size() && text_[position_] == '-') ++position_;
        if (position_ == text_.size() || text_[position_] < '0' || text_[position_] > '9') return false;
        if (text_[position_] == '0') {
            ++position_;
        } else {
            while (position_ < text_.size() &&
                   text_[position_] >= '0' &&
                   text_[position_] <= '9') {
                ++position_;
            }
        }
        const auto parsed = std::from_chars(text_.data() + start, text_.data() + position_, value);
        return parsed.ec == std::errc{} && parsed.ptr == text_.data() + position_;
    }
private:
    void space() {
        while (position_ < text_.size()) {
            const char c = text_[position_];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
            ++position_;
        }
    }
    std::string_view text_;
    std::size_t position_ = 0;
};
}

bool validate(const Settings& s, std::string& error) {
    if (s.fireKey < kMinFireKey || s.fireKey > kMaxFireKey) {
        error = "fire_key must be 0 (NONE) through 3 (SHIFT)";
        return false;
    }
    if (s.aimKey < kMinAimKey || s.aimKey > kMaxAimKey) {
        error = "aim_key must be 0 (LMB), 1 (MMB), or 2 (CTRL)";
        return false;
    }
    if (s.boneTarget < kMinBoneTarget || s.boneTarget > kMaxBoneTarget) {
        error = "bone_target must be an integer from 0 through 3";
        return false;
    }
    if (s.autoFire && s.fireKey != kMinFireKey) {
        error = "auto_fire and a non-NONE fire_key are mutually exclusive";
        return false;
    }
    if (s.autoFire && s.triggerbot) {
        error = "auto_fire and triggerbot are mutually exclusive";
        return false;
    }
    if (s.triggerbot && s.fireKey != kMinFireKey) {
        error = "triggerbot and a non-NONE fire_key are mutually exclusive";
        return false;
    }

    if (s.smoothing < kMinSmoothing || s.smoothing > kMaxSmoothing) {
        error = "smoothing must be an integer from 1 to 30";
        return false;
    }
    if (s.fov < kMinFov || s.fov > kMaxFov) {
        error = "fov must be an integer from 1 to 360";
        return false;
    }
    if (s.aimPlayers < kMinAimPlayers || s.aimPlayers > kMaxAimPlayers) {
        error = "aim_players must be 0 (ENEMY), 1 (ALL), or 2 (TEAM)";
        return false;
    }
    if (s.espRange < 0 || s.espRange > 5000 || s.espPlayers < 0 || s.espPlayers > 2) {
        error = "ESP display settings out of range";
        return false;
    }
    if (s.accentColor < kMinAccent || s.accentColor > kMaxAccent) {
        error = "accent_color must be an integer from 0 to 6";
        return false;
    }
    error.clear();
    return true;
}

std::string serialize(const Settings& s) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "{\n  \"schema_version\": " << kSchemaVersion;
    for (const auto& f : fields) {
        out << ",\n  \"" << f.name << "\": ";
        if (f.boolean) out << (s.*(f.boolean) ? "true" : "false");
        else out << s.*(f.integer);
    }
    out << "\n}\n";
    return out.str();
}

bool deserialize(std::string_view json, Settings& output, std::string& error) {
    auto reject = [&error](std::string message) {
        error = std::move(message);
        return false;
    };
    if (json.size() > kMaxConfigBytes) {
        return reject("configuration exceeds 64 KiB limit");
    }
    Reader reader(json);
    Settings candidate;
    std::set<std::string> seen;
    bool hasVersion = false;
    if (!reader.take('{')) return reject("configuration must be a JSON object");
    if (!reader.take('}')) {
        for (;;) {
            std::string name;
            if (!reader.key(name) || !reader.take(':')) return reject("invalid JSON property");
            if (!seen.insert(name).second) {
                return reject("duplicate configuration property: " + name);
            }
            if (name == "schema_version") {
                int version = 0;
                if (!reader.integer(version) || version != kSchemaVersion) {
                    return reject("unsupported or invalid schema_version");
                }
                hasVersion = true;
            } else if (name == "esp_visibility") {
                // Compatibility only: this option was removed from the ESP menu.
                // Accept legacy v1 profiles without storing or applying its filter.
                int deprecatedVisibility = 0;
                if (!reader.integer(deprecatedVisibility) ||
                    deprecatedVisibility < 0 ||
                    deprecatedVisibility > 2) {
                    return reject(
                        "legacy esp_visibility must be an integer from 0 through 2");
                }
            } else {
                const Field* found = nullptr;
                for (const auto& f : fields) {
                    if (f.name == name) {
                        found = &f;
                        break;
                    }
                }
                if (!found) {
                    return reject("unknown configuration property: " + name);
                }
                if (found->boolean) {
                    if (!reader.boolean(candidate.*(found->boolean))) {
                        return reject(name + " must be a JSON Boolean");
                    }
                } else if (!reader.integer(candidate.*(found->integer))) {
                    return reject(name + " must be a JSON integer");
                }
            }
            if (reader.take('}')) break;
            if (!reader.take(',')) {
                return reject("expected ',' or '}'");
            }
        }
    }
    if (!reader.end()) {
        return reject("unexpected data after configuration object");
    }
    if (!hasVersion) {
        return reject("schema_version is required");
    }
    if (!validate(candidate, error)) return false;
    output = candidate;
    error.clear(); return true;
}
}
