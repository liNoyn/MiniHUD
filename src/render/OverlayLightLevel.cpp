// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.renderer.OverlayRendererLightLevel (maruohon/minihud,
// LGPL-3.0). Java draws the numbers from a texture atlas; here the digits
// are drawn as small colored quads (a 3 x 5 pixel font) lying on the block
// top, so they go through the same untextured overlay meshes.
#include "render/Overlays.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "config/Configs.h"
#include "config/Values.h"
#include "render/PixelFont.h"
#include "render/WorldAccess.h"

namespace minihud::render {

namespace {

constexpr double kPixel = 0.04; // block units per font pixel

// The number's "right" and "down" axes on the block top, and the block
// corner its (0, 0) is at, for a viewer facing the given direction.
struct Frame {
    double ox, oz; // origin corner
    double rx, rz; // right
    double dx, dz; // down (towards the viewer)
};

Frame frameFor(Direction facing) {
    switch (facing) {
    case Direction::SOUTH: return {1, 1, -1, 0, 0, -1};
    case Direction::EAST: return {1, 0, 0, 1, -1, 0};
    case Direction::WEST: return {0, 1, 0, -1, 1, 0};
    case Direction::NORTH:
    default: return {0, 0, 1, 0, 0, 1};
    }
}

// Entity.getHorizontalFacing() from the yaw (0 = south, 90 = west).
Direction horizontalFacing(float yaw) {
    int const i = static_cast<int>(std::floor(yaw / 90.0 + 0.5)) & 3;
    static constexpr Direction kByIndex[] = {Direction::SOUTH, Direction::WEST, Direction::NORTH, Direction::EAST};
    return kByIndex[i];
}

// sakura-ryoko/minihud number colors: spawnable, lit, or in between
Color4f const& numberColor(int value, int dim, int safe, Color4f const& dark, Color4f const& dimC, Color4f const& lit) {
    if (value < safe) return dark;
    return value > dim ? lit : dimC;
}

void renderNumber(
    int            value,
    BPos const&    pos,
    double         posY,
    double         offU,
    double         offV,
    double         yOffset,
    Frame const&   f,
    DVec3 const&   cam,
    Color4f const& color,
    VertexBuilder& quads
) {
    std::string const text = std::to_string(value);
    DVec3 const origin{pos.x + f.ox + f.rx * offU + f.dx * offV - cam.x, posY + yOffset - cam.y, pos.z + f.oz + f.rz * offU + f.dz * offV - cam.z};
    font::drawText(text, origin, DVec3{f.rx, 0, f.rz}, DVec3{f.dx, 0, f.dz}, kPixel, color, quads);
}

} // namespace

bool OverlayRendererLightLevel::renderThrough() const { return config::Generic::LIGHT_LEVEL_RENDER_THROUGH.getBooleanValue(); }

bool OverlayRendererLightLevel::shouldRender() const { return minihud::isEnabled(Renderer::LIGHT_LEVEL); }

bool OverlayRendererLightLevel::needsUpdate(OverlayContext const& ctx) {
    if (mNeedsUpdate) return true;
    BPos const& p = ctx.entityBlockPos;
    if (std::abs(p.x - mLastUpdatePos.x) > 4 || std::abs(p.y - mLastUpdatePos.y) > 4 || std::abs(p.z - mLastUpdatePos.z) > 4) return true;
    return config::Generic::LIGHT_LEVEL_NUMBER_ROTATION.getBooleanValue() && horizontalFacing(ctx.yaw) != mLastDirection;
}

void OverlayRendererLightLevel::update(DVec3 const& cam, OverlayContext const& ctx) {
    BPos const center = ctx.entityBlockPos;
    updateLightLevels(ctx, center);
    mLastDirection = horizontalFacing(ctx.yaw);
    startBuffers();
    renderLightLevels(cam, ctx);
    uploadBuffers();
}

void OverlayRendererLightLevel::updateLightLevels(OverlayContext const& ctx, BPos const& center) {
    mLightInfoList.clear();
    BlockSource& world  = *ctx.region;
    int const    radius = config::Generic::LIGHT_LEVEL_RANGE.getIntegerValue();
    int const    minX = center.x - radius, maxX = center.x + radius;
    int const    minZ = center.z - radius, maxZ = center.z + radius;
    int const    minY = std::max(center.y - radius, ctx.minY + 1);
    int const    maxY = std::min(center.y + radius, ctx.maxY - 2);
    bool const   skipBlockCheck = config::Generic::LIGHT_LEVEL_SKIP_BLOCK_CHECK.getBooleanValue();
    bool const   underWater     = config::Generic::LIGHT_LEVEL_UNDER_WATER.getBooleanValue();
    bool const   collisionCheck = config::Generic::LIGHT_LEVEL_COLLISION_CHECK.getBooleanValue();
    bool const   autoHeight     = config::Generic::LIGHT_LEVEL_AUTO_HEIGHT.getBooleanValue();
    std::vector<world::Box> boxes;

    for (int cx = minX >> 4; cx <= maxX >> 4; ++cx) {
        for (int cz = minZ >> 4; cz <= maxZ >> 4; ++cz) {
            if (!world::isChunkLoaded(world, cx, cz)) continue;
            int const xs = std::max(minX, cx << 4), xe = std::min(maxX, (cx << 4) + 15);
            int const zs = std::max(minZ, cz << 4), ze = std::min(maxZ, (cz << 4) + 15);
            for (int x = xs; x <= xe; ++x) {
                for (int z = zs; z <= ze; ++z) {
                    // Java: up to the top of the highest non-empty sub chunk + 1
                    int const h   = world::heightValue(world, x, z);
                    int const top = std::min(maxY, ((h - ctx.minY) / 16 + 1) * 16 + ctx.minY + 1);
                    for (int y = minY; y <= top; ++y) {
                        BPos const pos{x, y, z};
                        if (!world::canSpawnAt(world, pos, skipBlockCheck, underWater)) continue;
                        boxes.clear();
                        if (collisionCheck || autoHeight) world::collisionBoxes(world, pos, boxes);
                        // lightLevelCollisionCheck: only spots without a collision shape
                        if (collisionCheck && !boxes.empty()) continue;
                        double markerY = pos.y;
                        if (autoHeight) {
                            // lightLevelAutoHeight: on top of a partial block (snow layer, carpet...)
                            double top = 0.0;
                            for (auto const& b : boxes) top = std::max(top, b.maxY - pos.y);
                            if (top >= 1.0) continue;
                            markerY += top;
                        }
                        auto const [block, sky] = world::light(world, pos);
                        mLightInfoList.push_back({pos, markerY, block, sky});
                    }
                }
            }
        }
    }
}

void OverlayRendererLightLevel::renderLightLevels(DVec3 const& cam, OverlayContext const&) {
    using namespace config;
    int const  dim        = Generic::LIGHT_LEVEL_THRESHOLD_DIM.getIntegerValue();
    int const  safe       = Generic::LIGHT_LEVEL_THRESHOLD_SAFE.getIntegerValue();
    auto const numberCond = Generic::LIGHT_LEVEL_NUMBER_CONDITION.getValue<LightLevelRenderCondition>();
    auto const markerCond = Generic::LIGHT_LEVEL_MARKER_CONDITION.getValue<LightLevelRenderCondition>();
    auto const numberMode = Generic::LIGHT_LEVEL_NUMBER_MODE.getValue<LightLevelNumberMode>();
    auto const markerMode = Generic::LIGHT_LEVEL_MARKER_MODE.getValue<LightLevelMarkerMode>();
    bool const colored    = Generic::LIGHT_LEVEL_COLORED_NUMBERS.getBooleanValue();
    double const zOffset  = Generic::LIGHT_LEVEL_Z_OFFSET.getDoubleValue();
    Direction const numberFacing = Generic::LIGHT_LEVEL_NUMBER_ROTATION.getBooleanValue() ? mLastDirection : Direction::NORTH;
    Frame const     frame        = frameFor(numberFacing);

    if (numberMode == LightLevelNumberMode::BLOCK || numberMode == LightLevelNumberMode::BOTH) {
        Color4f const dark  = colored ? Colors::LIGHT_LEVEL_NUMBER_BLOCK_DARK.getColor() : Color4f::WHITE;
        Color4f const dimC  = colored ? Colors::LIGHT_LEVEL_NUMBER_BLOCK_DIM.getColor() : Color4f::WHITE;
        Color4f const lit   = colored ? Colors::LIGHT_LEVEL_NUMBER_BLOCK_LIT.getColor() : Color4f::WHITE;
        double const  u     = Generic::LIGHT_LEVEL_NUMBER_OFFSET_BLOCK.x();
        double const  v     = Generic::LIGHT_LEVEL_NUMBER_OFFSET_BLOCK.y();
        for (auto const& info : mLightInfoList) {
            if (!shouldRenderLightLevel(numberCond, info.block, dim, safe)) continue;
            renderNumber(info.block, info.pos, info.y, u, v, zOffset, frame, cam, numberColor(info.block, dim, safe, dark, dimC, lit), mQuadBuilder);
        }
    }
    if (numberMode == LightLevelNumberMode::SKY || numberMode == LightLevelNumberMode::BOTH) {
        Color4f const dark  = colored ? Colors::LIGHT_LEVEL_NUMBER_SKY_DARK.getColor() : Color4f::WHITE;
        Color4f const dimC  = colored ? Colors::LIGHT_LEVEL_NUMBER_SKY_DIM.getColor() : Color4f::WHITE;
        Color4f const lit   = colored ? Colors::LIGHT_LEVEL_NUMBER_SKY_LIT.getColor() : Color4f::WHITE;
        double const  u     = Generic::LIGHT_LEVEL_NUMBER_OFFSET_SKY.x();
        double const  v     = Generic::LIGHT_LEVEL_NUMBER_OFFSET_SKY.y();
        for (auto const& info : mLightInfoList) {
            if (!shouldRenderLightLevel(numberCond, info.sky, dim, safe)) continue;
            renderNumber(info.sky, info.pos, info.y, u, v, zOffset, frame, cam, numberColor(info.sky, dim, safe, dark, dimC, lit), mQuadBuilder);
        }
    }

    if (markerMode == LightLevelMarkerMode::NONE) return;
    Color4f const colorSkyLit   = Colors::LIGHT_LEVEL_MARKER_LIT.getColor();
    Color4f const colorDark     = Colors::LIGHT_LEVEL_MARKER_DARK.getColor();
    Color4f const colorDim      = Colors::LIGHT_LEVEL_MARKER_DIM.getColor();
    Color4f const colorBlockLit = Colors::LIGHT_LEVEL_MARKER_BLOCK_LIT.getColor();
    double const  markerSize = Generic::LIGHT_LEVEL_MARKER_SIZE.getDoubleValue();
    double const  offset1    = (1.0 - markerSize) / 2.0;
    double const  offset2    = 1.0 - offset1;

    for (auto const& info : mLightInfoList) {
        if (!shouldRenderLightLevel(markerCond, info.block, dim, safe)) continue;
        // sakura-ryoko/minihud: spawnable spots by the sky light, others by
        // the block light
        Color4f const& color = info.block < safe ? (info.sky >= safe ? colorSkyLit : colorDark) : (info.block > dim ? colorBlockLit : colorDim);
        double const   x     = info.pos.x - cam.x;
        double const   y     = info.y + zOffset - cam.y;
        double const   z     = info.pos.z - cam.z;
        if (markerMode == LightLevelMarkerMode::SQUARE) {
            mLineBuilder.posColor(x + offset1, y, z + offset1, color);
            mLineBuilder.posColor(x + offset1, y, z + offset2, color);
            mLineBuilder.posColor(x + offset1, y, z + offset2, color);
            mLineBuilder.posColor(x + offset2, y, z + offset2, color);
            mLineBuilder.posColor(x + offset2, y, z + offset2, color);
            mLineBuilder.posColor(x + offset2, y, z + offset1, color);
            mLineBuilder.posColor(x + offset2, y, z + offset1, color);
            mLineBuilder.posColor(x + offset1, y, z + offset1, color);
        } else { // CROSS
            mLineBuilder.posColor(x + offset1, y, z + offset1, color);
            mLineBuilder.posColor(x + offset2, y, z + offset2, color);
            mLineBuilder.posColor(x + offset1, y, z + offset2, color);
            mLineBuilder.posColor(x + offset2, y, z + offset1, color);
        }
    }
}

} // namespace minihud::render
