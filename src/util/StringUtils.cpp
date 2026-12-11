// SPDX-License-Identifier: LGPL-3.0-only
#include "util/StringUtils.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace minihud::str {

namespace {
template <class T>
std::optional<std::string> formatValues(std::string_view fmt, std::vector<T> const& values, std::string_view convs) {
    std::string out;
    std::size_t used = 0;
    for (std::size_t i = 0; i < fmt.size(); ++i) {
        char c = fmt[i];
        if (c != '%') {
            out += c;
            continue;
        }
        if (i + 1 < fmt.size() && fmt[i + 1] == '%') {
            out += '%';
            ++i;
            continue;
        }
        // %[flags][width][.precision]conversion
        std::size_t j = i + 1;
        while (j < fmt.size() && std::string_view("-+ 0#,").find(fmt[j]) != std::string_view::npos) ++j;
        int width = 0;
        while (j < fmt.size() && std::isdigit(static_cast<unsigned char>(fmt[j]))) {
            width = width * 10 + (fmt[j] - '0');
            if (width > 64) return std::nullopt;
            ++j;
        }
        if (j < fmt.size() && fmt[j] == '.') {
            ++j;
            int prec = 0;
            while (j < fmt.size() && std::isdigit(static_cast<unsigned char>(fmt[j]))) {
                prec = prec * 10 + (fmt[j] - '0');
                if (prec > 32) return std::nullopt;
                ++j;
            }
        }
        if (j >= fmt.size()) return std::nullopt;
        char conv = fmt[j];
        if (convs.find(conv) == std::string_view::npos) return std::nullopt;
        if (used >= values.size()) return std::nullopt;
        std::string spec(fmt.substr(i, j - i + 1));
        // Java's ',' grouping flag has no printf equivalent: drop it.
        std::erase(spec, ',');
        if constexpr (std::is_integral_v<T>) spec.insert(spec.size() - 1, "ll");
        char buf[128];
        int  n = std::snprintf(buf, sizeof buf, spec.c_str(), values[used++]);
        if (n < 0) return std::nullopt;
        out += buf;
        i = j;
    }
    if (used != values.size()) return std::nullopt;
    return out;
}
} // namespace

std::optional<std::string> formatDoubles(std::string_view fmt, std::vector<double> const& values) {
    return formatValues(fmt, values, "feEgGaA");
}

std::optional<std::string> formatInts(std::string_view fmt, std::vector<long long> const& values) {
    return formatValues(fmt, values, "dxXo");
}

