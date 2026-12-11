// SPDX-License-Identifier: LGPL-3.0-only
// Ports of minihud.renderer.BaseBlockPositionListOverlayRenderer,
// OverlayRendererSpawnerPositions and OverlayRendererWaterFalls
// (maruohon/minihud, LGPL-3.0).
#include "render/Overlays.h"

#include <cmath>
#include <numbers>
#include <string>

#include "config/Configs.h"
#include "data/PositionData.h"
#include "render/PixelFont.h"
#include "render/ShapeRenderUtils.h"

namespace minihud::render {

namespace {

BlockPositionListOverlayRenderer::PositionMap toOrdered(data::PositionData::ChunkMap const& in) {
    BlockPositionListOverlayRenderer::PositionMap out;
    for (auto const& [key, list] : in) {
        auto& dst = out[key];
        dst.reserve(list.size());
        for (std::size_t i = 0; i < list.size(); ++i) dst.push_back({list[i], static_cast<int>(i)});
    }
    return out;
}

} // namespace

bool BlockPositionListOverlayRenderer::needsUpdate(OverlayContext const& ctx) {
    if (mNeedsUpdate || isDirty() || mWasDisabled) return true;
    int const h = mUpdatePositionHysteresis;
    return std::abs(ctx.entityBlockPos.x - mLastUpdatePos.x) > h || std::abs(ctx.entityBlockPos.z - mLastUpdatePos.z) > h;
}

void BlockPositionListOverlayRenderer::update(DVec3 const& cam, OverlayContext const& ctx) {
    mWasDisabled = false;
    PositionMap const all       = positions();
    Color4f const     color     = overlayColor();
    Color4f const     lineColor = color.withAlpha(1.f);
    int const         pcx       = ctx.entityBlockPos.x >> 4;
    int const         pcz       = ctx.entityBlockPos.z >> 4;

    mTextPositions.clear();
    startBuffers();
    for (auto const& [key, list] : all) {
        ChunkPos const cp = ChunkPos::fromLong(key);
        int const      d  = std::max(std::abs(cp.x - pcx), std::abs(cp.z - pcz));
        if (d > mOverlayRenderChunkRange) continue;
        for (auto const& op : list) {
            renderBlockPosSideQuads(op.pos, 0.001, color, cam, mQuadBuilder);
            renderBlockPosEdgeLines(op.pos, 0.001, lineColor, cam, mLineBuilder);
        }
        if (d <= mTextRenderChunkRange) mTextPositions[key] = list;
    }
    uploadBuffers();
}

void BlockPositionListOverlayRenderer::renderPositionText(DVec3 const& cam, OverlayContext const& ctx, VertexBuilder& quads) {
    if (!shouldRender() || mTextPositions.empty()) return;
    // A vertical text plate turned towards the camera (yaw only), like the
    // font renderer's billboards.
    double const yawRad = ctx.yaw * std::numbers::pi / 180.0;
    DVec3 const  right{-std::cos(yawRad), 0, -std::sin(yawRad)};
    DVec3 const  down{0, -1, 0};
    constexpr double kPixel = 0.035;
    Color4f const    color  = overlayColor().withAlpha(1.f);

    for (auto const& [key, list] : mTextPositions) {
        int const total = static_cast<int>(list.size());
        for (auto const& op : list) {
            std::string lines[2] = {std::to_string(op.pos.x) + ", " + std::to_string(op.pos.y) + ", " + std::to_string(op.pos.z), {}};
            if (total > 1) lines[1] = std::to_string(op.order + 1) + " of " + std::to_string(total);
            DVec3 const anchor{op.pos.x + 0.5 - cam.x, op.pos.y + 1.75 - cam.y, op.pos.z + 0.5 - cam.z};
            for (int i = 0; i < 2; ++i) {
                if (lines[i].empty()) continue;
                double const halfWidth = font::textWidth(lines[i]) * kPixel / 2.0;
                DVec3 const  origin    = anchor - right * halfWidth + down * (i * (font::kGlyphHeight + 2) * kPixel);
                font::drawText(lines[i], origin, right, down, kPixel, color, quads);
            }
        }
    }
}

// ---------------------------------------------------------------- spawners

bool OverlayRendererSpawnerPositions::shouldRender() const {
    bool const enabled = minihud::isEnabled(Renderer::SPAWNER_POSITIONS);
    if (!enabled) mWasDisabled = true;
    return enabled;
}

Color4f OverlayRendererSpawnerPositions::overlayColor() const { return config::Colors::SPAWNER_POSITIONS_OVERLAY_COLOR.getColor(); }

bool OverlayRendererSpawnerPositions::isDirty() const { return data::PositionData::get().spawnerRevision() != mSeenRevision; }

BlockPositionListOverlayRenderer::PositionMap OverlayRendererSpawnerPositions::positions() {
    mSeenRevision = data::PositionData::get().spawnerRevision();
    return toOrdered(data::PositionData::get().spawnerPositions());
}

// ---------------------------------------------------------------- water falls

bool OverlayRendererWaterFalls::shouldRender() const {
    bool const enabled = minihud::isEnabled(Renderer::WATER_FALLS);
    if (!enabled) mWasDisabled = true;
    return enabled;
}

bool OverlayRendererWaterFalls::needsUpdate(OverlayContext const& ctx) { return BlockPositionListOverlayRenderer::needsUpdate(ctx); }

Color4f OverlayRendererWaterFalls::overlayColor() const { return config::Colors::WATER_FALL_POSITIONS_OVERLAY_COLOR.getColor(); }

bool OverlayRendererWaterFalls::isDirty() const { return data::PositionData::get().waterFallRevision() != mSeenRevision; }

BlockPositionListOverlayRenderer::PositionMap OverlayRendererWaterFalls::positions() {
    mSeenRevision = data::PositionData::get().waterFallRevision();
    return toOrdered(data::PositionData::get().waterFallPositions());
}

} // namespace minihud::render
