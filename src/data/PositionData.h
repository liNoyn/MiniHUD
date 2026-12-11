// SPDX-License-Identifier: LGPL-3.0-only
// The position lists behind MiniHUD's spawner and water fall overlays
// (DataStorage's spawner / water fall position collections, filled by
// MiniHUD from the integrated server's world generation).
//
// Bedrock port:
//  - Dungeon spawners: MonsterRoomFeature::place() is hooked on the
//    integrated server (single player / LAN host). Like MiniHUD, these are
//    only known for chunks generated while the hook was active, and are
//    saved per world. Spawner block entities of loaded client chunks are
//    added as well, so spawners also show up on remote servers.
//  - Water falls: the spring feature can't be hooked on 26.60, so loaded
//    client chunks are scanned (one chunk per tick) for generated springs:
//    a liquid source block enclosed by stone-like blocks on five sides.
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>

#include "util/Geometry.h"

class BlockSource;

namespace minihud::data {

class PositionData {
public:
    static PositionData& get();

    bool install();
    void uninstall();

    // Generated dungeon spawners (server thread).
    void addGeneratedSpawner(int dimension, BPos const& pos);

    // Client tick: scans one chunk for springs / spawners.
    void onClientTick(BlockSource& region, int dimension, BPos const& center, int chunkRange);
    // Block change in the client world: rescan the chunk.
    void onBlockChanged(int chunkX, int chunkZ);
    void clear();

    // chunk long -> positions in that chunk (current dimension)
    using ChunkMap = std::unordered_map<std::int64_t, std::vector<BPos>>;
    [[nodiscard]] ChunkMap spawnerPositions();
    [[nodiscard]] ChunkMap waterFallPositions();

    // Incremented whenever a list changes (the overlays' isDirty()).
    [[nodiscard]] std::uint64_t spawnerRevision() const { return mSpawnerRevision; }
    [[nodiscard]] std::uint64_t waterFallRevision() const { return mWaterFallRevision; }

    [[nodiscard]] nlohmann::json toJson();
    void                         fromJson(nlohmann::json const& obj);

private:
    void scanChunk(BlockSource& region, int cx, int cz);

    std::mutex                                       mGenMutex;
    std::unordered_map<int, std::set<BPos>>          mGeneratedSpawners; // dimension -> positions
    int                                              mDimension = 0;
    ChunkMap                                         mScannedSpawners;
    ChunkMap                                         mScannedWaterFalls;
    std::unordered_set<std::int64_t>                 mScannedChunks;
    std::atomic<std::uint64_t>                       mSpawnerRevision{0}; // bumped from the server thread too
    std::uint64_t                                    mWaterFallRevision = 0;
};

} // namespace minihud::data