namespace {

constexpr std::array<char const*, 12> kMonthsLong{
    "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
constexpr std::array<char const*, 12> kMonthsShort{
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
constexpr std::array<char const*, 7> kDaysLong{"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
constexpr std::array<char const*, 7> kDaysShort{"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

std::string padNumber(long long v, int width) {
    std::string s = std::to_string(v < 0 ? -v : v);
    while (static_cast<int>(s.size()) < width) s.insert(s.begin(), '0');
    return v < 0 ? "-" + s : s;
}

} // namespace

std::optional<std::string> formatJavaDate(std::string_view p, std::tm const& t, int millis) {
    std::string out;
    for (std::size_t i = 0; i < p.size();) {
        char c = p[i];
        if (c == '\'') {
            // Quoted text; '' is a literal quote.
            if (i + 1 < p.size() && p[i + 1] == '\'') {
                out += '\'';
                i += 2;
                continue;
            }
            std::size_t j = i + 1;
            while (j < p.size()) {
                if (p[j] == '\'') {
                    if (j + 1 < p.size() && p[j + 1] == '\'') {
                        out += '\'';
                        j += 2;
                        continue;
                    }
                    break;
                }
                out += p[j++];
            }
            if (j >= p.size()) return std::nullopt; // unterminated quote
            i = j + 1;
            continue;
        }
        if (!std::isalpha(static_cast<unsigned char>(c))) {
            out += c;
            ++i;
            continue;
        }
        std::size_t j = i;
        while (j < p.size() && p[j] == c) ++j;
        int n = static_cast<int>(j - i);
        i     = j;
        int year = t.tm_year + 1900;
        switch (c) {
        case 'G': out += "AD"; break;
        case 'y':
        case 'Y':
        case 'u':
            if (c == 'u') out += std::to_string(t.tm_wday == 0 ? 7 : t.tm_wday);
            else if (n == 2) out += padNumber(year % 100, 2);
            else out += padNumber(year, n);
            break;
        case 'M':
        case 'L':
            if (n >= 4) out += kMonthsLong[static_cast<std::size_t>(t.tm_mon)];
            else if (n == 3) out += kMonthsShort[static_cast<std::size_t>(t.tm_mon)];
            else out += padNumber(t.tm_mon + 1, n);
            break;
        case 'd': out += padNumber(t.tm_mday, n); break;
        case 'D': out += padNumber(t.tm_yday + 1, n); break;
        case 'E':
            out += n >= 4 ? kDaysLong[static_cast<std::size_t>(t.tm_wday)] : kDaysShort[static_cast<std::size_t>(t.tm_wday)];
            break;
        case 'F': out += padNumber((t.tm_mday - 1) / 7 + 1, n); break;
        case 'w': out += padNumber((t.tm_yday + 7 - (t.tm_wday + 6) % 7) / 7, n); break;
        case 'W': out += padNumber((t.tm_mday + 6 - t.tm_wday) / 7, n); break;
        case 'a': out += t.tm_hour < 12 ? "AM" : "PM"; break;
        case 'H': out += padNumber(t.tm_hour, n); break;
        case 'k': out += padNumber(t.tm_hour == 0 ? 24 : t.tm_hour, n); break;
        case 'K': out += padNumber(t.tm_hour % 12, n); break;
        case 'h': out += padNumber(t.tm_hour % 12 == 0 ? 12 : t.tm_hour % 12, n); break;
        case 'm': out += padNumber(t.tm_min, n); break;
        case 's': out += padNumber(t.tm_sec, n); break;
        case 'S': out += padNumber(millis, std::max(n, 3)).substr(0, static_cast<std::size_t>(std::max(n, 3))); break;
        case 'z':
        case 'Z':
        case 'X': {
            char buf[32]{};
            std::strftime(buf, sizeof buf, c == 'z' ? "%Z" : "%z", &t);
            out += buf;
            break;
        }
        default: return std::nullopt; // Java throws IllegalArgumentException for unknown letters
        }
    }
    return out;
}

std::string substitute(std::string_view fmt, std::vector<std::string> const& args) {
    std::string out;
    std::size_t next = 0;
    for (std::size_t i = 0; i < fmt.size(); ++i) {
        if (fmt[i] == '%' && i + 1 < fmt.size()) {
            if (fmt[i + 1] == '%') {
                out += '%';
                ++i;
                continue;
            }
            // %s, %d, %1$s, %.2f ... -> next argument
            std::size_t j = i + 1;
            while (j < fmt.size() && (std::isdigit(static_cast<unsigned char>(fmt[j])) || fmt[j] == '.' || fmt[j] == '$')) ++j;
            if (j < fmt.size() && std::isalpha(static_cast<unsigned char>(fmt[j]))) {
                out += next < args.size() ? args[next] : std::string{};
                ++next;
                i = j;
                continue;
            }
        }
        out += fmt[i];
    }
    return out;
}

std::string toLower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return std::string(s);
}

std::vector<std::string> split(std::string_view s, char sep) {
    std::vector<std::string> out;
    std::size_t              start = 0;
    for (std::size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == sep) {
            out.emplace_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

std::optional<std::string> formatJavaDuration(std::string_view pattern, long long millis) {
    if (millis < 0) millis = 0;
    struct Token {
        char        unit = 0; // 0: literal
        int         count = 0;
        std::string text;
    };
    std::vector<Token> tokens;
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        char const c = pattern[i];
        if (c == '\'') {
            std::size_t const end = pattern.find('\'', i + 1);
            if (end == std::string_view::npos) return std::nullopt; // unmatched quote
            tokens.push_back({0, 0, std::string(pattern.substr(i + 1, end - i - 1))});
            i = end;
        } else if (std::string_view("yMdHmsS").find(c) != std::string_view::npos) {
            if (!tokens.empty() && tokens.back().unit == c) ++tokens.back().count;
            else tokens.push_back({c, 1, {}});
        } else {
            if (tokens.empty() || tokens.back().unit != 0) tokens.push_back({0, 0, {}});
            tokens.back().text += c;
        }
    }
    auto has = [&](char u) {
        return std::any_of(tokens.begin(), tokens.end(), [u](Token const& t) { return t.unit == u; });
    };
    // Like DurationFormatUtils: the largest unit in the pattern takes the rest;
    // years and months are always 0 for a plain duration.
    long long rest = millis, days = 0, hours = 0, minutes = 0, seconds = 0;
    if (has('d')) days = rest / 86400000, rest %= 86400000;
    if (has('H')) hours = rest / 3600000, rest %= 3600000;
    if (has('m')) minutes = rest / 60000, rest %= 60000;
    if (has('s')) seconds = rest / 1000, rest %= 1000;
    long long const ms = rest;
    std::string     out;
    for (auto const& t : tokens) {
        long long v = 0;
        switch (t.unit) {
        case 0: out += t.text; continue;
        case 'd': v = days; break;
        case 'H': v = hours; break;
        case 'm': v = minutes; break;
        case 's': v = seconds; break;
        case 'S': v = ms; break;
        default: break; // y, M
        }
        out += padNumber(v, t.count);
    }
    return out;
}

bool startsWith(std::string_view s, std::string_view prefix) { return s.substr(0, prefix.size()) == prefix; }

std::string stripFormatting(std::string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        // "§" is two bytes in UTF-8: C2 A7
        if (static_cast<unsigned char>(s[i]) == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA7) {
            i += 2; // skip the code character too
            continue;
        }
        out += s[i];
    }
    return out;
}

} // namespace minihud::str
