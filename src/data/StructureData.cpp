// SPDX-License-Identifier: LGPL-3.0-only
#include "data/StructureData.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <memory>
#include <shared_mutex>
#include <tuple>

#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/thread/ServerThreadExecutor.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ChunkPos.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/chunk/ChunkSource.h"
#include "mc/world/level/chunk/LevelChunk.h"
#include "mc/world/level/dimension/Dimension.h"

#include "net/ServerLink.h"


namespace minihud::data {

namespace {

std::int64_t millis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::vector<StructureEntry> toEntries(std::vector<common::StructureRecord> const& list) {
    std::vector<StructureEntry> out;
    out.reserve(list.size());
    for (auto const& r : list) out.push_back({structureFromId(r.id), r.id, r.box, r.components});
    return out;
}

} // namespace

StructureData& StructureData::get() {
    static StructureData instance;
    return instance;
}

void StructureData::clear() {
    std::lock_guard lock(mMutex);
    ++mGeneration;
    mStructures.clear();
    mSpawnAreas.clear();
    ++mRevision;
}

std::vector<StructureEntry> StructureData::structures() {
    std::lock_guard lock(mMutex);
    return mStructures;
}

std::vector<BPos> StructureData::spawnAreas() {
    std::lock_guard lock(mMutex);
    return mSpawnAreas;
}

void StructureData::setResult(std::vector<StructureEntry> list, std::vector<BPos> spawnAreas, std::uint64_t generation) {
    std::lock_guard lock(mMutex);
    mPending = false;
    if (generation != mGeneration) return;
    auto sameAs = [&] {
        if (list.size() != mStructures.size()) return false;
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (list[i].id != mStructures[i].id || !(list[i].box == mStructures[i].box)
                || list[i].components != mStructures[i].components) {
                return false;
            }
        }
        return true;
    };
    if (sameAs() && spawnAreas == mSpawnAreas) return;
    mStructures = std::move(list);
    mSpawnAreas = std::move(spawnAreas);
    ++mRevision;
}

void StructureData::requestUpdate(int dimension, BPos const& center, int chunkRange) {
    std::int64_t const now = millis();
    std::uint64_t      generation;
    {
        std::lock_guard lock(mMutex);
        if (mPending || now - mLastRequest < 1000) return;
        mLastRequest = now;
        generation   = mGeneration;
    }
    int const pcx = center.x >> 4, pcz = center.z >> 4;

    if (ll::service::getServerInstance()) {
        {
            std::lock_guard lock(mMutex);
            mPending = true;
        }
        ll::thread::ServerThreadExecutor::getDefault().execute([this, dimension, pcx, pcz, chunkRange, generation] {
            common::StructureSet set;
            if (auto level = ll::service::getLevel()) {
                if (auto dim = level->getDimension(dimension).lock()) set = common::collectStructures(*dim, pcx, pcz, chunkRange);
            }
            setResult(toEntries(set.structures), std::move(set.spawnAreas), generation);
        });
        return;
    }

    // Dedicated server with the MiniHUD server mod: its structure data.
    if (net::ServerLink::available()) {
        net::ServerLink::requestStructures(dimension, pcx, pcz, chunkRange, generation);
        return;
    }

    // Remote server: the client's chunks.
    auto ci = ll::service::getClientInstance();
    if (!ci || !ci->getLocalPlayer()) return;
    BlockSource& region = ci->getLocalPlayer()->getDimensionBlockSource();
    common::StructureCollector collector;
    for (int cx = pcx - chunkRange; cx <= pcx + chunkRange; ++cx) {
        for (int cz = pcz - chunkRange; cz <= pcz + chunkRange; ++cz) {
            if (LevelChunk* chunk = region.getChunk(cx, cz)) collector.addChunk(*chunk);
        }
    }
    auto set = collector.take();
    setResult(toEntries(set.structures), std::move(set.spawnAreas), generation);
}

void StructureData::receive(std::vector<common::StructureRecord> const& list, std::vector<BPos> spawnAreas, std::uint64_t generation) {
    setResult(toEntries(list), std::move(spawnAreas), generation);
}

} // namespace minihud::data
