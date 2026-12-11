// SPDX-License-Identifier: LGPL-3.0-only
#pragma once

#include <format>
#include <string>

namespace minihud::log {

void infoRaw(std::string const& s);
void warnRaw(std::string const& s);
void errorRaw(std::string const& s);
void debugRaw(std::string const& s); // only with the debugMessages option

template <class... A>
void info(std::format_string<A...> fmt, A&&... args) {
    infoRaw(std::format(fmt, std::forward<A>(args)...));
}
template <class... A>
void warn(std::format_string<A...> fmt, A&&... args) {
    warnRaw(std::format(fmt, std::forward<A>(args)...));
}
template <class... A>
void error(std::format_string<A...> fmt, A&&... args) {
    errorRaw(std::format(fmt, std::forward<A>(args)...));
}
template <class... A>
void debug(std::format_string<A...> fmt, A&&... args) {
    debugRaw(std::format(fmt, std::forward<A>(args)...));
}

} // namespace minihud::log
