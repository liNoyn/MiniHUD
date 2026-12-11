// SPDX-License-Identifier: LGPL-3.0-only
// Bedrock implementations of the vanilla Java debug renderers that MiniHUD
// exposes as renderer toggles (DebugRendererCollisionBox,
// DebugRendererSolidFace, DebugRendererHeightMap, DebugRendererWater) and,
// from MiniHUD 1.21 (sakura-ryoko/minihud), the chunk border, lava and
// block / sky light debug renderers.
// Bedrock has no such renderers, so they are drawn as MiniHUD overlays.
#include "render/Overlays.h"

#include <chrono>
#include <cmath>
#include <numbers>
#include <string>

#include "config/Configs.h"
#include "render/PixelFont.h"
#include "render/ShapeRenderUtils.h"
#include "render/WorldAccess.h"

namespace minihud::render {

namespace {

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// A face quad of the block, pushed out by `off`.
void faceQuad(BPos const& p, Direction side, double off, DVec3 const& cam, Color4f const& c, VertexBuilder& q) {
    double const x0 = p.x - cam.x, y0 = p.y - cam.y, z0 = p.z - cam.z;
    double const x1 = x0 + 1, y1 = y0 + 1, z1 = z0 + 1;
    switch (side) {
    case Direction::DOWN:
        q.posColor(x0, y0 - off, z0, c);
        q.posColor(x1, y0 - off, z0, c);
        q.posColor(x1, y0 - off, z1, c);
        q.posColor(x0, y0 - off, z1, c);
        break;
    case Direction::UP:
        q.posColor(x0, y1 + off, z0, c);
        q.posColor(x0, y1 + off, z1, c);
        q.posColor(x1, y1 + off, z1, c);
        q.posColor(x1, y1 + off, z0, c);
        break;
    case Direction::NORTH:
        q.posColor(x0, y0, z0 - off, c);
        q.posColor(x0, y1, z0 - off, c);
        q.posColor(x1, y1, z0 - off, c);
        q.posColor(x1, y0, z0 - off, c);
        break;
    case Direction::SOUTH:
        q.posColor(x0, y0, z1 + off, c);
        q.posColor(x1, y0, z1 + off, c);
        q.posColor(x1, y1, z1 + off, c);
        q.posColor(x0, y1, z1 + off, c);
        break;
    case Direction::WEST:
        q.posColor(x0 - off, y0, z0, c);
        q.posColor(x0 - off, y0, z1, c);
        q.posColor(x0 - off, y1, z1, c);
        q.posColor(x0 - off, y1, z0, c);
        break;
    case Direction::EAST:
        q.posColor(x1 + off, y0, z0, c);
        q.posColor(x1 + off, y1, z0, c);
        q.posColor(x1 + off, y1, z1, c);
        q.posColor(x1 + off, y0, z1, c);
        break;
    }
}

// Bedrock face index (0 down, 1 up, 2 north, 3 south, 4 west, 5 east)
// matches the Java EnumFacing order used by Direction.
int faceIndex(Direction d) { return static_cast<int>(d); }

void line(double x0, double y0, double z0, double x1, double y1, double z1, Color4f const& c, VertexBuilder& b) {
    b.posColor(x0, y0, z0, c);
    b.posColor(x1, y1, z1, c);
}

// Text on a block top, centered at (cx, y, cz) (camera relative), readable
// for a viewer facing along the yaw (like the light level numbers).
// DebugRenderer.drawString(): a vertical text plate turned towards the camera
// (yaw), standing on the given point.
void standingText(std::string const& text, double cx, double y, double cz, float yaw, double pixel, Color4f const& c, VertexBuilder& q) {
    double const yawRad = yaw * std::numbers::pi / 180.0;
    double const rx = -std::cos(yawRad), rz = -std::sin(yawRad);
    double const hw = font::textWidth(text) * pixel / 2.0;
    font::drawText(text, {cx - rx * hw, y + font::kGlyphHeight * pixel, cz - rz * hw}, {rx, 0, rz}, {0, -1, 0}, pixel, c, q);
}

void topText(std::string const& text, double cx, double y, double cz, float yaw, double pixel, Color4f const& c, VertexBuilder& q) {
    int const i = static_cast<int>(std::floor(yaw / 90.0 + 0.5)) & 3; // 0 south, 1 west, 2 north, 3 east
    static constexpr double kRight[4][2] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}};
    double const rx = kRight[i][0], rz = kRight[i][1];
    double const dx = -rz, dz = rx; // towards the viewer
    double const hw = font::textWidth(text) * pixel / 2.0, hh = font::kGlyphHeight * pixel / 2.0;
    font::drawText(text, {cx - rx * hw - dx * hh, y, cz - rz * hw - dz * hh}, {rx, 0, rz}, {dx, 0, dz}, pixel, c, q);
}

} // namespace

