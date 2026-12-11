// SPDX-License-Identifier: LGPL-3.0-only
// Ports of OverlayRendererBlockGrid, OverlayRendererRegion,
// OverlayRendererSlimeChunks, OverlayRendererSpawnableChunks,
// OverlayRendererRandomTickableChunks, OverlayRendererSpawnableColumnHeights
// and OverlayRendererBeaconRange (maruohon/minihud, LGPL-3.0).
#include "render/Overlays.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_set>

#include "mc/client/player/LocalPlayer.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/actor/BeaconBlockActor.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/level/chunk/LevelChunk.h"
#include "mc/world/level/chunk/LevelChunkBlockActorStorage.h"

#include "config/Configs.h"
#include "config/Values.h"
#include "data/DataStorage.h"
#include "render/ShapeRenderUtils.h"
#include "render/WorldAccess.h"
#include "render/WorldRenderer.h"
#include "util/SlimeChunk.h"

namespace minihud::render {

namespace {

std::int64_t nowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

nlohmann::json vecJson(DVec3 const& v) { return {v.x, v.y, v.z}; }
std::optional<DVec3> vecFromJson(nlohmann::json const& obj, char const* key) {
    auto it = obj.find(key);
    if (it == obj.end() || !it->is_array() || it->size() != 3) return std::nullopt;
    return DVec3{(*it)[0].get<double>(), (*it)[1].get<double>(), (*it)[2].get<double>()};
}

// The simulation distance of the world (chunks), or the configured override.
// Bedrock's ticking chunks (ChunkTickOffsetManager, read from the running
// game): the chunk offsets with dx^2 + dz^2 <= r^2 + 1 (57 chunks at 4).
bool isTickingChunkOffset(int dx, int dz, int r) { return dx * dx + dz * dz <= r * r + 1; }

int simulationDistance() {
    int const configured = config::Generic::RANDOM_TICKS_SIMULATION_DISTANCE.getIntegerValue();
    if (configured > 0) return configured;
    int const world = data::DataStorage::get().simulationDistance();
    return world > 0 ? world : 4;
}

// Renders the outer walls of a set of chunks (renderChunkEdgesIfApplicable).
void renderChunkSetWalls(
    std::unordered_set<std::int64_t> const& chunks,
    double                                  minY,
    double                                  maxY,
    DVec3 const&                            cameraPos,
    Color4f const&                          color,
    VertexBuilder&                          quads,
    VertexBuilder&                          lines
) {
    for (std::int64_t posLong : chunks) {
        ChunkPos const cp = ChunkPos::fromLong(posLong);
        for (Direction side : kHorizontalDirections) {
            ChunkPos const n{cp.x + xOffset(side), cp.z + zOffset(side)};
            if (chunks.contains(n.asLong())) continue;
            double minX, minZ, maxX, maxZ;
            switch (side) {
            case Direction::NORTH:
                minX = cp.x << 4;
                minZ = cp.z << 4;
                maxX = (cp.x << 4) + 16.0;
                maxZ = cp.z << 4;
                break;
            case Direction::SOUTH:
                minX = cp.x << 4;
                minZ = (cp.z << 4) + 16.0;
                maxX = (cp.x << 4) + 16.0;
                maxZ = (cp.z << 4) + 16.0;
                break;
            case Direction::WEST:
                minX = cp.x << 4;
                minZ = cp.z << 4;
                maxX = cp.x << 4;
                maxZ = (cp.z << 4) + 16.0;
                break;
            case Direction::EAST:
                minX = (cp.x << 4) + 16.0;
                minZ = cp.z << 4;
                maxX = (cp.x << 4) + 16.0;
                maxZ = (cp.z << 4) + 16.0;
                break;
            default: continue;
            }
            renderWallWithLines(minX, minY, minZ, maxX, maxY, maxZ, 16, 16, true, cameraPos, color, quads, lines);
        }
    }
}

} // namespace

// ---------------------------------------------------------------- block grid

bool OverlayRendererBlockGrid::shouldRender() const { return minihud::isEnabled(Renderer::BLOCK_GRID); }

bool OverlayRendererBlockGrid::needsUpdate(OverlayContext const& ctx) {
    return mNeedsUpdate || std::abs(ctx.entityPos.x - mLastUpdatePos.x) > 8 || std::abs(ctx.entityPos.y - mLastUpdatePos.y) > 8
        || std::abs(ctx.entityPos.z - mLastUpdatePos.z) > 8;
}

void OverlayRendererBlockGrid::update(DVec3 const& cam, OverlayContext const& ctx) {
    Color4f const color  = config::Colors::BLOCK_GRID_OVERLAY_COLOR.getColor();
    auto const    mode   = config::Generic::BLOCK_GRID_OVERLAY_MODE.getValue<BlockGridMode>();
    int const     radius = config::Generic::BLOCK_GRID_OVERLAY_RADIUS.getIntegerValue();
    BPos const    center = mLastUpdatePos;
    BlockSource&  world  = *ctx.region;

    startBuffers();

    if (mode == BlockGridMode::ALL) {
        double const startX = center.x - radius - cam.x;
        double const startY = center.y - radius - cam.y;
        double const startZ = center.z - radius - cam.z;
        double const endX   = center.x + radius - cam.x;
        double const endY   = center.y + radius - cam.y;
        double const endZ   = center.z + radius - cam.z;
        for (double x = startX; x <= endX; x += 1.0) {
            for (double y = startY; y <= endY; y += 1.0) {
                mLineBuilder.posColor(x, y, startZ, color);
                mLineBuilder.posColor(x, y, endZ, color);
            }
        }
        for (double x = startX; x <= endX; x += 1.0) {
            for (double z = startZ; z <= endZ; z += 1.0) {
                mLineBuilder.posColor(x, startY, z, color);
                mLineBuilder.posColor(x, endY, z, color);
            }
        }
        for (double z = startZ; z <= endZ; z += 1.0) {
            for (double y = startY; y <= endY; y += 1.0) {
                mLineBuilder.posColor(startX, y, z, color);
                mLineBuilder.posColor(endX, y, z, color);
            }
        }
    } else {
        int const startX = center.x - radius, startY = std::max(center.y - radius, ctx.minY);
        int const startZ = center.z - radius;
        int const endX = center.x + radius, endY = std::min(center.y + radius, ctx.maxY - 1);
        int const endZ = center.z + radius;
        for (int x = startX; x <= endX; ++x) {
            for (int z = startZ; z <= endZ; ++z) {
                if (!world::isChunkLoaded(world, x >> 4, z >> 4)) continue;
                if (mode == BlockGridMode::NON_AIR) {
                    int const height = world::heightValue(world, x, z);
                    for (int y = startY; y <= endY; ++y) {
                        if (y > height) break;
                        BPos const p{x, y, z};
                        if (!world::isAir(world, p)) renderBlockPosEdgeLines(p, 0.001, color, cam, mLineBuilder);
                    }
                } else { // ADJACENT
                    for (int y = startY; y <= endY; ++y) {
                        BPos const p{x, y, z};
                        if (!world::isAir(world, p)) continue;
                        bool found = false;
                        for (Direction side : kVerticalDirections) {
                            if (!world::isAir(world, p.offset(side))) {
                                renderBlockPosEdgeLines(p, 0.001, color, cam, mLineBuilder);
                                found = true;
                                break;
                            }
                        }
                        // (MiniHUD checks both groups; a position matching both is drawn twice)
                        for (Direction side : kHorizontalDirections) {
                            if (!world::isAir(world, p.offset(side))) {
                                renderBlockPosEdgeLines(p, 0.001, color, cam, mLineBuilder);
                                break;
                            }
                        }
                        (void)found;
                    }
                }
            }
        }
    }

    uploadBuffers();
}

// ---------------------------------------------------------------- region files

bool OverlayRendererRegion::shouldRender() const { return minihud::isEnabled(Renderer::REGION_FILE); }

bool OverlayRendererRegion::needsUpdate(OverlayContext const& ctx) {
    int const ex = ctx.entityBlockPos.x, ez = ctx.entityBlockPos.z;
    int const lx = mLastUpdatePos.x, lz = mLastUpdatePos.z;
    return mNeedsUpdate || (ex >> 9) != (lx >> 9) || (ez >> 9) != (lz >> 9) || std::abs(lx - ex) > 16 || std::abs(lz - ez) > 16;
}

void OverlayRendererRegion::update(DVec3 const& cam, OverlayContext const& ctx) {
    Color4f const color = config::Colors::REGION_OVERLAY_COLOR.getColor();
    int const     rx    = ctx.entityBlockPos.x & ~0x1FF;
    int const     rz    = ctx.entityBlockPos.z & ~0x1FF;
    BPos const    pos1{rx, ctx.minY, rz};
    BPos const    pos2{rx + 511, ctx.maxY, rz + 511};
    startBuffers();
    renderWallsWithLines(pos1, pos2, cam, ctx.entityPos, ctx.renderDistanceChunks, 16, 16, true, color, mQuadBuilder, mLineBuilder);
    uploadBuffers();
}

// ---------------------------------------------------------------- slime chunks

void OverlayRendererSlimeChunks::onEnabled() {
    if (shouldRender()) {
        // MiniHUD stores the camera height as the overlay top when enabled
        // through the hotkey (see OverlayRendererSlimeChunks.onEnabled()).
        OverlayContext const ctx = currentOverlayContext();
        // slimeChunkTopToPlayer off: the top of the slime spawning range (y 40)
        if (!config::Generic::SLIME_CHUNK_TOP_TO_PLAYER.getBooleanValue()) config::Internal::SLIME_CHUNKS_OVERLAY_TOP_Y.setDoubleValue(40);
        else if (ctx.player) config::Internal::SLIME_CHUNKS_OVERLAY_TOP_Y.setDoubleValue(ctx.entityPos.y);
        setNeedsUpdate();
    }
}

bool OverlayRendererSlimeChunks::renderThrough() const { return config::Generic::SLIME_CHUNK_RENDER_THROUGH.getBooleanValue(); }

bool OverlayRendererSlimeChunks::shouldRender() const {
    // Bedrock slime chunks don't depend on the world seed: always "known".
    return minihud::isEnabled(Renderer::SLIME_CHUNKS);
}

bool OverlayRendererSlimeChunks::needsUpdate(OverlayContext const& ctx) {
    if (mNeedsUpdate) return true;
    if (mTopY != config::Internal::SLIME_CHUNKS_OVERLAY_TOP_Y.getDoubleValue()) return true;
    int const ex = ctx.entityBlockPos.x, ez = ctx.entityBlockPos.z;
    return std::abs(mLastUpdatePos.x - ex) > 16 || std::abs(mLastUpdatePos.z - ez) > 16;
}

void OverlayRendererSlimeChunks::update(DVec3 const& cam, OverlayContext const& ctx) {
    mTopY = config::Internal::SLIME_CHUNKS_OVERLAY_TOP_Y.getDoubleValue();

    int const     centerX    = ctx.entityBlockPos.x >> 4;
    int const     centerZ    = ctx.entityBlockPos.z >> 4;
    Color4f const colorLines = config::Colors::SLIME_CHUNKS_OVERLAY_COLOR.getColor();
    Color4f const colorSides = colorLines.withAlpha(colorLines.a / 6);
    int           r          = config::Generic::SLIME_CHUNK_OVERLAY_RADIUS.getIntegerValue();
    if (r == -1) r = ctx.renderDistanceChunks;
    int const topY = static_cast<int>(std::floor(mTopY));

    startBuffers();
    if (ctx.dimension != 0) { // slimes only spawn in overworld slime chunks
        uploadBuffers();
        return;
    }
    for (int xOff = -r; xOff <= r; xOff++) {
        for (int zOff = -r; zOff <= r; zOff++) {
            int const cx = centerX + xOff;
            int const cz = centerZ + zOff;
            if (isSlimeChunk(cx, cz)) {
                BPos const pos1{cx << 4, ctx.minY, cz << 4};
                BPos const pos2{(cx << 4) + 15, topY, (cz << 4) + 15};
                renderBoxSidesAndEdges(pos1, pos2, colorLines, colorSides, cam, mQuadBuilder, mLineBuilder);
            }
        }
    }
    uploadBuffers();
}

nlohmann::json OverlayRendererSlimeChunks::toJson() const {
    auto obj     = BaseOverlayRenderer::toJson();
    obj["top_y"] = mTopY;
    return obj;
}

void OverlayRendererSlimeChunks::fromJson(nlohmann::json const& obj) {
    BaseOverlayRenderer::fromJson(obj);
    mTopY = obj.value("top_y", 80.0);
}

// ---------------------------------------------------------------- spawnable chunks

std::string OverlayRendererSpawnableChunks::saveId() const {
    return mToggle == Renderer::SPAWNABLE_CHUNKS_FIXED ? "spawnable_chunks_fixed" : "spawnable_chunks_player";
}

void OverlayRendererSpawnableChunks::onEnabled() {
    BaseOverlayRenderer::onEnabled();
    if (mToggle == Renderer::SPAWNABLE_CHUNKS_FIXED && shouldRender()) {
        OverlayContext const ctx = currentOverlayContext();
        if (ctx.player) mNewPos = ctx.entityBlockPos;
    }
}

bool OverlayRendererSpawnableChunks::shouldRender() const { return minihud::isEnabled(mToggle); }

bool OverlayRendererSpawnableChunks::needsUpdate(OverlayContext const& ctx) {
    if (mToggle == Renderer::SPAWNABLE_CHUNKS_FIXED) return mNewPos.has_value() || mNeedsUpdate;
    return mNeedsUpdate || ctx.entityBlockPos.x != mPosCenter.x || ctx.entityBlockPos.z != mPosCenter.z;
}

void OverlayRendererSpawnableChunks::update(DVec3 const& cam, OverlayContext const& ctx) {
    if (mToggle == Renderer::SPAWNABLE_CHUNKS_FIXED) {
        if (mNewPos) {
            mPosCenter = *mNewPos;
            mNewPos.reset();
        }
    } else {
        mPosCenter = ctx.entityBlockPos;
    }

    Color4f const color = mToggle == Renderer::SPAWNABLE_CHUNKS_FIXED ? config::Colors::SPAWNABLE_CHUNKS_FIXED.getColor()
                                                                      : config::Colors::SPAWNABLE_CHUNKS_PLAYER.getColor();

    // Java: the 15 x 15 chunks around the player. Bedrock 26.60
    // Spawner::isSpawnPositionOk (checked by disassembly): the nearest player
    // must be within the max spawn distance (128 by default). At simulation
    // distance 4 that is capped at 44 blocks; at 5 or more the full distance
    // applies, but only in a ticking chunk whose 3 x 3 neighbours all tick.
    int const        sim         = simulationDistance();
    double const     spawnRadius = sim <= 4 ? 44.0 : 128.0;
    int const        pcx         = mPosCenter.x >> 4;
    int const        pcz         = mPosCenter.z >> 4;
    double const     px          = mPosCenter.x + 0.5;
    double const     pz          = mPosCenter.z + 0.5;
    auto ticking = [&](int cx, int cz) { return isTickingChunkOffset(cx - pcx, cz - pcz, sim); };
    int const r = std::min(sim, 9) + 1;
    std::unordered_set<std::int64_t> chunks;
    for (int cx = pcx - r; cx <= pcx + r; ++cx) {
        for (int cz = pcz - r; cz <= pcz + r; ++cz) {
            if (!ticking(cx, cz)) continue;
            if (sim > 4) {
                bool all = true;
                for (int ox = -1; ox <= 1 && all; ++ox)
                    for (int oz = -1; oz <= 1 && all; ++oz) all = ticking(cx + ox, cz + oz);
                if (!all) continue;
            }
            double const nx = std::clamp(px, static_cast<double>(cx << 4), static_cast<double>((cx << 4) + 16));
            double const nz = std::clamp(pz, static_cast<double>(cz << 4), static_cast<double>((cz << 4) + 16));
            if ((nx - px) * (nx - px) + (nz - pz) * (nz - pz) <= spawnRadius * spawnRadius) chunks.insert(ChunkPos{cx, cz}.asLong());
        }
    }
    double const topY = mTopY.value_or(static_cast<double>(ctx.maxY));
    startBuffers();
    renderChunkSetWalls(chunks, ctx.minY, topY, cam, color, mQuadBuilder, mLineBuilder);
    uploadBuffers();
}

nlohmann::json OverlayRendererSpawnableChunks::toJson() const {
    auto obj   = BaseOverlayRenderer::toJson();
    obj["pos"] = {mPosCenter.x, mPosCenter.y, mPosCenter.z};
    if (mTopY) obj["top_y"] = *mTopY;
    return obj;
}

void OverlayRendererSpawnableChunks::fromJson(nlohmann::json const& obj) {
    BaseOverlayRenderer::fromJson(obj);
    if (obj.contains("top_y") && obj["top_y"].is_number()) mTopY = obj["top_y"].get<double>();
    if (auto p = vecFromJson(obj, "pos"); p && mToggle == Renderer::SPAWNABLE_CHUNKS_FIXED) {
        mNewPos = BPos{static_cast<int>(p->x), static_cast<int>(p->y), static_cast<int>(p->z)};
    }
}

// ---------------------------------------------------------------- random ticks

std::string OverlayRendererRandomTickableChunks::saveId() const {
    return mToggle == Renderer::RANDOM_TICKS_FIXED ? "random_tickable_chunks" : "";
}

void OverlayRendererRandomTickableChunks::onEnabled() {
    BaseOverlayRenderer::onEnabled();
    if (mToggle == Renderer::RANDOM_TICKS_FIXED && shouldRender()) {
        OverlayContext const ctx = currentOverlayContext();
        if (ctx.player) mNewPos = ctx.entityPos;
    }
}

bool OverlayRendererRandomTickableChunks::shouldRender() const { return minihud::isEnabled(mToggle); }

bool OverlayRendererRandomTickableChunks::needsUpdate(OverlayContext const& ctx) {
    if (mToggle == Renderer::RANDOM_TICKS_FIXED) return mNewPos.has_value() || mNeedsUpdate;
    // Player-following renderer
    return mNeedsUpdate || ctx.entityPos.x != mPos.x || ctx.entityPos.z != mPos.z;
}

void OverlayRendererRandomTickableChunks::update(DVec3 const& cam, OverlayContext const& ctx) {
    if (mToggle == Renderer::RANDOM_TICKS_PLAYER) {
        mPos = ctx.entityPos;
    } else if (mNewPos) {
        mPos = *mNewPos;
        mNewPos.reset();
    }
    Color4f const color = mToggle == Renderer::RANDOM_TICKS_PLAYER ? config::Colors::RANDOM_TICKS_PLAYER_OVERLAY_COLOR.getColor()
                                                                   : config::Colors::RANDOM_TICKS_FIXED_OVERLAY_COLOR.getColor();

    // Java: chunk centers within 128 blocks. Bedrock random ticks the
    // ticking chunks around the player's chunk (dx^2 + dz^2 <= r^2 + 1).
    int const r            = simulationDistance();
    int const centerChunkX = static_cast<int>(std::floor(mPos.x)) >> 4;
    int const centerChunkZ = static_cast<int>(std::floor(mPos.z)) >> 4;
    std::unordered_set<std::int64_t> chunks;
    for (int cz = centerChunkZ - r; cz <= centerChunkZ + r; ++cz) {
        for (int cx = centerChunkX - r; cx <= centerChunkX + r; ++cx) {
            if (isTickingChunkOffset(cx - centerChunkX, cz - centerChunkZ, r)) chunks.insert(ChunkPos{cx, cz}.asLong());
        }
    }
    startBuffers();
    renderChunkSetWalls(chunks, ctx.minY, ctx.maxY, cam, color, mQuadBuilder, mLineBuilder);
    uploadBuffers();
}

nlohmann::json OverlayRendererRandomTickableChunks::toJson() const {
    auto obj   = BaseOverlayRenderer::toJson();
    obj["pos"] = vecJson(mPos);
    return obj;
}

void OverlayRendererRandomTickableChunks::fromJson(nlohmann::json const& obj) {
    BaseOverlayRenderer::fromJson(obj);
    if (auto p = vecFromJson(obj, "pos"); p && mToggle == Renderer::RANDOM_TICKS_FIXED) mNewPos = *p;
}

void OverlayRendererRandomTickableChunks::renderChunkEdge(ChunkPos const&, Direction, DVec3 const&, Color4f const&, OverlayContext const&) {}

// ---------------------------------------------------------------- spawnable column heights

bool OverlayRendererSpawnableColumnHeights::shouldRender() const { return minihud::isEnabled(Renderer::SPAWNABLE_COLUMN_HEIGHTS); }

void OverlayRendererSpawnableColumnHeights::markChunkChanged(int cx, int cz) {
    if (minihud::isEnabled(Renderer::SPAWNABLE_COLUMN_HEIGHTS)) mChangedChunks.insert(ChunkPos{cx, cz}.asLong());
}

bool OverlayRendererSpawnableColumnHeights::needsUpdate(OverlayContext const& ctx) {
    if (mNeedsUpdate) return true;
    int const ex = ctx.entityBlockPos.x, ez = ctx.entityBlockPos.z;
    if (std::abs(mLastUpdatePos.x - ex) > 8 || std::abs(mLastUpdatePos.z - ez) > 8) return true;

    std::int64_t const currentTime = nowNs();
    if (currentTime - mLastCheckTime > 1'000'000'000LL) { // 1 second minimum check interval
        mLastCheckTime            = currentTime;
        int const entityCX        = ex >> 4;
        int const entityCZ        = ez >> 4;
        int const chunkRadius     = config::Generic::SPAWNABLE_COLUMNS_OVERLAY_RADIUS.getIntegerValue() >> 4;
        for (std::int64_t cpLong : mChangedChunks) {
            ChunkPos const cp = ChunkPos::fromLong(cpLong);
            if (std::abs(entityCX - cp.x) <= chunkRadius || std::abs(entityCZ - cp.z) <= chunkRadius) return true;
        }
    }
    return false;
}

void OverlayRendererSpawnableColumnHeights::update(DVec3 const& cam, OverlayContext const& ctx) {
    Color4f const color  = config::Colors::SPAWNABLE_COLUMNS_OVERLAY_COLOR.getColor();
    int const     radius = std::clamp(config::Generic::SPAWNABLE_COLUMNS_OVERLAY_RADIUS.getIntegerValue(), 0, 128);
    int const     xStart = static_cast<int>(ctx.entityPos.x) - radius;
    int const     zStart = static_cast<int>(ctx.entityPos.z) - radius;
    int const     xEnd   = xStart + radius * 2;
    int const     zEnd   = zStart + radius * 2;
    BlockSource&  world  = *ctx.region;

    startBuffers();
    for (int x = xStart; x <= xEnd; ++x) {
        double const minX = x + 0.25 - cam.x;
        double const maxX = minX + 0.5;
        for (int z = zStart; z <= zEnd; ++z) {
            if (!world::isChunkLoaded(world, x >> 4, z >> 4)) continue;
            // The highest position the mob spawner picks spawn attempts from:
            // the top of the 16 high section that holds the height map top.
            int const top    = world::heightValue(world, x, z);
            int const height = static_cast<int>(roundUp(static_cast<double>(top - ctx.minY + 1), 16.0)) + ctx.minY;
            double const minY = height - cam.y;
            double const maxY = minY + 0.09375;
            double const minZ = z + 0.25 - cam.z;
            double const maxZ = minZ + 0.5;
            renderBoxHorizontalSideQuads(minX, minY, minZ, maxX, maxY, maxZ, color, mQuadBuilder);
            renderBoxTopQuad(minX, minZ, maxX, maxY, maxZ, color, mQuadBuilder);
            renderBoxEdgeLines(minX, minY, minZ, maxX, maxY, maxZ, color, mLineBuilder);
        }
    }
    uploadBuffers();
    mLastCheckTime = nowNs();
    mChangedChunks.clear();
}

// ---------------------------------------------------------------- beacon range

bool OverlayRendererBeaconRange::shouldRender() const { return minihud::isEnabled(Renderer::BEACON_RANGE); }

void OverlayRendererBeaconRange::clear() {
    mBeaconChunks.clear();
    mBeaconPositions.clear();
    setNeedsUpdate();
}

void OverlayRendererBeaconRange::checkNeedsUpdate(BPos const& pos, bool isBeacon) {
    if (minihud::isEnabled(Renderer::BEACON_RANGE) && (isBeacon || mBeaconPositions.contains(pos))) setNeedsUpdate();
}

void OverlayRendererBeaconRange::checkNeedsUpdate(ChunkPos const& cp) {
    if (minihud::isEnabled(Renderer::BEACON_RANGE) && mBeaconChunks.contains(cp)) setNeedsUpdate();
}

bool OverlayRendererBeaconRange::needsUpdate(OverlayContext const&) {
    // The beacon level is only known by the client after the block entity
    // data arrives, so optionally refresh once per second (beaconRangeAutoUpdate).
    if (config::Generic::BEACON_RANGE_AUTO_UPDATE.getBooleanValue()) {
        std::int64_t const now = nowNs();
        if (now - mLastAutoUpdate > 1'000'000'000LL) {
            mLastAutoUpdate = now;
            return true;
        }
    }
    return mNeedsUpdate;
}

Color4f OverlayRendererBeaconRange::getColorForLevel(int level) {
    switch (level) {
    case 1: return config::Colors::BEACON_RANGE_LVL1_OVERLAY_COLOR.getColor();
    case 2: return config::Colors::BEACON_RANGE_LVL2_OVERLAY_COLOR.getColor();
    case 3: return config::Colors::BEACON_RANGE_LVL3_OVERLAY_COLOR.getColor();
    default: return config::Colors::BEACON_RANGE_LVL4_OVERLAY_COLOR.getColor();
    }
}

namespace {

int beaconMaxHeight(BlockSource& world, BPos const& pos, int range) {
    int maxY = pos.y;
    for (int z = pos.z - range; z <= pos.z + range; ++z) {
        for (int x = pos.x - range; x <= pos.x + range; ++x) {
            if (!world::isChunkLoaded(world, x >> 4, z >> 4)) continue;
            maxY = std::max(maxY, world::heightValue(world, x, z));
        }
    }
    return maxY + 4;
}

// Bedrock 26.60 BeaconBlockActor::tick (checked by disassembly): the range
// is {20, 30, 40, 50}[level - 1] + 1, and a player gets the effect when its
// position (the eyes, 1.62 above the feet) is strictly inside
// bx - R < x < bx + R, bz - R < z < bz + R and y > by - R. The box is centred
// on the block's corner, not its middle, and has no upper limit (Java:
// level * 10 + 10 around the whole block). The box drawn here is where the
// feet can be; the top is only a visual cap above the highest block.
int bedrockBeaconRange(int level) { return level * 10 + 11; }

void renderBeaconBox(BlockSource& world, BPos const& pos, DVec3 const& cam, int level, Color4f const& color, VertexBuilder& quads, VertexBuilder& lines) {
    int const    range = bedrockBeaconRange(level);
    double const minX  = pos.x - range - cam.x;
    double const minY  = pos.y - range - 1.62 - cam.y;
    double const minZ  = pos.z - range - cam.z;
    double const maxX  = pos.x + range - cam.x;
    double const maxY  = beaconMaxHeight(world, pos, range) - cam.y;
    double const maxZ  = pos.z + range - cam.z;
    renderBoxSideQuads(minX, minY, minZ, maxX, maxY, maxZ, color, quads);
    renderBoxEdgeLines(minX, minY, minZ, maxX, maxY, maxZ, color.withAlpha(1.f), lines);
}

} // namespace

void OverlayRendererBeaconRange::update(DVec3 const& cam, OverlayContext const& ctx) {
    mBeaconChunks.clear();
    mBeaconPositions.clear();
    startBuffers();

    // world.loadedTileEntityList: the block entities of the loaded client chunks.
    BlockSource& world = *ctx.region;
    int const    r     = ctx.renderDistanceChunks;
    int const    pcx   = ctx.entityBlockPos.x >> 4;
    int const    pcz   = ctx.entityBlockPos.z >> 4;
    for (int cx = pcx - r; cx <= pcx + r; ++cx) {
        for (int cz = pcz - r; cz <= pcz + r; ++cz) {
            LevelChunk* chunk = world.getChunk(cx, cz);
            if (!chunk) continue;
            for (auto const& [cpos, actor] : *chunk->mBlockEntities->mMap) {
                if (!actor || actor->getType() != BlockActorType::Beacon) continue;
                auto&     beacon = static_cast<BeaconBlockActor&>(*actor);
                int const level  = beacon.mNumLevels;
                // MiniHUD 1.21 beaconRangeOverlayCheckPrimaryEffect: only beacons
                // with a selected primary effect (synced in the block entity data)
                if (config::Generic::BEACON_RANGE_CHECK_PRIMARY_EFFECT.getBooleanValue() && beacon.mPrimaryEffectId <= 0) continue;
                if (level < 1 || level > 4) continue;
                BlockPos const& bp = actor->getPosition();
                BPos const      pos{bp.x, bp.y, bp.z};
                renderBeaconBox(world, pos, cam, level, getColorForLevel(level), mQuadBuilder, mLineBuilder);
                mBeaconPositions.insert(pos);
                mBeaconChunks.insert(ChunkPos{pos.x >> 4, pos.z >> 4});
            }
        }
    }
    uploadBuffers();
}

void OverlayRendererBeaconRange::renderHeldBeaconPreview(DVec3 const& cam, OverlayContext const& ctx, VertexBuilder& quads, VertexBuilder& lines) {
    if (!minihud::isEnabled(Renderer::BEACON_RANGE) || !ctx.player) return;
    auto isBeacon = [](ItemStack const& s) { return !s.isNull() && s.getTypeName() == "minecraft:beacon"; };
    if (!isBeacon(ctx.player->getSelectedItem()) && !isBeacon(ctx.player->getOffhandSlot())) return;

    double const x = std::floor(ctx.entityPos.x) - cam.x;
    double const y = std::floor(ctx.entityPos.y) - cam.y;
    double const z = std::floor(ctx.entityPos.z) - cam.z;
    // Use the slot number as the level if sneaking
    int const    level = ctx.sneaking ? std::min(4, ctx.player->getSelectedItemSlot() + 1) : 4;
    double const range = bedrockBeaconRange(level);
    Color4f const color = getColorForLevel(level);
    renderBoxSideQuads(x - range, y - range - 1.62, z - range, x + range, y + 4, z + range, color.withAlpha(0.3f), quads);
    renderBoxEdgeLines(x - range, y - range - 1.62, z - range, x + range, y + 4, z + range, color.withAlpha(1.f), lines);
}

} // namespace minihud::render
