// SPDX-License-Identifier: LGPL-3.0-only
// The tabs of MiniHUD's config screen (sakura-ryoko/minihud GuiConfigs,
// LGPL-3.0): All, Generic, Colors, Info Lines, Structures, Renderers,
// Generic Hotkeys and Shapes. The toggles are shown with their hotkey on the
// same row (malilib BooleanHotkeyGuiWrapper). The config file keeps
// MiniHUD's categories (config::categories()); only the screen is grouped
// differently.
#pragma once

#include <string>
#include <vector>

namespace minihud::config {
class ConfigOption;
class BooleanConfig;
class HotkeyConfig;
} // namespace minihud::config

namespace minihud::gui {

struct ConfigRow {
    config::ConfigOption* option = nullptr; // the option, or the toggle of a toggle + hotkey row
    config::HotkeyConfig* hotkey = nullptr; // set for a toggle + hotkey row
};

struct ConfigTab {
    std::string            titleKey;
    std::vector<ConfigRow> rows;
    bool                   shapes = false; // opens the shape manager
};

std::vector<ConfigTab> const& configTabs();

} // namespace minihud::gui
