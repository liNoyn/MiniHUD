// SPDX-License-Identifier: LGPL-3.0-only
// The look of the MiniHUD screens: the config screen of Item Scroller for
// LeviLamina (LGPL-3.0, the same author as this port), in the style of
// Bedrock's Ore UI: a dimmed world, a dark window with a title bar, gray
// buttons with a dark outline and a darker lip, green for the selected one,
// rows as raised dark bars, dark fields with a light border.
//
// Layout units: one unit is two screen pixels by default (configScreenScale),
// so Item Scroller's pixel metrics are halved here; kPx is one screen pixel
// at the default size.
//
// The Java style (configScreenStyle) follows malilib's screens instead
// (maruohon/malilib pre-rewrite/fabric/1.21.1-masa, LGPL-3.0): its layout,
// colors and icons, full screen over the dimmed world, the stone buttons of
// the game's own gui.png, the game font (see gui/Sprites.h).
#pragma once

#include <cstdint>
#include <string>

#include "config/Values.h"
#include "gui/Sprites.h"

namespace minihud {
struct KeyBindSettings;
}

namespace minihud::gui {

class Gui2d;
struct Rect;

namespace theme {

// The values below are those of the Ore UI style; useStyle() replaces them.
// (Screens are only laid out and drawn on the render thread.)
void               useStyle(UiStyle style);
[[nodiscard]] bool isJava(); // the Java style is in use

// ---- palette (ARGB), Item Scroller's
inline std::uint32_t kBackdrop     = 0xA6000000; // behind the window
inline std::uint32_t kEdge         = 0xFF1E1E1F; // outlines
inline std::uint32_t kPanel        = 0xFF313233;
inline std::uint32_t kHeader       = 0xFF48494A;
inline std::uint32_t kRow          = 0xFF48494A;
inline std::uint32_t kRowHover     = 0xFF58595B;
inline std::uint32_t kRowSide      = 0xFF3A3B3C;
inline std::uint32_t kText         = 0xFFFFFFFF;
inline std::uint32_t kTextDim      = 0xFFB1B2B5;
inline std::uint32_t kFaint        = 0xFF8C8D90;
inline std::uint32_t kButton       = 0xFFD0D1D4;
inline std::uint32_t kButtonHover  = 0xFFB1B2B5;
inline std::uint32_t kButtonSide   = 0xFF58585A;
inline std::uint32_t kButtonHi     = 0xFFECEDEE;
inline std::uint32_t kButtonText   = 0xFF1E1E1F;
inline std::uint32_t kButtonFaint  = 0xFF6D6E70; // "none" on a gray button
inline std::uint32_t kConflict     = 0xFFB3261E; // a key used twice
inline std::uint32_t kOff          = 0xFF5A5B5C; // disabled button
inline std::uint32_t kOffSide      = 0xFF3A3B3C;
inline std::uint32_t kOffText      = 0xFF8C8D90;
inline std::uint32_t kDark         = 0xFF48494A;
inline std::uint32_t kDarkHover    = 0xFF5C5D5F;
inline std::uint32_t kDarkSide     = 0xFF272829;
inline std::uint32_t kGreen        = 0xFF3C8527;
inline std::uint32_t kGreenHover   = 0xFF2A641C;
inline std::uint32_t kGreenSide    = 0xFF1D4D13;
inline std::uint32_t kGreenHi      = 0xFF4F913C;
inline std::uint32_t kGreenText    = 0xFF6CC349; // green text on the panel
inline std::uint32_t kTrack        = 0xFF8C8D90;
inline std::uint32_t kTrackHover   = 0xFF7A7B7E;
inline std::uint32_t kField        = 0xFF1E1E1F;
inline std::uint32_t kInvalid      = 0xFFE83C3C;
inline std::uint32_t kWarn         = 0xFFFFE866;
inline std::uint32_t kTipBg        = 0xF5101011;
inline std::uint32_t kTipLine      = 0xFF5A5B5C;
inline std::uint32_t kSelection    = 0xFF2E6BE5;

// ---- metrics (layout units)
inline constexpr float kPx        = 0.5f; // one screen pixel at the default size
inline float kFont      = 10.5f;
inline float kPad       = 7.f;
inline float kGap       = 3.f;
inline float kLip       = 2.f;
inline float kHeaderH   = 27.f;
inline float kTabH      = 19.f;
inline float kCtlH      = 17.f;
inline float kRowH      = 24.f;
inline float kRowGap    = 2.f;
inline float kScrollbar = 6.f;
inline float kKnobW     = 8.f;
inline float kCtlMaxW   = 130.f; // widest hotkey / cycling button
inline float kButtonPad = 14.f;  // a button's width beyond its label
inline float kNumberW   = 38.f;  // number fields

enum class ButtonStyle {
    Gray,  // Ore UI secondary button (light gray, dark text)
    Green, // selected / primary
    Off,   // disabled
    Dark,  // dark button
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

// A raised button body: a face over a darker lip, a light line on top.
void button3d(Gui2d& g, Rect const& r, ButtonStyle style, bool hot);
// The face of a button3d (where its label goes).
Rect          faceOf(Rect const& r);
std::uint32_t buttonText(ButtonStyle style);
// A button with a centered label (cut to fit).
void  button(Gui2d& g, Rect const& r, std::string const& label, ButtonStyle style, bool hot, std::uint32_t fg = 0);
float buttonWidth(Gui2d& g, std::string const& label);

// The switch of WorldAtlas' settings: green with a bar when on, gray with a
// hollow square when off, a raised light knob over the track's edge.
inline float           kSwitchW = 26.f;
inline constexpr float kSwitchH = 13.f;
void                   drawSwitch(Gui2d& g, float x, float y, bool on, bool hot, bool enabled = true);

// A slider track with a green filled part and a square knob.
void slider(Gui2d& g, Rect const& r, float t, bool hot);

// A text field body: the border (white focused, lighter hovered) and the
// dark inside.
void field(Gui2d& g, Rect const& r, bool focused, bool hover, bool invalid = false);

// malilib's icons (Java style), at their size of malilib's icon sheet
using Icon = sprites::Icon;
void icon(Gui2d& g, Icon i, float x, float y);
// The 18 x 18 picture of a key bind's settings (malilib WidgetKeybindSettings).
void keyBindSettingsIcon(Gui2d& g, KeyBindSettings const& s, float x, float y);

void closeIcon(Gui2d& g, Rect const& face, std::uint32_t color);
void searchIcon(Gui2d& g, float x, float y, std::uint32_t color);

// The tooltip box at the mouse: the first paragraph white, the rest dim.
void tooltip(Gui2d& g, float screenW, float screenH, float mx, float my, std::string const& text);

// A scroll bar track with a raised thumb.
void scrollBar(Gui2d& g, Rect const& track, float thumbY, float thumbH, bool hot);

// The window of a screen: its rectangle for a screen of size W x H.
Rect windowRect(float W, float H);
// One row of the option list (Ore UI style; malilib's rows have no body).
void drawRow(Gui2d& g, Rect const& row, bool hot);
// Draws the window and its title bar; returns the close button's rectangle
// (empty in the Java style: Escape closes the screen).
Rect drawWindow(Gui2d& g, Rect const& win, std::string const& title, std::string const& version, bool closeHot);
// The area below the title bar.
Rect windowBody(Rect const& win);

} // namespace theme
} // namespace minihud::gui
