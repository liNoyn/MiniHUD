// SPDX-License-Identifier: LGPL-3.0-only
#include "render/WorldAccess.h"

#include <algorithm>

#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockType.h"
#include "mc/world/level/block/BrightnessPair.h"
#include "mc/world/level/block/VanillaStates.h"
#include "mc/world/level/chunk/LevelChunk.h"
#include "mc/world/level/material/Material.h"
#include "mc/world/phys/AABB.h"

namespace minihud::world {

namespace {

BlockPos bp(BPos const& p) { return BlockPos{p.x, p.y, p.z}; }

bool nameIs(Block const& b, std::string_view name) { return b.getTypeName() == name; }

bool isLiquidBlock(Block const& b) { return b.getMaterial().mLiquid; }

// Java WorldEntitySpawner.isValidEmptySpawnBlock(): not a full cube, not a
// liquid, no rails.
bool isValidEmptySpawnBlock(Block const& b) {
    if (b.isAir()) return true;
    if (b.mCachedComponentData->mIsSolid) return false;
    if (isLiquidBlock(b)) return false;
    auto const& name = b.getTypeName();
    if (name.find("rail") != std::string::npos) return false;
    return !b.getMaterial().mBlocksMotion;
}

} // namespace

bool isChunkLoaded(BlockSource& bs, int chunkX, int chunkZ) { return bs.getChunk(chunkX, chunkZ) != nullptr; }

bool isAir(BlockSource& bs, BPos const& pos) { return bs.getBlock(bp(pos)).isAir(); }

bool isSolid(BlockSource& bs, BPos const& pos) { return bs.getBlock(bp(pos)).mCachedComponentData->mIsSolid; }

int heightValue(BlockSource& bs, int x, int z) { return bs.getHeightmapPos(BlockPos{x, 0, z}).y; }

std::pair<int, int> light(BlockSource& bs, BPos const& pos) {
    BrightnessPair const br = bs.getBrightnessPair(bp(pos));
    return {static_cast<int>(br.block->mValue), static_cast<int>(br.sky->mValue)};
}

bool isFaceSolid(BlockSource& bs, BPos const& pos, int face) {
    return bs.getBlock(bp(pos)).canProvideFullSupport(static_cast<uchar>(face));
}

bool canSpawnAt(BlockSource& bs, BPos const& pos, bool skipBlockCheck, bool underWater) {
    Block const& down = bs.getBlock(BlockPos{pos.x, pos.y - 1, pos.z});
    if (skipBlockCheck) {
        if (down.isAir() || isLiquidBlock(down)) return false;
    } else if (!down.canProvideFullSupport(1) || nameIs(down, "minecraft:bedrock") || nameIs(down, "minecraft:barrier")
               || down.getTypeName().find("glass") != std::string::npos) {
        // isTopSolid(), minus the blocks that never allow spawning
        return false;
    }
    Block const& state = bs.getBlock(bp(pos));
    Block const& up    = bs.getBlock(BlockPos{pos.x, pos.y + 1, pos.z});
    // In water: water above, and no full block above that (water mobs)
    if (waterDepth(bs, pos)) {
        if (!underWater) return false;
        return waterDepth(bs, pos.add(0, 1, 0)).has_value() && !bs.getBlock(BlockPos{pos.x, pos.y + 2, pos.z}).mCachedComponentData->mIsSolid;
    }
    if (isLiquidBlock(bs.getLiquidBlock(bp(pos))) || isLiquidBlock(state)) return false;
    return isValidEmptySpawnBlock(state) && isValidEmptySpawnBlock(up);
}

void collisionBoxes(BlockSource& bs, BPos const& pos, std::vector<Box>& out) {
    Block const& block = bs.getBlock(bp(pos));
    if (block.isAir()) return;
    std::vector<AABB> boxes;
    block.getBlockType().addCollisionShapes(block, bs, bp(pos), nullptr, boxes, nullptr);
    for (auto const& b : boxes) {
        if (b.min.x >= b.max.x && b.min.y >= b.max.y && b.min.z >= b.max.z) continue;
        out.push_back({b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z});
    }
}

namespace {

std::optional<int> liquidDepth(BlockSource& bs, BPos const& pos, std::string_view kind) {
    for (Block const* b : {&bs.getBlock(bp(pos)), &bs.getLiquidBlock(bp(pos))}) {
        auto const& name = b->getTypeName();
        if (name.find(kind) == std::string::npos || !isLiquidBlock(*b)) continue;
        return b->getState<int>(VanillaStates::LiquidDepth()).value_or(0);
    }
    return std::nullopt;
}

} // namespace

std::optional<int> waterDepth(BlockSource& bs, BPos const& pos) { return liquidDepth(bs, pos, "water"); }
std::optional<int> lavaDepth(BlockSource& bs, BPos const& pos) { return liquidDepth(bs, pos, "lava"); }

std::string blockName(BlockSource& bs, BPos const& pos) { return bs.getBlock(bp(pos)).getTypeName(); }

bool isSpringBorder(BlockSource& bs, BPos const& pos) {
    auto const& name = bs.getBlock(bp(pos)).getTypeName();
    static constexpr std::string_view kBorders[] = {
        "minecraft:stone", "minecraft:granite", "minecraft:diorite", "minecraft:andesite", "minecraft:deepslate",
        "minecraft:tuff", "minecraft:calcite", "minecraft:dirt", "minecraft:netherrack", "minecraft:snow", "minecraft:packed_ice",
        "minecraft:powder_snow",
    };
    return std::any_of(std::begin(kBorders), std::end(kBorders), [&](std::string_view n) { return name == n; });
}

} // namespace minihud::world
