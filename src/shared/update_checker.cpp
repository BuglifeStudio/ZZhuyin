#include "shared/update_checker.h"

#include <cctype>
#include <limits>

namespace zzhuyin {

namespace {

std::string_view TrimAscii(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.remove_suffix(1);
    }
    return s;
}

bool ParseNonNegInt(std::string_view s, size_t& pos, int& out_val) {
    if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) {
        return false;
    }
    int64_t val = 0;
    while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) {
        val = val * 10 + (s[pos] - '0');
        if (val > std::numeric_limits<int>::max()) {
            return false;
        }
        ++pos;
    }
    out_val = static_cast<int>(val);
    return true;
}

void SkipWs(std::string_view s, size_t& pos) {
    while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) {
        ++pos;
    }
}

bool ParseJsonString(std::string_view s, size_t& pos, std::string& out) {
    if (pos >= s.size() || s[pos] != '"') return false;
    ++pos;
    out.clear();
    while (pos < s.size()) {
        const char ch = s[pos++];
        if (ch == '"') {
            return true;
        }
        if (ch == '\\') {
            if (pos >= s.size()) return false;
            const char esc = s[pos++];
            switch (esc) {
                case '"':  out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/'); break;
                case 'b':  out.push_back('\b'); break;
                case 'f':  out.push_back('\f'); break;
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case 't':  out.push_back('\t'); break;
                case 'u': {
                    if (pos + 4 > s.size()) return false;
                    // Skip 4 hex digits; ASCII/URL fields don't need full UTF-16 surrogate decoding
                    unsigned int code = 0;
                    for (int i = 0; i < 4; ++i) {
                        const char h = s[pos++];
                        code <<= 4;
                        if (h >= '0' && h <= '9') code |= static_cast<unsigned int>(h - '0');
                        else if (h >= 'a' && h <= 'f') code |= static_cast<unsigned int>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') code |= static_cast<unsigned int>(h - 'A' + 10);
                        else return false;
                    }
                    if (code < 0x80) {
                        out.push_back(static_cast<char>(code));
                    }
                    break;
                }
                default:
                    return false;
            }
        } else {
            out.push_back(ch);
        }
    }
    return false;
}

bool SkipJsonValue(std::string_view s, size_t& pos, int depth = 0) {
    if (depth > 64) return false;
    SkipWs(s, pos);
    if (pos >= s.size()) return false;

    const char ch = s[pos];
    if (ch == '"') {
        std::string dummy;
        return ParseJsonString(s, pos, dummy);
    }
    if (ch == '{') {
        ++pos;
        SkipWs(s, pos);
        if (pos < s.size() && s[pos] == '}') {
            ++pos;
            return true;
        }
        while (pos < s.size()) {
            SkipWs(s, pos);
            std::string key;
            if (!ParseJsonString(s, pos, key)) return false;
            SkipWs(s, pos);
            if (pos >= s.size() || s[pos] != ':') return false;
            ++pos;
            if (!SkipJsonValue(s, pos, depth + 1)) return false;
            SkipWs(s, pos);
            if (pos >= s.size()) return false;
            if (s[pos] == ',') {
                ++pos;
                continue;
            }
            if (s[pos] == '}') {
                ++pos;
                return true;
            }
            return false;
        }
        return false;
    }
    if (ch == '[') {
        ++pos;
        SkipWs(s, pos);
        if (pos < s.size() && s[pos] == ']') {
            ++pos;
            return true;
        }
        while (pos < s.size()) {
            if (!SkipJsonValue(s, pos, depth + 1)) return false;
            SkipWs(s, pos);
            if (pos >= s.size()) return false;
            if (s[pos] == ',') {
                ++pos;
                continue;
            }
            if (s[pos] == ']') {
                ++pos;
                return true;
            }
            return false;
        }
        return false;
    }
    if (s.substr(pos, 4) == "true") {
        pos += 4;
        return true;
    }
    if (s.substr(pos, 5) == "false") {
        pos += 5;
        return true;
    }
    if (s.substr(pos, 4) == "null") {
        pos += 4;
        return true;
    }
    // Number
    if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch))) {
        if (s[pos] == '-') ++pos;
        if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) return false;
        while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        if (pos < s.size() && s[pos] == '.') {
            ++pos;
            if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) return false;
            while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        }
        if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E')) {
            ++pos;
            if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) ++pos;
            if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) return false;
            while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        }
        return true;
    }
    return false;
}

} // namespace

