// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.renderer.OverlayRendererStructures (maruohon/minihud,
// LGPL-3.0).
#include "render/Overlays.h"

#include <cmath>

#include "config/Configs.h"
#include "data/StructureData.h"
#include "render/ShapeRenderUtils.h"

namespace minihud::render {

namespace {

std::uint64_t gSeenRevision = ~0ull;

IntBoundingBox toIntBox(data::StructureBox const& b) { return {b.minX, b.minY, b.minZ, b.maxX, b.maxY, b.maxZ}; }

bool anyStructureEnabled() {
    for (std::size_t i = 0; i < static_cast<std::size_t>(Structure::COUNT); ++i) {
        if (structure(static_cast<Structure>(i)).isEnabled()) return true;
    }
    return false;
}

} // namespace

bool OverlayRendererStructures::shouldRender() const {
    return minihud::isEnabled(Renderer::STRUCTURE_BOUNDING_BOXES)
           && (anyStructureEnabled() || config::Generic::STRUCTURES_SPAWN_AREAS.getBooleanValue());
}

bool OverlayRendererStructures::renderThrough() const { return config::Generic::STRUCTURES_RENDER_THROUGH.getBooleanValue(); }

bool OverlayRendererStructures::needsUpdate(OverlayContext const& ctx) {
    int const range = (ctx.renderDistanceChunks + 2);
    data::StructureData::get().requestUpdate(ctx.dimension, ctx.entityBlockPos, range);
    if (mNeedsUpdate || data::StructureData::get().revision() != gSeenRevision) return true;
    int const hysteresis = 16;
    return std::abs(ctx.entityBlockPos.x - mLastUpdatePos.x) > hysteresis || std::abs(ctx.entityBlockPos.z - mLastUpdatePos.z) > hysteresis;
}

void OverlayRendererStructures::update(DVec3 const& cam, OverlayContext const& ctx) {
    gSeenRevision          = data::StructureData::get().revision();
    int const    maxRange  = (ctx.renderDistanceChunks + 2) * 16;
    BPos const&  playerPos = ctx.entityBlockPos;

    startBuffers();
    for (auto const& entry : data::StructureData::get().structures()) {
        StructureToggle& toggle = structure(entry.type);
        if (!toggle.isEnabled()) continue;
        auto const& bb = entry.box;
        // isStructureWithinRange()
        if (playerPos.x < bb.minX - maxRange || playerPos.x > bb.maxX + maxRange || playerPos.z < bb.minZ - maxRange
            || playerPos.z > bb.maxZ + maxRange) {
            continue;
        }
        Color4f const colorMain       = toggle.getColorMain().getColor();
        Color4f const colorComponents = toggle.getColorComponents().getColor();
        // structuresRenderOutlines / structuresRenderOutlinesWhite (sakura-ryoko/minihud)
        bool const    outlines        = config::Generic::STRUCTURES_RENDER_OUTLINES.getBooleanValue();
        bool const    white           = config::Generic::STRUCTURES_RENDER_OUTLINES_WHITE.getBooleanValue();
        auto          draw            = [&](IntBoundingBox const& box, Color4f const& color) {
            DVec3 const mn{box.minX - cam.x, box.minY - cam.y, box.minZ - cam.z};
            DVec3 const mx{box.maxX + 1 - cam.x, box.maxY + 1 - cam.y, box.maxZ + 1 - cam.z};
            renderBoxSideQuads(mn.x, mn.y, mn.z, mx.x, mx.y, mx.z, color, mQuadBuilder);
            if (outlines) renderBoxEdgeLines(mn.x, mn.y, mn.z, mx.x, mx.y, mx.z, white ? Color4f::WHITE : color, mLineBuilder);
        };
        draw(toIntBox(bb), colorMain);
        if (entry.components.size() == 1 && entry.components.front() == bb) continue;
        for (auto const& c : entry.components) draw(toIntBox(c), colorComponents);
    }

    // Bedrock's hardcoded spawn areas: the spawn spots, one block each
    if (config::Generic::STRUCTURES_SPAWN_AREAS.getBooleanValue()) {
        Color4f const color = config::Colors::HARDCODED_SPAWN_AREA_COLOR.getColor();
        for (BPos const& p : data::StructureData::get().spawnAreas()) {
            if (std::abs(p.x - playerPos.x) > maxRange || std::abs(p.z - playerPos.z) > maxRange) continue;
            double const x = p.x - cam.x, y = p.y - cam.y, z = p.z - cam.z;
            renderBoxSideQuads(x, y, z, x + 1, y + 1, z + 1, color, mQuadBuilder);
            renderBoxEdgeLines(x, y, z, x + 1, y + 1, z + 1, color, mLineBuilder);
        }
    }
    uploadBuffers();
}

} // namespace minihud::render
