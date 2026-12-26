// SPDX-License-Identifier: MIT
// Adapted from ch1-k-mc/BetterF3-Bedrock src/render/Gui2d.h
// (Copyright (c) 2020 - 2026 cominixo / TreyRuffy and contributors, MIT;
// see licenses/BetterF3-Bedrock-MIT.txt). Modified for MiniHUD.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

class ClientInstance;
class ItemStack;
class Font;
class MinecraftUIRenderContext;

#include "gui/Sprites.h"

namespace minihud::gui {

struct ItemIcon {
    ::ItemStack const* stack = nullptr;
    float              x     = 0;
    float              y     = 0;
    float              scale = 1.f; // 1: 16 x 16
};

class Gui2d {
public:
    Gui2d(MinecraftUIRenderContext& ctx, ClientInstance& ci);
    ~Gui2d();
    Gui2d(Gui2d const&)            = delete;
    Gui2d& operator=(Gui2d const&) = delete;

    [[nodiscard]] float width() const { return mWidth; }
    [[nodiscard]] float height() const { return mHeight; }
    // Layout units: one unit is `scale` screen view units (the game's GUI
    // units). Coordinates are snapped to whole screen pixels, so 1 unit lines
    // stay sharp at any scale. 1 by default.
    void                setScale(float scale);
    [[nodiscard]] float scale() const { return mScale; }
    // Screen pixels per game GUI unit (the game's GUI scale).
    [[nodiscard]] float pixelsPerGuiUnit() const { return mPixelsPerUnit; }
    // The height of a text line in layout units.
    [[nodiscard]] static constexpr float lineHeight() { return 8.f; }

    void fill(float x1, float y1, float x2, float y2, std::uint32_t argb);
    void outline(float x1, float y1, float x2, float y2, std::uint32_t argb);
    // Text with Minecraft "§" formatting codes; `argb` is the default color.
    void  text(std::string const& s, float x, float y, std::uint32_t argb, bool shadow, float scale = 1.0f);
    float textWidth(std::string const& s, float scale = 1.0f);
    [[nodiscard]] static float fontHeight() { return 9.f; }
    void  flush();
    // Parts of a sheet, in layout units; false when its
    // texture is not available.
    bool sprites(sprites::Sheet sheet, std::vector<sprites::Quad> quads);
    // Draws item icons like an inventory slot (gui/ItemIcons.cpp). Pass the
    // same ItemStack objects every frame: the game builds a block's icon mesh
    // over several frames, and a new copy each frame draws it as a sliver.
    void items(std::vector<ItemIcon> const& list);

private:
    Font& font();
    float runWidth(std::string const& s); // of a text in one font, at scale 1

    MinecraftUIRenderContext& mCtx;
    ClientInstance&           mClient;
    Font*                     mFont        = nullptr;
    bool                      mSmooth      = false; // the font of the game's menus
    bool                      mTextPending = false;
    float                     mWidth       = 0;
    float                     mHeight      = 0;
    float                     mBaseWidth   = 0;
    float                     mBaseHeight  = 0;
    float                     mScale       = 1;
    float                     mPixelsPerUnit = 1;

    [[nodiscard]] float snap(float v) const; // layout -> view units, on a pixel
};

// The width of a text for laying out widgets: measured with the font of the
// screen being laid out (setLayoutGui), else the width the game font measured
// before or an estimate (6 per ASCII character, 11 per other character).
[[nodiscard]] float layoutTextWidth(std::string const& s);
// The context layoutTextWidth measures with while a screen is laid out and
// drawn (nullptr: none).
void setLayoutGui(Gui2d* g);

} // namespace minihud::gui
