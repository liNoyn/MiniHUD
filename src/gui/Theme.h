// SPDX-License-Identifier: LGPL-3.0-only
// The look of the MiniHUD screens: malilib's screens (maruohon/malilib
// pre-rewrite/fabric/1.21.1-masa, LGPL-3.0): their layout, colors and icons,
// full screen over the dimmed world, the stone buttons of the game's own
// gui.png, the game font (see gui/Sprites.h). Parts of the drawing come from
// the config screen of Item Scroller for LeviLamina (LGPL-3.0, the same author).
//
// Layout units: one unit is one GUI pixel of Java Edition at its automatic GUI
// scale (configScreenScale changes it).
#pragma once

#include <cstdint>
#include <string>

#include "gui/Sprites.h"

namespace minihud {
struct KeyBindSettings;
}

namespace minihud::gui {

class Gui2d;
struct Rect;

namespace theme {

// ---- palette (ARGB)
inline constexpr std::uint32_t kBackdrop    = 0xB0000000; // behind the screen
inline constexpr std::uint32_t kEdge        = 0xFF000000; // outlines
inline constexpr std::uint32_t kText        = 0xFFFFFFFF;
inline constexpr std::uint32_t kTextDim     = 0xFFA8A8A8;
inline constexpr std::uint32_t kFaint       = 0xFFA0A0A0;
inline constexpr std::uint32_t kButton      = 0xFF6F6F6F;
inline constexpr std::uint32_t kButtonSide  = 0xFF565656;
inline constexpr std::uint32_t kButtonHi    = 0xFFAAAAAA;
inline constexpr std::uint32_t kButtonText  = 0xFFE0E0E0;
inline constexpr std::uint32_t kOff         = 0xFF2C2C2C; // disabled button
inline constexpr std::uint32_t kOffSide     = 0xFF242424;
inline constexpr std::uint32_t kOffText     = 0xFFA0A0A0;
inline constexpr std::uint32_t kField       = 0xFF000000;
inline constexpr std::uint32_t kInvalid     = 0xFFE83C3C;
inline constexpr std::uint32_t kWarn        = 0xFFFFE866;
inline constexpr std::uint32_t kTipBg       = 0xF5101011; // messages
inline constexpr std::uint32_t kTipLine     = 0xFF5A5B5C;
inline constexpr std::uint32_t kSelection   = 0xFF2E6BE5;

// ---- metrics (layout units)
inline constexpr float kPx        = 0.5f; // one screen pixel at the default size
inline constexpr float kPad       = 10.f;
inline constexpr float kGap       = 2.f;
inline constexpr float kHeaderH   = 18.f;
inline constexpr float kCtlH      = 20.f;
inline constexpr float kRowH      = 22.f;
inline constexpr float kScrollbar = 8.f;
inline constexpr float kKnobW     = 8.f;
inline constexpr float kCtlMaxW   = 204.f; // widest hotkey button
inline constexpr float kButtonPad = 10.f; // a button's width beyond its label

enum class ButtonStyle {
    Normal,
    Chosen, // the open tab: drawn like a disabled button, as in malilib
    Off,    // disabled
};

Rect inset(Rect const& r, float d);

// A filled rectangle of any size (split in strips: one large rectangle is
// not drawn by the UI render context).
void fillLarge(Gui2d& g, float x1, float y1, float x2, float y2, std::uint32_t argb);
void fill(Gui2d& g, Rect const& r, std::uint32_t argb);

// The text, cut with "..." at the end to fit `w`.
std::string fitEnd(Gui2d& g, std::string s, float w);
// The text without its first characters, to fit `w` (text being typed).
std::string fitStart(Gui2d& g, std::string s, float w);

// The y to draw a text line centered in [y, y + h).
float textY(Gui2d& g, float y, float h);

// A button with a centered label (cut to fit).
void  button(Gui2d& g, Rect const& r, std::string const& label, ButtonStyle style, bool hot, std::uint32_t fg = 0);
float buttonWidth(Gui2d& g, std::string const& label);

// A slider: a dark button body with a knob.
void slider(Gui2d& g, Rect const& r, float t);

// A text field body: the border (white focused) and the
// dark inside.
void field(Gui2d& g, Rect const& r, bool focused, bool invalid = false);

// malilib's icons, at their size of malilib's icon sheet
using Icon = sprites::Icon;
void icon(Gui2d& g, Icon i, float x, float y);
// The 18 x 18 picture of a key bind's settings (malilib WidgetKeybindSettings).
void keyBindSettingsIcon(Gui2d& g, KeyBindSettings const& s, float x, float y);

// The tooltip box at the mouse.
void tooltip(Gui2d& g, float screenW, float mx, float my, std::string const& text);

// A scroll bar.
void scrollBar(Gui2d& g, Rect const& track, float thumbY, float thumbH);

// Draws the title of a screen.
void drawTitle(Gui2d& g, std::string const& title, std::string const& version);
// The area below the title, on a screen of that size.
Rect windowBody(Rect const& screen);

} // namespace theme
} // namespace minihud::gui
