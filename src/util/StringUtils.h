// SPDX-License-Identifier: LGPL-3.0-only
#pragma once

#include <ctime>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace minihud::str {

// printf-style formatting of a user supplied format string (MiniHUD's
// "coordinateFormat"), restricted to %f/%e/%g/%a (with flags, width and
// precision) and %%, exactly `values.size()` conversions. Returns nullopt for
// anything else so a bad format string can never crash the game.
std::optional<std::string> formatDoubles(std::string_view fmt, std::vector<double> const& values);
// The same for integer conversions (%d, %x, %X, %o), e.g. "blockPosFormat".
std::optional<std::string> formatInts(std::string_view fmt, std::vector<long long> const& values);
// Apache DurationFormatUtils.formatDuration(ms, pattern, true): the tokens
// y M d H m s S (repeated for zero padding) and 'quoted' literals.
std::optional<std::string> formatJavaDuration(std::string_view pattern, long long millis);

// Formats `time` with a Java SimpleDateFormat pattern ("yyyy-MM-dd HH:mm:ss").
// Supported letters: G y Y M L d D E u a H k K h m s S z Z X w W F, and quoted text.
std::optional<std::string> formatJavaDate(std::string_view pattern, std::tm const& time, int millis);

// Replaces each "%s" (and "%d", "%.1f"-style placeholders treated as %s) in
// order with the given arguments, like malilib's StringUtils.translate().
std::string substitute(std::string_view fmt, std::vector<std::string> const& args);

std::string toLower(std::string_view s);
std::string trim(std::string_view s);
std::vector<std::string> split(std::string_view s, char sep);
bool        startsWith(std::string_view s, std::string_view prefix);

// Removes Minecraft "§x" formatting codes.
std::string stripFormatting(std::string_view s);

// snprintf into a std::string.
template <class... A>
std::string sprintf(char const* fmt, A... args) {
    int n = std::snprintf(nullptr, 0, fmt, args...);
    if (n <= 0) return {};
    std::string out(static_cast<std::size_t>(n) + 1, '\0');
    std::snprintf(out.data(), out.size(), fmt, args...);
    out.resize(static_cast<std::size_t>(n));
    return out;
}

} // namespace minihud::str
