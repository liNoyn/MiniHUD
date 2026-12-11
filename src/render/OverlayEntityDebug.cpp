// SPDX-License-Identifier: LGPL-3.0-only
// The MiniHUD 1.21 (sakura-ryoko/minihud, LGPL-3.0) entity debug renderer
// toggles: debugEntityHitboxes (the vanilla Java hitbox renderer, F3+B) and
// debugSupportingBlock (the vanilla supporting block renderer). Bedrock has
// neither, so both are drawn from the client entities every frame.
#include "render/Overlays.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <limits>
#include <vector>

#include "mc/world/actor/Actor.h"
#include "mc/world/level/Level.h"
#include "mc/world/phys/AABB.h"

#include "config/Configs.h"
#include "render/ShapeRenderUtils.h"
#include "render/WorldAccess.h"

namespace minihud::render {

namespace {

constexpr double kMaxDistance = 64.0;

void line(DVec3 const& a, DVec3 const& b, DVec3 const& cam, Color4f const& c, VertexBuilder& lines) {
    lines.posColor(a.x - cam.x, a.y - cam.y, a.z - cam.z, c);
    lines.posColor(b.x - cam.x, b.y - cam.y, b.z - cam.z, c);
}

// The block an entity stands on: below its feet, the block whose collision
// boxes touch the bottom of the entity's box, the closest one to its
// position (Entity.mainSupportingBlockPos).
std::optional<BPos> supportingBlock(BlockSource& w, AABB const& box) {
    double const feet = box.min.y;
    int const    y    = static_cast<int>(std::floor(feet - 1e-3));
    double const cx = (box.min.x + box.max.x) / 2.0, cz = (box.min.z + box.max.z) / 2.0;
    std::optional<BPos>      best;
    double                   bestDist = std::numeric_limits<double>::max();
    std::vector<world::Box>  boxes;
    for (int x = static_cast<int>(std::floor(box.min.x)); x <= static_cast<int>(std::floor(box.max.x - 1e-7)); ++x) {
        for (int z = static_cast<int>(std::floor(box.min.z)); z <= static_cast<int>(std::floor(box.max.z - 1e-7)); ++z) {
            for (int dy = 0; dy <= 1; ++dy) { // fences and walls reach 1.5 blocks
                BPos const p{x, y - dy, z};
                boxes.clear();
                world::collisionBoxes(w, p, boxes);
                bool touches = false;
                for (auto const& b : boxes) {
                    if (std::abs(b.maxY - feet) < 1e-3 && b.maxX > box.min.x && b.minX < box.max.x && b.maxZ > box.min.z && b.minZ < box.max.z) {
                        touches = true;
                        break;
                    }
                }
                if (!touches) continue;
                double const d = (x + 0.5 - cx) * (x + 0.5 - cx) + (y - dy + 0.5 - feet) * (y - dy + 0.5 - feet) + (z + 0.5 - cz) * (z + 0.5 - cz);
                if (d < bestDist) {
                    bestDist = d;
                    best     = p;
                }
            }
        }
    }
    return best;
}

} // namespace

void renderEntityDebug(DVec3 const& cam, OverlayContext const& ctx, VertexBuilder& quads, VertexBuilder& lines) {
    bool const hitboxes   = minihud::isEnabled(Renderer::DEBUG_ENTITY_HITBOXES);
    bool const supporting = minihud::isEnabled(Renderer::DEBUG_SUPPORTING_BLOCK);
    if ((!hitboxes && !supporting) || !ctx.level || !ctx.region || !ctx.player) return;
    if (!config::Generic::OVERLAYS_RENDERING_TOGGLE.getBooleanValue()) return;

    Color4f const white = Color4f::fromColor(0xFFFFFFFFu);
    Color4f const red   = Color4f::fromColor(0xFFFF0000u);
    Color4f const blue  = Color4f::fromColor(0xFF0000FFu);
    Color4f const supP  = Color4f::fromColor(0x6000FF00u); // player
    Color4f const supE  = Color4f::fromColor(0x60FFFF00u); // other entities

    for (Actor* actor : ctx.level->getRuntimeActorList()) {
        if (!actor || !actor->isAlive()) continue;
        AABB const& b  = actor->getAABB();
        double const cx = (b.min.x + b.max.x) / 2.0, cz = (b.min.z + b.max.z) / 2.0;
        double const dx = cx - ctx.entityPos.x, dy = b.min.y - ctx.entityPos.y, dz = cz - ctx.entityPos.z;
        if (dx * dx + dy * dy + dz * dz > kMaxDistance * kMaxDistance) continue;
        bool const self = actor == reinterpret_cast<Actor*>(ctx.player);

        if (hitboxes && !self && b.max.x > b.min.x) {
            // EntityRenderDispatcher.renderHitbox(): the box, the eye level
            // (red) and the look direction (blue).
            renderBoxEdgeLines(b.min.x - cam.x, b.min.y - cam.y, b.min.z - cam.z, b.max.x - cam.x, b.max.y - cam.y, b.max.z - cam.z, white, lines);
            Vec3 const   eye = actor->getEyePos();
            double const ey  = std::clamp(static_cast<double>(eye.y), static_cast<double>(b.min.y), static_cast<double>(b.max.y));
            renderBoxEdgeLines(b.min.x - cam.x, ey - 0.01 - cam.y, b.min.z - cam.z, b.max.x - cam.x, ey + 0.01 - cam.y, b.max.z - cam.z, red, lines);
            Vec3 const view = actor->getViewVector(0.f);
            DVec3 const from{cx, ey, cz};
            line(from, {from.x + view.x * 2.0, from.y + view.y * 2.0, from.z + view.z * 2.0}, cam, blue, lines);
        }
        if (supporting && actor->isOnGround()) {
            if (auto p = supportingBlock(*ctx.region, b)) {
                Color4f const& c = self ? supP : supE;
                constexpr double e = 0.02;
                renderBoxEdgeLines(p->x - e - cam.x, p->y - e - cam.y, p->z - e - cam.z, p->x + 1 + e - cam.x, p->y + 1 + e - cam.y, p->z + 1 + e - cam.z, c.withAlpha(1.f), lines);
                renderBlockPosSideQuads(*p, e, c, cam, quads);
            }
        }
    }
}

} // namespace minihud::render
