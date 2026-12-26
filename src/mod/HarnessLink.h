// SPDX-License-Identifier: LGPL-3.0-only
// The optional connection to Harness (https://github.com/liNoyn/Harness), a hub
// through which mods find each other. MiniHUD draws the HUD lines other mods
// put there, and shares its hotkeys and options. Without Harness nothing changes.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace minihud::harness_link {

struct HudLine {
    std::string   text;
    std::uint32_t color = 0; // 0xAARRGGBB, 0 = the info lines' color
};

// Client thread.
void connect();
void disconnect();
void onClientTick();
void onFrame(); // also outside a world
void followLanguage(); // the labels, also outside a world
// Item Scroller's config screen, as malilib's list of mods offers it. The key
// that opens it, "" when it is not there; pressed a few frames later, when the
// game has taken the mouse back.
std::string itemScrollerKey();
void        pressItemScroller();
// The lines of other mods, in their order.
std::vector<HudLine> const& hudLines();

} // namespace minihud::harness_link
