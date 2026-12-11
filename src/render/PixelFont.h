// SPDX-License-Identifier: LGPL-3.0-only
// A tiny 3 x 5 pixel font (digits, A-Z and some punctuation) drawn as colored quads, for the world space text
// of the overlays (light level numbers, position text plates). Java MiniHUD
// uses textures / the font renderer for these.
#pragma once

#include <string_view>

#include "render/VertexBuilder.h"
#include "util/Geometry.h"

namespace minihud::render::font {

inline constexpr int kGlyphWidth   = 3;
inline constexpr int kGlyphHeight  = 5;
inline constexpr int kGlyphAdvance = 4;

// Width in font pixels.
[[nodiscard]] int textWidth(std::string_view text);

// Draws text in a plane: origin is the top-left corner, right / down are
// the unit axes of the text, pixel is the size of one font pixel. All in
// camera relative coordinates.
void drawText(
    std::string_view text,
    DVec3 const&     origin,
    DVec3 const&     right,
    DVec3 const&     down,
    double           pixel,
    Color4f const&   color,
    VertexBuilder&   quads
);

} // namespace minihud::render::font
