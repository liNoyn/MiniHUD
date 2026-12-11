// SPDX-License-Identifier: LGPL-3.0-only
// Key names (malilib/GLFW style, e.g. "LEFT_SHIFT", "H", "F3") <-> the
// Windows virtual-key codes that LeviLamina's KeyInputEvent reports.
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace minihud::keys {

inline constexpr int SHIFT     = 0x10;
inline constexpr int CONTROL   = 0x11;
inline constexpr int ALT       = 0x12;
inline constexpr int BACKSPACE = 0x08;
inline constexpr int TAB       = 0x09;
inline constexpr int ENTER     = 0x0D;
inline constexpr int ESCAPE    = 0x1B;
inline constexpr int SPACE     = 0x20;
inline constexpr int PAGE_UP   = 0x21;
inline constexpr int PAGE_DOWN = 0x22;
inline constexpr int END       = 0x23;
inline constexpr int HOME      = 0x24;
inline constexpr int LEFT      = 0x25;
inline constexpr int UP        = 0x26;
inline constexpr int RIGHT     = 0x27;
inline constexpr int DOWN      = 0x28;
inline constexpr int INSERT    = 0x2D;
inline constexpr int DELETE_   = 0x2E;
inline constexpr int F1        = 0x70;

// Folds left/right modifier variants (VK_LSHIFT etc.) into the generic code,
// because the game does not report them consistently.
int normalize(int vk);

std::optional<int> fromName(std::string_view name);
std::string        toName(int vk);

// The text a key types (for the config screen's text fields); empty if none.
std::string toChar(int vk, bool shift);

} // namespace minihud::keys
