// SPDX-License-Identifier: LGPL-3.0-only
#include "data/PositionData.h"

#include <algorithm>

#include "ll/api/memory/Hook.h"

#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/level/chunk/LevelChunk.h"
#include "mc/world/level/chunk/LevelChunkBlockActorStorage.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/level/levelgen/feature/MonsterRoomFeature.h"

#include "config/Configs.h"
#include "config/Toggles.h"
#include "data/DataStorage.h"
#include "render/WorldAccess.h"
#include "util/Log.h"

namespace minihud::data {

namespace {

bool gHooked = false;

} // namespace

// The dungeon feature places its spawner at the room center.
LL_TYPE_INSTANCE_HOOK(
    MiniHudMonsterRoomHook,
    ll::memory::HookPriority::Normal,
    MonsterRoomFeature,
    &MonsterRoomFeature::$place,
    bool,
    ::BlockSource&    region,
    ::BlockPos const& pos,
    ::Random&         random
) {
    bool const placed = origin(region, pos, random);
    if (placed) PositionData::get().addGeneratedSpawner(static_cast<int>(region.getDimensionId()), {pos.x, pos.y, pos.z});
    return placed;
}

PositionData& PositionData::get() {
    static PositionData instance;
    return instance;
}

bool PositionData::install() {
    if (!gHooked) gHooked = MiniHudMonsterRoomHook::hook() == 0;
    static bool registered = false;
    if (!registered) {
        registered = true;
        DataStorage::get().registerSection(
        "positions",
        [this] { return toJson(); },
        [this](nlohmann::json const& obj) { fromJson(obj); },
        [this] { clear(); }
        );
    }
    return gHooked;
}

void PositionData::uninstall() {
    if (gHooked) MiniHudMonsterRoomHook::unhook();
    gHooked = false;
}

void PositionData::addGeneratedSpawner(int dimension, BPos const& pos) {
    {
        std::lock_guard lock(mGenMutex);
        if (!mGeneratedSpawners[dimension].insert(pos).second) return;
    }
    // Runs on the server thread; the config values are only read here.
    if (config::Generic::SPAWNER_POSITION_PRINT.getBooleanValue() && minihud::isEnabled(Renderer::SPAWNER_POSITIONS)) {
        log::info("Spawner generated at x: {}, y: {}, z: {} (dimension {})", pos.x, pos.y, pos.z, dimension);
    }
    ++mSpawnerRevision;
    DataStorage::get().markWorldDataDirty();
}

void PositionData::clear() {
    {
        std::lock_guard lock(mGenMutex);
        mGeneratedSpawners.clear();
    }
    mScannedSpawners.clear();
    mScannedWaterFalls.clear();
    mScannedChunks.clear();
    ++mSpawnerRevision;
    ++mWaterFallRevision;
}

void PositionData::onBlockChanged(int chunkX, int chunkZ) {
    // Springs can sit on a chunk border: rescan the neighbors as well.
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dz = -1; dz <= 1; ++dz) mScannedChunks.erase(ChunkPos{chunkX + dx, chunkZ + dz}.asLong());
    }
}

void PositionData::onClientTick(BlockSource& region, int dimension, BPos const& center, int chunkRange) {
    if (dimension != mDimension) {
        mDimension = dimension;
        mScannedSpawners.clear();
        mScannedWaterFalls.clear();
        mScannedChunks.clear();
        ++mSpawnerRevision;
        ++mWaterFallRevision;
    }

    // Forget chunks far away (they may change while unloaded)
    int const pcx = center.x >> 4, pcz = center.z >> 4;
    int const forget = chunkRange + 4;
    std::erase_if(mScannedChunks, [&](std::int64_t l) {
        ChunkPos const c = ChunkPos::fromLong(l);
        return std::abs(c.x - pcx) > forget || std::abs(c.z - pcz) > forget;
    });

    // Scan the nearest unscanned loaded chunk
    for (int r = 0; r <= chunkRange; ++r) {
        for (int cx = pcx - r; cx <= pcx + r; ++cx) {
            for (int cz = pcz - r; cz <= pcz + r; ++cz) {
                if (std::max(std::abs(cx - pcx), std::abs(cz - pcz)) != r) continue;
                std::int64_t const key = ChunkPos{cx, cz}.asLong();
                if (mScannedChunks.contains(key) || !world::isChunkLoaded(region, cx, cz)) continue;
                scanChunk(region, cx, cz);
                mScannedChunks.insert(key);
                return;
            }
        }
    }
}

