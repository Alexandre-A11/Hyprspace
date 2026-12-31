#pragma once

// Per-app placement rules, shared by the plugin and Horizon Studio so both read the same
// format. Standard C++17 only.
//
//   firefox=own;mpv=here;discord=group:Chat;spotify=group:Chat
//
// Text outside [A-Za-z0-9._-] may be percent-encoded, and is when written by format().

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Hyprspace::AppRules {

enum class Placement { Own, Here, Group };

struct Rule {
    std::string app;
    Placement   placement = Placement::Own;
    std::string group; // only for Placement::Group
};

struct Parsed {
    std::vector<Rule> rules;
    bool              clean = true; // false when something was ignored
};

inline constexpr size_t MAX_RULES = 200;
inline constexpr size_t MAX_APP   = 256; // bytes
inline constexpr size_t MAX_GROUP = 120; // bytes

inline char lower(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// ASCII case-insensitive, like the class names applications actually use.
inline bool same(std::string_view a, std::string_view b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return lower(x) == lower(y); });
}

inline std::string_view trimmed(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    return first == std::string_view::npos ? std::string_view{} : s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}

inline std::string encode(std::string_view s) {
    static constexpr char HEX[] = "0123456789ABCDEF";
    std::string           out;
    for (const char c : s) {
        const auto u = static_cast<unsigned char>(c);
        if ((c >= '0' && c <= '9') || (lower(c) >= 'a' && lower(c) <= 'z') || c == '.' || c == '_' || c == '-')
            out += c;
        else
            out += {'%', HEX[u >> 4], HEX[u & 15]};
    }
    return out;
}

// False on an incomplete escape or a control character.
inline bool decode(std::string_view s, std::string& out) {
    const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : lower(c) >= 'a' && lower(c) <= 'f' ? lower(c) - 'a' + 10 : -1; };
    out.clear();
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '%') {
            if (i + 2 >= s.size() || digit(s[i + 1]) < 0 || digit(s[i + 2]) < 0)
                return false;
            c = static_cast<char>(digit(s[i + 1]) * 16 + digit(s[i + 2]));
            i += 2;
        }
        const auto u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7f)
            return false;
        out += c;
    }
    return true;
}

inline const Rule* find(const std::vector<Rule>& rules, std::string_view app) {
    const auto it = std::find_if(rules.begin(), rules.end(), [&](const Rule& r) { return same(r.app, app); });
    return it == rules.end() ? nullptr : &*it;
}

// Keeps every rule it understands; the first rule for an app wins.
inline Parsed parse(std::string_view text) {
    Parsed out;
    while (!text.empty()) {
        const auto end  = text.find(';');
        const auto item = trimmed(text.substr(0, end));
        text            = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (item.empty())
            continue;

        Rule       rule;
        const auto equals = item.rfind('=');
        bool       ok     = equals != std::string_view::npos && decode(trimmed(item.substr(0, equals)), rule.app);
        if (ok) {
            const auto target = trimmed(item.substr(equals + 1));
            if (target == "own")
                rule.placement = Placement::Own;
            else if (target == "here")
                rule.placement = Placement::Here;
            else if (target.substr(0, 6) == "group:") {
                rule.placement = Placement::Group;
                ok             = decode(trimmed(target.substr(6)), rule.group) && !trimmed(rule.group).empty() && rule.group.size() <= MAX_GROUP;
            } else
                ok = false;
        }
        if (ok && !trimmed(rule.app).empty() && rule.app.size() <= MAX_APP && out.rules.size() < MAX_RULES && !find(out.rules, rule.app))
            out.rules.push_back(std::move(rule));
        else
            out.clean = false;
    }
    return out;
}

inline std::string format(const std::vector<Rule>& rules) {
    std::string out;
    for (const auto& r : rules) {
        if (!out.empty())
            out += ';';
        out += encode(r.app) + '=';
        out += r.placement == Placement::Own ? "own" : r.placement == Placement::Here ? "here" : "group:" + encode(r.group);
    }
    return out;
}

// The next usable workspace number after `current` in its monitor's block of `size`
// numbers, wrapping around once. 0 when there is none.
template <typename Usable>
int64_t nextFree(int64_t current, int64_t size, Usable&& usable) {
    if (current < 1 || size < 1)
        return 0;
    const int64_t base = (current - 1) / size * size;
    for (int64_t step = 1; step < size; ++step) {
        const int64_t id = base + (current - base - 1 + step) % size + 1;
        if (usable(id))
            return id;
    }
    return 0;
}

} // namespace Hyprspace::AppRules
