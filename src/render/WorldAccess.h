// SPDX-License-Identifier: LGPL-3.0-only
// Small helpers over the client BlockSource, so the overlay code reads like
// MiniHUD's (World.getBlockState(), Chunk.getHeightValue(), ...).
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "util/Geometry.h"

class BlockSource;
class Block;

namespace minihud::world {

struct Box {
    double minX, minY, minZ, maxX, maxY, maxZ;
};

[[nodiscard]] bool isChunkLoaded(BlockSource& bs, int chunkX, int chunkZ);
[[nodiscard]] bool isAir(BlockSource& bs, BPos const& pos);
[[nodiscard]] bool isSolid(BlockSource& bs, BPos const& pos);
// Java Chunk.getHeightValue(): the y above the highest light blocking block.
[[nodiscard]] int heightValue(BlockSource& bs, int x, int z);
// {block, sky} stored light.
[[nodiscard]] std::pair<int, int> light(BlockSource& bs, BPos const& pos);
// Hostile mob spawn spot test on Bedrock: an air-like, non-liquid two block
// space over a block with a full top face (not bedrock / barrier / glass).
// skipBlockCheck (lightLevelSkipBlockCheck): any non-air, non-liquid block
// below counts as a valid spawn block.
// underWater (lightLevelUnderWater): false skips the spots in water.
[[nodiscard]] bool canSpawnAt(BlockSource& bs, BPos const& pos, bool skipBlockCheck = false, bool underWater = true);
// Block face can provide full support (Java's isSideSolid / isTopSolid).
[[nodiscard]] bool isFaceSolid(BlockSource& bs, BPos const& pos, int face);
// Collision boxes of the block, in world coordinates.
void collisionBoxes(BlockSource& bs, BPos const& pos, std::vector<Box>& out);
// Liquid at the position (either layer): nullopt if none; otherwise the
// liquid depth state (0 = source, 1..7 flowing, 8+ falling).
[[nodiscard]] std::optional<int> waterDepth(BlockSource& bs, BPos const& pos);
[[nodiscard]] std::optional<int> lavaDepth(BlockSource& bs, BPos const& pos);
[[nodiscard]] std::string blockName(BlockSource& bs, BPos const& pos);
// Stone-like blocks that can border a generated spring.
[[nodiscard]] bool isSpringBorder(BlockSource& bs, BPos const& pos);

} // namespace minihud::world
