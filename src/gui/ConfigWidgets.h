// SPDX-License-Identifier: LGPL-3.0-only
// Config editing widgets: the malilib KeyBindConfigButton (with the key
// assignment dialog of Item Scroller), the color indicator, and the value
// controls of one option row (malilib WidgetConfigOption, laid out like
// Item Scroller's option rows) used by the config screen and the shape
// editor.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "gui/Widgets.h"

namespace minihud {
class KeyBind;
}
namespace minihud::config {
class ConfigOption;
class BooleanConfig;
class HotkeyConfig;
} // namespace minihud::config

namespace minihud::gui {

// Click to assign: a dialog asks for the keys; they are kept when all are
// released, Escape (or the Cancel button) keeps the old ones. Right click
// clears the hotkey.
class KeyBindButton : public Widget {
public:
    KeyBindButton(Rect r, minihud::KeyBind& bind, std::function<void()> onChange, std::string name = {});

    void render(Gui2d& g, float mx, float my) override;
    void renderOverlay(Gui2d& g, float mx, float my) override;
    bool mouseClicked(float x, float y, MouseButton b) override;
    bool keyPressed(int vk) override;
    bool keyReleased(int vk) override;
    [[nodiscard]] std::string hoverText() const override;
    [[nodiscard]] bool modal() const override { return mCapturing; }

    bool showConflicts = true; // Java style: gold when the keys overlap another hotkey

private:
    void               finish(bool commit);
    [[nodiscard]] bool conflicts(std::string* info) const;
    void               renderJava(Gui2d& g, float mx, float my);

    minihud::KeyBind&     mBind;
    std::function<void()> mOnChange;
    std::string           mName;  // shown in the dialog
    std::vector<int>      mKeys;  // pressed so far
    std::vector<int>      mHeld;  // still down
    bool                  mCapturing = false;
    Rect                  mCancel{};
};

// malilib WidgetKeybindSettings + GuiKeybindSettings (Java style): shows the
// settings of a key bind; a left click opens their dialog, a right click
// restores the defaults.
class KeyBindSettingsButton : public Widget {
public:
    KeyBindSettingsButton(Rect r, minihud::KeyBind& bind, std::function<void()> onChange, std::string name);

    void render(Gui2d& g, float mx, float my) override;
    void renderOverlay(Gui2d& g, float mx, float my) override;
    bool mouseClicked(float x, float y, MouseButton b) override;
    bool keyPressed(int vk) override;
    [[nodiscard]] std::string hoverText() const override;
    [[nodiscard]] bool        modal() const override { return mOpen; }

private:
    minihud::KeyBind&     mBind;
    std::function<void()> mOnChange;
    std::string           mName;
    bool                  mOpen = false;
    Rect                  mDialog{};
    std::vector<Rect>     mButtons; // one per setting, set while drawn
};

class ColorIndicator : public Widget {
public:
    ColorIndicator(Rect r, std::function<std::uint32_t()> color) : mColor(std::move(color)) { rect = r; }
    void render(Gui2d& g, float mx, float my) override;

private:
    std::function<std::uint32_t()> mColor;
};

// "Ctrl+Shift+C" for a key bind ("none" when empty).
std::string prettyKeys(minihud::KeyBind const& bind);

// Adds the value controls of one option in the row band [y, y + h), from
// x, at most `avail` wide.
void addConfigEditor(Screen& screen, config::ConfigOption& option, float x, float y, float h, float avail);

// malilib BooleanHotkeyGuiWrapper: the switch and its hotkey button.
void addToggleHotkeyEditor(Screen& screen, config::BooleanConfig& toggle, config::HotkeyConfig& hotkey, float x, float y, float h, float avail);

// The controls of one option as malilib's WidgetConfigOption places them, with
// its reset button (Java style); `hotkey` is set for a toggle + hotkey row.
void addJavaConfigRow(Screen& screen, config::ConfigOption& option, config::HotkeyConfig* hotkey, float x, float y, float configWidth);

// The reset button at the right end of a row (grayed out while the value is
// the default, as malilib keeps it in place).
void addResetButton(Screen& screen, Rect r, std::function<bool()> modified, std::function<void()> reset);
// Its width.
[[nodiscard]] float resetButtonWidth();

} // namespace minihud::gui
