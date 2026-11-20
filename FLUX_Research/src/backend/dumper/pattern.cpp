#include "pattern.hpp"
#include <cctype>
#include <cstring>
#include <stdexcept>

namespace flux {
namespace {
int nibble(char c) {
    if (c >= '0' && c <= '9') return c-'0';
    if (c >= 'a' && c <= 'f') return c-'a'+10;
    if (c >= 'A' && c <= 'F') return c-'A'+10;
    return -1;
}
}
Pattern parse_pattern(const std::string& s) {
    Pattern p;
    for (std::size_t i=0; i<s.size();) {
        if (std::isspace(static_cast<unsigned char>(s[i]))) { ++i; continue; }
        if (s.compare(i, 4, "${'}") == 0 || s.compare(i, 3, "${}") == 0) {
            const bool relative = s.compare(i, 4, "${'}") == 0;
            if (relative) p.captures.push_back({p.bytes.size(), 4, Pattern::CaptureType::Rip32});
            p.bytes.insert(p.bytes.end(), 4, -1);
            i += relative ? 4 : 3;
            continue;
        }
        if (s[i]=='u' && i+1 < s.size() && (s[i+1]=='1' || s[i+1]=='2' || s[i+1]=='4')) {
            const std::size_t len = std::size_t(s[i+1]-'0');
            p.captures.push_back({p.bytes.size(), len, Pattern::CaptureType::Immediate});
            p.bytes.insert(p.bytes.end(), len, -1);
            i += 2; continue;
        }
        if (s[i]=='[') {
            auto j=s.find(']',i+1);
            if (j==std::string::npos) throw std::runtime_error("unclosed wildcard count");
            const auto count=std::stoul(s.substr(i+1,j-i-1));
            if(count > 128) throw std::runtime_error("wildcard count too large");
            p.bytes.insert(p.bytes.end(),count,-1);
            i=j+1; continue;
        }
        if (s[i]=='?') { p.bytes.push_back(-1); ++i; continue; }
        if (i+1>=s.size() || nibble(s[i])<0 || nibble(s[i+1])<0) {
            throw std::runtime_error("invalid signature token at position " + std::to_string(i));
        }
        p.bytes.push_back((nibble(s[i])<<4)|nibble(s[i+1])); i+=2;
    }
    if(p.bytes.empty()) throw std::runtime_error("empty signature");
    return p;
}
std::vector<Match> scan_pattern(const std::vector<std::uint8_t>& data, const Pattern& p,
                                std::uint64_t section_rva, std::size_t max_matches) {
    std::vector<Match> hits;
    if (data.size() < p.bytes.size() || !max_matches) return hits;
    std::size_t anchor=0;
    while (anchor < p.bytes.size() && p.bytes[anchor] < 0) ++anchor;
    if (anchor == p.bytes.size()) return hits;
    for (std::size_t pos=0; pos+p.bytes.size()<=data.size(); ++pos) {
        if (data[pos+anchor] != static_cast<std::uint8_t>(p.bytes[anchor])) continue;
        bool ok=true;
        for (std::size_t j=0; j<p.bytes.size(); ++j) {
            if (p.bytes[j]>=0 && data[pos+j] != static_cast<std::uint8_t>(p.bytes[j])) { ok=false; break; }
        }
        if(!ok) continue;
        Match m; m.index=pos;
        for (auto cap:p.captures) {
            std::uint32_t raw=0;
            for (std::size_t k=0;k<cap.length;++k) raw|=std::uint32_t(data[pos+cap.offset+k])<<(k*8);
            if(cap.kind==Pattern::CaptureType::Rip32) {
                const auto target = static_cast<std::int64_t>(section_rva+pos+cap.offset+4)
                                  + static_cast<std::int32_t>(raw);
                if(target<0 || target>0xffffffffLL) { ok=false; break; }
                raw = static_cast<std::uint32_t>(target);
            }
            m.saved.push_back(raw);
        }
        if(ok) hits.push_back(std::move(m));
        if(hits.size()>=max_matches) break;
    }
    return hits;
}
}
