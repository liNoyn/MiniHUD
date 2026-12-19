// SPDX-License-Identifier: LGPL-3.0-only
// The images of the Java style screens: the stone buttons of the game's own
// textures/gui/gui.png (read from the game or the resource pack in use when
// drawn, nothing of it is bundled) and malilib's icons.
#pragma once

#include <cstdint>
#include <span>
#include <vector>

class MinecraftUIRenderContext;

namespace minihud::gui::sprites {

enum class Sheet { GameGui, Icons };

enum class Icon {
    Search, // 12 x 12
    Slider, // 16 x 16 (as TextField)
    SliderHover,
    TextField,
    TextFieldHover,
    ArrowDown, // 15 x 15
    // the parts of malilib's WidgetKeybindSettings, 18 x 18
    Activate0,
    Activate1,
    Activate2,
    ExtraKeys0,
    ExtraKeys1,
    Order0,
    Order1,
    Exclusive0,
    Exclusive1,
    Cancel0,
    Cancel1,
    COUNT,
};
inline constexpr float kIconSize = 18.f; // an icon's cell in the sheet

struct PixelRun {
    std::uint8_t  x, y, length;
    std::uint32_t color; // ARGB
};
[[nodiscard]] std::span<PixelRun const> pixels(Icon i);

// The top left corner of an icon's cell in the Icons sheet.
void cell(Icon i, float& u, float& v);

struct Quad {
    float x, y, w, h;     // GUI units
    float u, v, uw, vh;   // pixels of the sheet
};
// Draws parts of a sheet; false when its texture is not available (yet).
bool draw(MinecraftUIRenderContext& ui, Sheet sheet, std::span<Quad const> quads);

} // namespace minihud::gui::sprites
