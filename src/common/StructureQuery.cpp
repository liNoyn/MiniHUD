// SPDX-License-Identifier: LGPL-3.0-only
// The structures behind the structure bounding box overlay (see
// common/ServerData.h). On Bedrock 26.60 every chunk carries the structures
// that touch it in its volume data registry (the "ChunkBoundingBox" /
// "StructureType" / "StructureKey" components); the older structures are
// cached as structure starts by the world generator (server only). The
// hardcoded spawn areas come from the same volume data
// (LevelChunkVolumeData::structureSpawnPos()).
#include "common/ServerData.h"

#include <algorithm>
#include <map>
#include <memory>
#include <shared_mutex>
#include <tuple>

#include "ll/api/service/Bedrock.h"

#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ChunkPos.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/chunk/ChunkSource.h"
#include "mc/world/level/chunk/LevelChunk.h"
#include "mc/world/level/chunk/LevelChunkDataRegistry.h"
#include "mc/world/level/levelgen/v2/StructureSpawnOverride.h"
#include "mc/world/level/chunk/LevelChunkVolumeData.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/level/levelgen/WorldGenerator.h"
#include "mc/world/level/levelgen/structure/StructureFeature.h"
#include "mc/world/level/levelgen/structure/StructureFeatureRegistry.h"
#include "mc/world/level/levelgen/structure/StructurePiece.h"
#include "mc/world/level/levelgen/structure/StructureStart.h"

namespace minihud::common {

namespace {

StructureBox toBox(BoundingBox const& b) {
    return {std::min(b.min.x, b.max.x), std::min(b.min.y, b.max.y), std::min(b.min.z, b.max.z),
            std::max(b.min.x, b.max.x), std::max(b.min.y, b.max.y), std::max(b.min.z, b.max.z)};
}

StructureBox unite(StructureBox const& a, StructureBox const& b) {
    return {std::min(a.minX, b.minX), std::min(a.minY, b.minY), std::min(a.minZ, b.minZ),
            std::max(a.maxX, b.maxX), std::max(a.maxY, b.maxY), std::max(a.maxZ, b.maxZ)};
}

bool intersects(StructureBox const& a, StructureBox const& b) {
    return a.maxX >= b.minX && a.minX <= b.maxX && a.maxY >= b.minY && a.minY <= b.maxY && a.maxZ >= b.minZ && a.minZ <= b.maxZ;
}

} // namespace

// The same structure is seen from every chunk it touches, so entries are
// merged by (id, enclosing box) and pieces by box.
void StructureCollector::addChunk(LevelChunk& chunk) {
    auto& reg  = *chunk.mLevelChunkVolumeData->mDataRegistry;
    auto& data = *reg.mData;
    auto& types = std::get<0>(data);
    auto& boxes = std::get<1>(data);
    auto& keys  = std::get<2>(data);
    auto& fulls = std::get<3>(data);

    for (BlockPos const& p : chunk.mLevelChunkVolumeData->structureSpawnPos()) {
        BPos const pos{p.x, p.y, p.z};
        if (std::find(mSet.spawnAreas.begin(), mSet.spawnAreas.end(), pos) == mSet.spawnAreas.end()) mSet.spawnAreas.push_back(pos);
    }

    // structure root entity -> type id, full box
    struct Root {
        std::string                 id;
        std::optional<StructureBox> full;
        std::vector<StructureBox>   pieces;
    };
    std::map<std::uint32_t, Root> roots;
    auto rootOf = [&](br::ChunkEntity e) -> br::ChunkEntity {
        if (keys.contains(e)) return keys.get(e).id;
        return e;
    };
    auto entityId = [](br::ChunkEntity e) { return static_cast<std::uint32_t>(entt::to_integral(e)); };

    for (auto [e, cbb] : boxes.each()) {
        br::ChunkEntity const root = rootOf(e);
        Root&                 r    = roots[entityId(root)];
        StructureBox const    box  = toBox(*cbb.box);
        if (fulls.contains(e)) {
            r.full = box;
        } else {
            r.pieces.push_back(box);
        }
        if (r.id.empty()) {
            if (types.contains(e)) r.id = *types.get(e).type;
            else if (types.contains(root)) r.id = *types.get(root).type;
        }
    }
    for (auto& [_, r] : roots) {
        if (!r.full && r.pieces.empty()) continue;
        StructureBox full = r.full.value_or(r.pieces.front());
        if (!r.full) {
            for (auto const& p : r.pieces) full = unite(full, p);
        }
        merge(r.id, full, r.pieces);
    }
}

// The structure starts of the older (non-jigsaw) structures: ocean
// ruins, shipwrecks, mineshafts, fortresses, temples, ... They are cached
// by the world generator's structure features (server only), like the
// StructureStarts MiniHUD reads from the integrated server.
void StructureCollector::addFeatures(Dimension& dim, StructureBox const& area) {
    WorldGenerator* gen = dim.mWorldGenerator;
    if (!gen) return;
    auto const& registry = gen->mStructureFeatureRegistry.get();
    if (!registry) return;
    for (auto const& feature : registry->mStructureFeatures.get()) {
        if (!feature) continue;
        std::string const        id = feature->mStructureFeatureType->getString();
        std::shared_lock         lock(*feature->mCacheMutex);
        for (auto const& [pos, start] : *feature->mCachedStructures) {
            if (!start || start->pieces->empty()) continue;
            StructureBox const full = toBox(*start->boundingBox);
            if (!intersects(full, area)) continue;
            std::vector<StructureBox> pieces;
            for (auto const& piece : *start->pieces) {
                if (piece) pieces.push_back(toBox(*piece->mBoundingBox));
            }
            merge(id, full, pieces);
        }
    }
}

void StructureCollector::merge(std::string const& id, StructureBox const& full, std::vector<StructureBox> const& pieces) {
    for (auto& e : mSet.structures) {
        if (e.id != id) continue;
        // Without a stored full box a structure is seen as the union of
        // the pieces in each chunk; join overlapping partial views.
        if (e.box == full || intersects(e.box, full)) {
            e.box = unite(e.box, full);
            for (auto const& p : pieces) {
                if (std::find(e.components.begin(), e.components.end(), p) == e.components.end()) e.components.push_back(p);
            }
            return;
        }
    }
    mSet.structures.push_back({id, full, pieces});
}

StructureSet StructureCollector::take() { return std::move(mSet); }

StructureSet collectStructures(Dimension& dim, int pcx, int pcz, int chunkRange) {
    StructureCollector collector;
    if (auto* cs = dim.mChunkSource.get()) {
        for (int cx = pcx - chunkRange; cx <= pcx + chunkRange; ++cx) {
            for (int cz = pcz - chunkRange; cz <= pcz + chunkRange; ++cz) {
                if (auto chunk = cs->getExistingChunk(::ChunkPos{cx, cz})) collector.addChunk(*chunk);
            }
        }
    }
    StructureBox const area{(pcx - chunkRange) * 16, -2048, (pcz - chunkRange) * 16, (pcx + chunkRange) * 16 + 15, 2048, (pcz + chunkRange) * 16 + 15};
    collector.addFeatures(dim, area);
    return collector.take();
}

} // namespace minihud::common