void PositionData::scanChunk(BlockSource& region, int cx, int cz) {
    std::int64_t const key = ChunkPos{cx, cz}.asLong();

    // Spawner block entities
    std::vector<BPos> spawners;
    if (LevelChunk* chunk = region.getChunk(cx, cz)) {
        for (auto const& [cpos, actor] : *chunk->mBlockEntities->mMap) {
            if (!actor || actor->getType() != BlockActorType::MobSpawner) continue;
            BlockPos const& bp = actor->getPosition();
            spawners.push_back({bp.x, bp.y, bp.z});
        }
    }
    auto& oldSpawners = mScannedSpawners[key];
    if (oldSpawners != spawners) {
        oldSpawners = std::move(spawners);
        ++mSpawnerRevision;
    }
    if (mScannedSpawners[key].empty()) mScannedSpawners.erase(key);

    // Springs
    auto const& range = region.getDimension().mHeightRange;
    int const   minY  = range->mMin + 1;
    std::vector<BPos> falls;
    for (int x = cx << 4; x < (cx << 4) + 16; ++x) {
        for (int z = cz << 4; z < (cz << 4) + 16; ++z) {
            int const top = world::heightValue(region, x, z);
            for (int y = minY; y < top; ++y) {
                BPos const pos{x, y, z};
                auto const water = world::waterDepth(region, pos);
                auto const lava  = water ? std::nullopt : world::lavaDepth(region, pos);
                if (!(water && *water == 0) && !(lava && *lava == 0)) continue;
                if (!world::isSpringBorder(region, pos.offset(Direction::UP))
                    || !world::isSpringBorder(region, pos.offset(Direction::DOWN))) {
                    continue;
                }
                int borders = 0;
                for (Direction d : kHorizontalDirections) {
                    if (world::isSpringBorder(region, pos.offset(d))) ++borders;
                }
                if (borders == 3) falls.push_back(pos);
            }
        }
    }
    auto& oldFalls = mScannedWaterFalls[key];
    if (oldFalls != falls) {
        oldFalls = std::move(falls);
        ++mWaterFallRevision;
    }
    if (mScannedWaterFalls[key].empty()) mScannedWaterFalls.erase(key);
}

PositionData::ChunkMap PositionData::spawnerPositions() {
    ChunkMap out = mScannedSpawners;
    std::lock_guard lock(mGenMutex);
    if (auto it = mGeneratedSpawners.find(mDimension); it != mGeneratedSpawners.end()) {
        for (BPos const& p : it->second) {
            auto& list = out[ChunkPos{p.x >> 4, p.z >> 4}.asLong()];
            if (std::find(list.begin(), list.end(), p) == list.end()) list.push_back(p);
        }
    }
    return out;
}

PositionData::ChunkMap PositionData::waterFallPositions() { return mScannedWaterFalls; }

nlohmann::json PositionData::toJson() {
    nlohmann::json obj = nlohmann::json::object();
    std::lock_guard lock(mGenMutex);
    for (auto const& [dim, set] : mGeneratedSpawners) {
        nlohmann::json arr = nlohmann::json::array();
        for (BPos const& p : set) arr.push_back({p.x, p.y, p.z});
        obj["spawners_dim" + std::to_string(dim)] = std::move(arr);
    }
    return obj;
}

void PositionData::fromJson(nlohmann::json const& obj) {
    if (!obj.is_object()) return;
    std::lock_guard lock(mGenMutex);
    for (auto const& [key, arr] : obj.items()) {
        if (!key.starts_with("spawners_dim") || !arr.is_array()) continue;
        int const dim = std::atoi(key.c_str() + 12);
        for (auto const& p : arr) {
            if (p.is_array() && p.size() == 3) mGeneratedSpawners[dim].insert({p[0].get<int>(), p[1].get<int>(), p[2].get<int>()});
        }
    }
    ++mSpawnerRevision;
}

} // namespace minihud::data
