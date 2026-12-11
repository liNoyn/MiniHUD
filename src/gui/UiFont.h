// SPDX-License-Identifier: LGPL-3.0-only
// The text font of the MiniHUD screens: Noto Sans JP (SIL OFL 1.1, bundled in
// assets/fonts), the font of Bedrock's Ore UI. Ported from the config screen
// of Item Scroller for LeviLamina (LGPL-3.0, the same author): glyphs are
// rasterized with GDI into one atlas texture, uploaded as a runtime texture
// and drawn 1:1 in screen pixels. When the font cannot be used, the screens
// fall back to the game font.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

class MinecraftUIRenderContext;

namespace minihud::gui::ui_font {

// Loads the font once; false when it is not usable.
bool available();

// Sets the glyph height in screen pixels (the atlas is rebuilt when it changes).
void setPixelSize(int px);
[[nodiscard]] int pixelSize();

// The advance width of a text in screen pixels.
float width(std::string const& s);

struct Run {
    std::string   text;
    float         x = 0, y = 0; // top left of the text line, screen pixels
    std::uint32_t color = 0;    // ARGB
};

// Draws the runs. `viewPerPixel` converts screen pixels to the render
// context's units. Returns false when the atlas is not drawable this frame
// (the caller then draws with the game font).
bool draw(MinecraftUIRenderContext& ui, std::vector<Run>& runs, float viewPerPixel);

} // namespace minihud::gui::ui_font
