// SPDX-License-Identifier: LGPL-3.0-only
// Village overlay (Bedrock addition, not in Java MiniHUD): the bounds of the
// villages around the player, their points of interest (beds, meeting areas
// such as bells, job sites) and a plate with the dwellers. With the villager
// info overlay, lines from the villagers to the job sites / beds they claimed.
//
// Bedrock keeps villages on the server (VillageManager of the dimension):
// read from the integrated server in single player, else from the MiniHUD
// server mod. Claimed POIs are drawn in full color, unclaimed ones faded.
#include "render/Overlays.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <mutex>
#include <optional>

#include "ll/api/service/Bedrock.h"
#include "ll/api/thread/ServerThreadExecutor.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/level/Level.h"
#include "mc/world/phys/AABB.h"
#include "mc/world/phys/HitResult.h"

#include "common/ServerData.h"
#include "config/Configs.h"
#include "net/ServerLink.h"
#include "render/ShapeRenderUtils.h"
#include "render/TextPlates.h"
#include "util/Lang.h"

namespace minihud::render {

namespace {

std::mutex                         gMutex;
std::vector<common::VillageRecord> gVillages;
std::uint64_t                      gGeneration  = 0;
std::int64_t                       gLastRequest = 0;
bool                               gPending     = false;

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool linksEnabled() {
    return minihud::isEnabled(Renderer::VILLAGER_INFO)
        && (config::Generic::VILLAGER_JOB_SITE_LINKS.getBooleanValue() || config::Generic::VILLAGER_BED_LINKS.getBooleanValue());
}

Color4f poiColor(common::PoiKind kind) {
    switch (kind) {
    case common::PoiKind::Bed: return config::Colors::VILLAGE_POI_BED.getColor();
    case common::PoiKind::MeetingArea: return config::Colors::VILLAGE_POI_MEETING.getColor();
    default: return config::Colors::VILLAGE_POI_JOB_SITE.getColor();
    }
}

Color4f withAlpha(Color4f const& c, float a) { return c.withAlpha(a); }

// A distinct color per villager (golden ratio hue steps over a hash of its id),
// so the pairs stay apart in a trading hall.
Color4f pairColor(std::int64_t id) {
    std::uint64_t h = static_cast<std::uint64_t>(id) * 0x9E3779B97F4A7C15ull;
    h ^= h >> 29;
    float const hue = std::fmod(static_cast<float>(h % 1000) / 1000.f * 0.618034f * 7.f, 1.f) * 6.f;
    float const x   = 1.f - std::fabs(std::fmod(hue, 2.f) - 1.f);
    float r = 0, g = 0, b = 0;
    switch (static_cast<int>(hue)) {
    case 0: r = 1, g = x; break;
    case 1: r = x, g = 1; break;
    case 2: g = 1, b = x; break;
    case 3: g = x, b = 1; break;
    case 4: r = x, b = 1; break;
    default: r = 1, b = x; break;
    }
    // lighten a little: pure hues are hard to see on grass and stone
    return Color4f::fromFloats(0.25f + r * 0.75f, 0.25f + g * 0.75f, 0.25f + b * 0.75f, 1.f);
}

Color4f dimmed(Color4f const& c) { return Color4f::fromFloats(c.r * 0.45f, c.g * 0.45f, c.b * 0.45f, c.a); }

enum class LinkMode { All = 0, Highlight = 1, TargetOnly = 2 };

} // namespace

void receiveVillages(std::vector<common::VillageRecord> list) {
    std::lock_guard lock(gMutex);
    gVillages = std::move(list);
    ++gGeneration;
}

void clearVillages() {
    std::lock_guard lock(gMutex);
    gVillages.clear();
    ++gGeneration;
}

// Client tick: asks for the villages once per second.
void tickVillages(OverlayContext const& ctx) {
    if (!ctx.player) return;
    if (!minihud::isEnabled(Renderer::VILLAGES) && !linksEnabled()) return;
    std::int64_t const now = nowMs();
    if (!ll::service::getServerInstance()) {
        if (!net::ServerLink::available()) return;
        {
            std::lock_guard lock(gMutex);
            if (now - gLastRequest < 1000) return;
            gLastRequest = now;
        }
        net::ServerLink::requestVillages(ctx.dimension, ctx.entityPos);
        return;
    }
    {
        std::lock_guard lock(gMutex);
        if (gPending || now - gLastRequest < 1000) return;
        gLastRequest = now;
        gPending     = true;
    }
    int const   dimension = ctx.dimension;
    DVec3 const center    = ctx.entityPos;
    ll::thread::ServerThreadExecutor::getDefault().execute([dimension, center] {
        std::vector<common::VillageRecord> list;
        if (auto level = ll::service::getLevel()) list = common::collectVillages(*level, dimension, center, 64.0);
        receiveVillages(std::move(list));
        std::lock_guard lock(gMutex);
        gPending = false;
    });
}

bool OverlayRendererVillages::shouldRender() const { return minihud::isEnabled(Renderer::VILLAGES); }

bool OverlayRendererVillages::needsUpdate(OverlayContext const&) {
    if (mNeedsUpdate) return true;
    std::lock_guard lock(gMutex);
    return gGeneration != mGeneration;
}

void OverlayRendererVillages::update(DVec3 const& cam, OverlayContext const&) {
    std::vector<common::VillageRecord> villages;
    {
        std::lock_guard lock(gMutex);
        villages    = gVillages;
        mGeneration = gGeneration;
    }
    startBuffers();
    Color4f const bounds = config::Colors::VILLAGE_BOUNDS.getColor();
    for (auto const& v : villages) {
        renderBoxEdgeLines(v.minX - cam.x, v.minY - cam.y, v.minZ - cam.z, v.maxX - cam.x, v.maxY - cam.y, v.maxZ - cam.z, bounds, mLineBuilder);
        // the center column
        double const cx = (v.minX + v.maxX) / 2.0 - cam.x, cz = (v.minZ + v.maxZ) / 2.0 - cam.z;
        mLineBuilder.posColor(cx, v.minY - cam.y, cz, bounds);
        mLineBuilder.posColor(cx, v.maxY - cam.y, cz, bounds);
        for (auto const& poi : v.pois) {
            bool const    claimed = !poi.owners.empty();
            Color4f const color   = poiColor(poi.kind);
            // The lines take the RGB only; unclaimed POIs are darker.
            renderBlockPosEdgeLines(poi.pos, 0.002, claimed ? color : dimmed(color), cam, mLineBuilder);
            // A light fill, so the block stays visible (alpha from the color option)
            renderBlockPosSideQuads(poi.pos, 0.002, withAlpha(color, color.a * (claimed ? 0.16f : 0.06f)), cam, mQuadBuilder);
        }
    }
    uploadBuffers();
}

void OverlayRendererVillages::clear() {
    BaseOverlayRenderer::clear();
    clearVillages();
}

// A plate over each village center.
void OverlayRendererVillages::producePlates(std::vector<TextPlate>& out) {
    if (!isEnabled() || !shouldRender() || !config::Generic::VILLAGE_INFO_TEXT.getBooleanValue()) return;
    std::vector<common::VillageRecord> villages;
    {
        std::lock_guard lock(gMutex);
        villages = gVillages;
    }
    for (auto const& v : villages) {
        int counts[3][2] = {}; // kind -> claimed, total
        for (auto const& poi : v.pois) {
            auto const k = static_cast<int>(poi.kind);
            counts[k][1] += 1;
            if (!poi.owners.empty()) counts[k][0] += 1;
        }
        std::vector<std::string> lines;
        lines.push_back(tr("minihud.village.title") + (v.raid ? " §c" + tr("minihud.village.raid") + "§r" : ""));
        lines.push_back(tr("minihud.village.dwellers", {std::to_string(v.dwellers[0]), std::to_string(v.dwellers[1]), std::to_string(v.dwellers[3])}));
        lines.push_back(tr(
            "minihud.village.pois",
            {std::to_string(counts[0][0]), std::to_string(counts[0][1]), std::to_string(counts[2][0]), std::to_string(counts[2][1]), std::to_string(counts[1][1])}
        ));
        double const cx = (v.minX + v.maxX) / 2.0, cz = (v.minZ + v.maxZ) / 2.0;
        // above the highest POI near the center, else the middle of the bounds
        double y = (v.minY + v.maxY) / 2.0;
        for (auto const& poi : v.pois) {
            if (poi.kind == common::PoiKind::MeetingArea) y = std::max(y, poi.pos.y + 3.0);
        }
        out.push_back({std::move(lines), {cx, y, cz}, config::Generic::VILLAGER_TEXT_SCALE.getDoubleValue() * 0.01, false});
    }
}

// Villager info overlay: lines from the villagers to their claimed POIs.
// Each villager has its own color (villagerLinkColors). Looking at a villager
// or at a claimed POI picks that pair: villagerLinkMode draws all pairs, all
// pairs with the others dimmed, or only the picked pair.
void renderVillagerLinks(DVec3 const& cam, OverlayContext const& ctx, VertexBuilder& quads, VertexBuilder& lines) {
    if (!linksEnabled() || !ctx.level) return;
    bool const jobs       = config::Generic::VILLAGER_JOB_SITE_LINKS.getBooleanValue();
    bool const beds       = config::Generic::VILLAGER_BED_LINKS.getBooleanValue();
    bool const pairColors = config::Generic::VILLAGER_LINK_COLORS.getBooleanValue();
    auto const mode       = static_cast<LinkMode>(config::Generic::VILLAGER_LINK_MODE.getIndex());
    std::vector<common::VillageRecord> villages;
    {
        std::lock_guard lock(gMutex);
        villages = gVillages;
    }

    // what the player looks at
    std::int64_t        targetEntity = 0;
    std::optional<BPos> targetBlock;
    if (auto ci = ll::service::getClientInstance()) {
        HitResult const& hit = ci->getLatestHitResult();
        if (hit.mType == HitResultType::Entity) {
            if (Actor* e = hit.getEntity()) targetEntity = e->getOrCreateUniqueID().rawID;
        } else if (hit.mType == HitResultType::Tile) {
            targetBlock = BPos{hit.mBlock.x, hit.mBlock.y, hit.mBlock.z};
        }
    }
    // the picked villager: the looked-at one, or the owner of the looked-at POI
    std::int64_t picked = 0;
    for (auto const& v : villages) {
        for (auto const& poi : v.pois) {
            for (std::int64_t owner : poi.owners) {
                if (owner == targetEntity || (targetBlock && *targetBlock == poi.pos)) picked = owner;
            }
        }
    }

    float const a = platePartialTicks();
    for (auto const& v : villages) {
        for (auto const& poi : v.pois) {
            if (poi.kind == common::PoiKind::Jobsite ? !jobs : poi.kind == common::PoiKind::Bed ? !beds : true) continue;
            for (std::int64_t owner : poi.owners) {
                bool const isPicked = owner == picked && picked != 0;
                if (mode == LinkMode::TargetOnly && !isPicked) continue;
                Actor* villager = ctx.level->fetchEntity(ActorUniqueID{owner}, false);
                if (!villager) continue;
                Vec3 const   p    = villager->getInterpolatedPosition(a);
                double const lift = villager->getPosition().y - villager->getFeetPos().y;
                double const dx = p.x - ctx.entityPos.x, dz = p.z - ctx.entityPos.z;
                if (!isPicked && dx * dx + dz * dz > 48.0 * 48.0) continue;
                Color4f color = pairColors ? pairColor(owner) : poiColor(poi.kind);
                if (mode == LinkMode::Highlight && picked != 0 && !isPicked) color = dimmed(color);
                double const fx = p.x - cam.x, fy = p.y - lift - cam.y, fz = p.z - cam.z;
                lines.posColor(fx, fy + 1.0, fz, color);
                lines.posColor(poi.pos.x + 0.5 - cam.x, poi.pos.y + 0.5 - cam.y, poi.pos.z + 0.5 - cam.z, color);
                renderBlockPosEdgeLines(poi.pos, 0.004, color, cam, lines);
                if (isPicked) {
                    // the pair: the villager's box and a light fill on the POI
                    AABB const& box = villager->getAABB();
                    double const ox = p.x - villager->getPosition().x, oy = p.y - villager->getPosition().y, oz = p.z - villager->getPosition().z;
                    renderBoxEdgeLines(
                        box.min.x + ox - cam.x, box.min.y + oy - cam.y, box.min.z + oz - cam.z,
                        box.max.x + ox - cam.x, box.max.y + oy - cam.y, box.max.z + oz - cam.z, color, lines
                    );
                    renderBlockPosSideQuads(poi.pos, 0.004, color.withAlpha(0.22f), cam, quads);
                }
            }
        }
    }
}

} // namespace minihud::render