bool OverlayRendererDebug::shouldRender() const { return minihud::isEnabled(mToggle); }

bool OverlayRendererDebug::needsUpdate(OverlayContext const& ctx) {
    // The vanilla debug renderers redraw every frame; refresh twice a second.
    std::int64_t const now = nowMs();
    if (mNeedsUpdate || now - mLastUpdateTime > 500) return true;
    return std::abs(ctx.entityBlockPos.x - mLastUpdatePos.x) > 2 || std::abs(ctx.entityBlockPos.y - mLastUpdatePos.y) > 2
        || std::abs(ctx.entityBlockPos.z - mLastUpdatePos.z) > 2;
}

void OverlayRendererDebug::update(DVec3 const& cam, OverlayContext const& ctx) {
    mLastUpdateTime   = nowMs();
    BlockSource& w    = *ctx.region;
    BPos const   c    = ctx.entityBlockPos;
    int const    r    = config::Generic::DEBUG_RENDERER_RADIUS.getIntegerValue();
    int const    minY = std::max(c.y - r, ctx.minY);
    int const    maxY = std::min(c.y + r, ctx.maxY - 1);

    startBuffers();
    switch (mToggle) {
    case Renderer::DEBUG_BLOCK_COLLISION_BOXES: {
        Color4f const          color = config::Colors::DEBUG_COLLISION_BOX_COLOR.getColor();
        std::vector<world::Box> boxes;
        for (int x = c.x - r; x <= c.x + r; ++x) {
            for (int z = c.z - r; z <= c.z + r; ++z) {
                if (!world::isChunkLoaded(w, x >> 4, z >> 4)) continue;
                for (int y = minY; y <= maxY; ++y) {
                    boxes.clear();
                    world::collisionBoxes(w, {x, y, z}, boxes);
                    for (auto const& b : boxes) {
                        constexpr double e = 0.002;
                        renderBoxEdgeLines(b.minX - e - cam.x, b.minY - e - cam.y, b.minZ - e - cam.z, b.maxX + e - cam.x, b.maxY + e - cam.y,
                                           b.maxZ + e - cam.z, color, mLineBuilder);
                    }
                }
            }
        }
        break;
    }
    case Renderer::DEBUG_BLOCK_SOLID_FACES: {
        Color4f const color = config::Colors::DEBUG_SOLID_FACE_COLOR.getColor();
        for (int x = c.x - r; x <= c.x + r; ++x) {
            for (int z = c.z - r; z <= c.z + r; ++z) {
                if (!world::isChunkLoaded(w, x >> 4, z >> 4)) continue;
                for (int y = minY; y <= maxY; ++y) {
                    BPos const p{x, y, z};
                    if (world::isAir(w, p)) continue;
                    for (Direction side : kAllDirections) {
                        // Only faces next to a non-full neighbor can be seen
                        if (world::isSolid(w, p.offset(side))) continue;
                        if (world::isFaceSolid(w, p, faceIndex(side))) faceQuad(p, side, 0.002, cam, color, mQuadBuilder);
                    }
                }
            }
        }
        break;
    }
    case Renderer::DEBUG_HEIGHT_MAP: {
        Color4f const color = config::Colors::DEBUG_HEIGHT_MAP_COLOR.getColor();
        for (int x = c.x - r; x <= c.x + r; ++x) {
            for (int z = c.z - r; z <= c.z + r; ++z) {
                if (!world::isChunkLoaded(w, x >> 4, z >> 4)) continue;
                int const    h  = world::heightValue(w, x, z);
                double const y  = h + 0.09375 - cam.y;
                double const x0 = x + 0.1 - cam.x, x1 = x + 0.9 - cam.x;
                double const z0 = z + 0.1 - cam.z, z1 = z + 0.9 - cam.z;
                mQuadBuilder.posColor(x0, y, z0, color);
                mQuadBuilder.posColor(x0, y, z1, color);
                mQuadBuilder.posColor(x1, y, z1, color);
                mQuadBuilder.posColor(x1, y, z0, color);
            }
        }
        break;
    }
    case Renderer::DEBUG_WATER: {
        Color4f const kLevelText = Color4f::fromColor(0xFF000000u); // black, like vanilla
        Color4f const color = config::Colors::DEBUG_WATER_COLOR.getColor();
        Color4f const text  = color.withAlpha(1.f);
        for (int x = c.x - r; x <= c.x + r; ++x) {
            for (int z = c.z - r; z <= c.z + r; ++z) {
                if (!world::isChunkLoaded(w, x >> 4, z >> 4)) continue;
                for (int y = minY; y <= maxY; ++y) {
                    BPos const p{x, y, z};
                    auto const depth = world::waterDepth(w, p);
                    if (!depth) continue;
                    // FluidState.getHeight(): full under the same fluid,
                    // else 8/9 for a source, lower per flowing level.
                    int const    level  = *depth;
                    double const height = world::waterDepth(w, {x, y + 1, z}) ? 1.0 : (level >= 8 ? 8 : 8 - level) / 9.0;
                    double const x0 = x - cam.x, z0 = z - cam.z, y0 = y - cam.y;
                    renderBoxEdgeLines(x0 + 0.01, y0 + 0.01, z0 + 0.01, x0 + 0.99, y0 + height, z0 + 0.99, text, mLineBuilder);
                    renderBoxTopQuad(x0 + 0.01, z0 + 0.01, x0 + 0.99, y0 + height, z0 + 0.99, color, mQuadBuilder);
                    // The fluid level at the fluid height, as WaterDebugRenderer.
                    standingText(std::to_string(level), x0 + 0.5, y0 + height + 0.05, z0 + 0.5, ctx.yaw, 0.04, kLevelText, mQuadBuilder);
                }
            }
        }
        break;
    }
    case Renderer::DEBUG_LAVA: {
        Color4f const kLevelText = Color4f::fromColor(0xFF000000u);
        Color4f const color = config::Colors::DEBUG_LAVA_COLOR.getColor();
        Color4f const text  = color.withAlpha(1.f);
        for (int x = c.x - r; x <= c.x + r; ++x) {
            for (int z = c.z - r; z <= c.z + r; ++z) {
                if (!world::isChunkLoaded(w, x >> 4, z >> 4)) continue;
                for (int y = minY; y <= maxY; ++y) {
                    auto const depth = world::lavaDepth(w, {x, y, z});
                    if (!depth) continue;
                    int const    level  = *depth;
                    double const height = world::lavaDepth(w, {x, y + 1, z}) ? 1.0 : (level >= 8 ? 8 : 8 - level) / 9.0;
                    double const x0 = x - cam.x, z0 = z - cam.z, y0 = y - cam.y;
                    renderBoxEdgeLines(x0 + 0.01, y0 + 0.01, z0 + 0.01, x0 + 0.99, y0 + height, z0 + 0.99, text, mLineBuilder);
                    renderBoxTopQuad(x0 + 0.01, z0 + 0.01, x0 + 0.99, y0 + height, z0 + 0.99, color, mQuadBuilder);
                    // The fluid level at the fluid height, as WaterDebugRenderer.
                    standingText(std::to_string(level), x0 + 0.5, y0 + height + 0.05, z0 + 0.5, ctx.yaw, 0.04, kLevelText, mQuadBuilder);
                }
            }
        }
        break;
    }
    case Renderer::DEBUG_BLOCK_LIGHT:
    case Renderer::DEBUG_SKY_LIGHT: {
        // LightDebugRenderer: the stored light value of the air blocks around
        // the player, written on the block below's top face.
        bool const    sky = mToggle == Renderer::DEBUG_SKY_LIGHT;
        int const     lr  = std::min(r, 10);
        int const     y0  = std::max(c.y - lr, ctx.minY);
        int const     y1  = std::min(c.y + lr, ctx.maxY - 1);
        for (int x = c.x - lr; x <= c.x + lr; ++x) {
            for (int z = c.z - lr; z <= c.z + lr; ++z) {
                if (!world::isChunkLoaded(w, x >> 4, z >> 4)) continue;
                for (int y = y0; y <= y1; ++y) {
                    BPos const p{x, y, z};
                    if (!world::isAir(w, p)) continue;
                    auto const [block, skyLight] = world::light(w, p);
                    int const value = sky ? skyLight : block;
                    if (value <= 0 && !sky) continue;
                    // green (bright) .. red (dark)
                    float const   f = static_cast<float>(value) / 15.f;
                    Color4f const col = Color4f::fromFloats(1.f - f, f, sky ? 1.f : 0.2f, 1.f);
                    topText(std::to_string(value), x + 0.5 - cam.x, y + 0.005 - cam.y, z + 0.5 - cam.z, ctx.yaw, 0.06, col, mQuadBuilder);
                }
            }
        }
        break;
    }
    case Renderer::DEBUG_CHUNK_BORDER: {
        // ChunkBorderDebugRenderer: red corner lines of the neighboring
        // chunks, yellow / blue lines on the current chunk's walls (blue every
        // 16 blocks, at the sub chunk boundaries).
        Color4f const red    = Color4f::fromColor(0xFFFF0000u);
        Color4f const yellow = Color4f::fromColor(0xFFFFFF00u);
        Color4f const blue   = Color4f::fromColor(0xFF4040FFu);
        double const  bx  = (c.x >> 4) * 16 - cam.x;
        double const  bz  = (c.z >> 4) * 16 - cam.z;
        double const  yMn = ctx.minY - cam.y;
        double const  yMx = ctx.maxY - cam.y;
        for (int i = -16; i <= 32; i += 16) {
            for (int j = -16; j <= 32; j += 16) {
                if ((i == 0 || i == 16) && (j == 0 || j == 16)) continue;
                line(bx + i, yMn, bz + j, bx + i, yMx, bz + j, red, mLineBuilder);
            }
        }
        for (int i = 0; i <= 16; i += 2) {
            Color4f const& col = (i == 0 || i == 16) ? blue : yellow;
            line(bx + i, yMn, bz, bx + i, yMx, bz, col, mLineBuilder);
            line(bx + i, yMn, bz + 16, bx + i, yMx, bz + 16, col, mLineBuilder);
            line(bx, yMn, bz + i, bx, yMx, bz + i, col, mLineBuilder);
            line(bx + 16, yMn, bz + i, bx + 16, yMx, bz + i, col, mLineBuilder);
        }
        for (int y = ctx.minY; y <= ctx.maxY; y += 2) {
            Color4f const& col = (y & 15) == 0 ? blue : yellow;
            double const   yy  = y - cam.y;
            line(bx, yy, bz, bx + 16, yy, bz, col, mLineBuilder);
            line(bx + 16, yy, bz, bx + 16, yy, bz + 16, col, mLineBuilder);
            line(bx + 16, yy, bz + 16, bx, yy, bz + 16, col, mLineBuilder);
            line(bx, yy, bz + 16, bx, yy, bz, col, mLineBuilder);
        }
        break;
    }
    default: break;
    }
    uploadBuffers();
}

} // namespace minihud::render
