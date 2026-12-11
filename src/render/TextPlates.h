// SPDX-License-Identifier: LGPL-3.0-only
// malilib's RenderUtils.scheduleTextPlate() / TextPlateRenderer: lines of
// text on a camera facing plate in the world, drawn with the game's font
// (so translated names and "§" formatting work).
//
// Bedrock: the plates are projected with the camera of the last world frame
// and drawn on the HUD. A plate keeps its world size (Java: `scale` blocks per
// font pixel) and is hidden when the view to it is blocked by an opaque block
// unless it renders through (Java: the depth test).
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "util/Geometry.h"

namespace minihud::gui {
class Gui2d;
}

namespace minihud::render {

struct TextPlate {
    std::vector<std::string> lines;
    DVec3                    pos;   // top center
    double                   scale; // blocks per font pixel (Java: 0.01 * villagerTextScale)
    bool                     renderThrough = false;
    std::uint32_t            textColor     = 0xFFFFFFFF;
    std::uint32_t            background    = 0x40000000;
};

// The camera of a world frame (WorldRenderer).
void setPlateCamera(DVec3 const& cameraPos, float const* projection16, float const* viewWorld16, float partialTicks);
[[nodiscard]] float platePartialTicks();

// Plate producers, run once per HUD frame.
using PlateProducer = std::function<void(std::vector<TextPlate>& out)>;
void addPlateProducer(PlateProducer producer);

void drawTextPlates(gui::Gui2d& g);

} // namespace minihud::render