std::optional<SemanticVersion> ParseVersion(std::string_view text) {
    text = TrimAscii(text);
    if (text.empty()) return std::nullopt;
    if (text.front() == 'v' || text.front() == 'V') {
        text.remove_prefix(1);
    }
    if (text.empty()) return std::nullopt;

    SemanticVersion ver{};
    size_t pos = 0;
    if (!ParseNonNegInt(text, pos, ver.major)) {
        return std::nullopt;
    }
    if (pos >= text.size() || text[pos] != '.') {
        return std::nullopt;
    }
    ++pos;
    if (!ParseNonNegInt(text, pos, ver.minor)) {
        return std::nullopt;
    }
    if (pos < text.size() && text[pos] == '.') {
        ++pos;
        if (!ParseNonNegInt(text, pos, ver.patch)) {
            return std::nullopt;
        }
    }

    if (pos < text.size()) {
        if (text[pos] == '-') {
            ver.has_prerelease = true;
        } else if (text[pos] != '+') {
            return std::nullopt;
        }
    }
    return ver;
}

bool IsVersionNewer(std::string_view current, std::string_view latest) {
    const auto cur = ParseVersion(current);
    const auto lat = ParseVersion(latest);
    if (!cur || !lat) return false;

    if (lat->major != cur->major) return lat->major > cur->major;
    if (lat->minor != cur->minor) return lat->minor > cur->minor;
    if (lat->patch != cur->patch) return lat->patch > cur->patch;
    // A final release (0.3.3) is newer than its prerelease (0.3.3-beta.1)
    if (cur->has_prerelease && !lat->has_prerelease) return true;
    return false;
}

std::optional<GitHubReleaseInfo> ParseGitHubReleaseJson(std::string_view json_body) {
    size_t pos = 0;
    SkipWs(json_body, pos);
    if (pos >= json_body.size() || json_body[pos] != '{') {
        return std::nullopt;
    }
    ++pos;

    GitHubReleaseInfo info{};
    bool has_tag = false;

    SkipWs(json_body, pos);
    if (pos < json_body.size() && json_body[pos] == '}') {
        return std::nullopt;
    }

    while (pos < json_body.size()) {
        SkipWs(json_body, pos);
        std::string key;
        if (!ParseJsonString(json_body, pos, key)) {
            return std::nullopt;
        }
        SkipWs(json_body, pos);
        if (pos >= json_body.size() || json_body[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        SkipWs(json_body, pos);

        if (key == "tag_name") {
            if (!ParseJsonString(json_body, pos, info.tag_name)) {
                return std::nullopt;
            }
            has_tag = !info.tag_name.empty();
        } else if (key == "html_url") {
            if (!ParseJsonString(json_body, pos, info.html_url)) {
                return std::nullopt;
            }
        } else if (key == "draft") {
            if (json_body.substr(pos, 4) == "true") {
                info.draft = true;
                pos += 4;
            } else if (json_body.substr(pos, 5) == "false") {
                info.draft = false;
                pos += 5;
            } else {
                return std::nullopt;
            }
        } else if (key == "prerelease") {
            if (json_body.substr(pos, 4) == "true") {
                info.prerelease = true;
                pos += 4;
            } else if (json_body.substr(pos, 5) == "false") {
                info.prerelease = false;
                pos += 5;
            } else {
                return std::nullopt;
            }
        } else {
            if (!SkipJsonValue(json_body, pos)) {
                return std::nullopt;
            }
        }

        SkipWs(json_body, pos);
        if (pos >= json_body.size()) {
            return std::nullopt;
        }
        if (json_body[pos] == ',') {
            ++pos;
            continue;
        }
        if (json_body[pos] == '}') {
            ++pos;
            break;
        }
        return std::nullopt;
    }

    if (!has_tag) {
        return std::nullopt;
    }
    return info;
}

bool IsSafeReleaseUrl(std::string_view url) {
    if (url.size() < kGitHubRepoUrlPrefix.size()) return false;
    if (url.substr(0, kGitHubRepoUrlPrefix.size()) != kGitHubRepoUrlPrefix) return false;
    for (char ch : url) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c <= 0x20 || c >= 0x7F || ch == '"' || ch == '\'' || ch == '<' || ch == '>') {
            return false;
        }
    }
    return true;
}

std::string ResolveSafeReleaseUrl(const GitHubReleaseInfo& info) {
    if (IsSafeReleaseUrl(info.html_url)) {
        return info.html_url;
    }
    return std::string(kGitHubReleasesPageUrl);
}

} // namespace zzhuyin
