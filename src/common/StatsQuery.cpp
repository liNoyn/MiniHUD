// SPDX-License-Identifier: MIT
// Adapted from ch1-k-mc/BetterF3-Bedrock src/utils/ServerSampler.cpp
// (Copyright (c) 2020 - 2026 cominixo / TreyRuffy and contributors, MIT; see
// licenses/BetterF3-Bedrock-MIT.txt). Modified for MiniHUD: shared by the
// client mod (integrated server) and the MiniHUD server mod.
#include "common/ServerData.h"

#include "ll/api/service/Bedrock.h"

#include "mc/server/ServerInstance.h"
#include "mc/server/ServerPerformanceData.h"
#include "mc/world/actor/ActorType.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/Tick.h"
#include "mc/world/level/chunk/AverageTracker.h"
#include "mc/world/level/chunk/ChunkSource.h"
#include "mc/world/level/dimension/Dimension.h"

namespace minihud::common {

namespace {

bool has(int type, ActorType family) {
    int const f = static_cast<int>(family);
    return (type & f) == f;
}

} // namespace

int mobCategoryOf(int type) {
    if ((type & static_cast<int>(ActorType::Mob)) == 0) return -1;
    if (has(type, ActorType::WaterAnimal)) return WATER;
    if (has(type, ActorType::Monster)) return MONSTER;
    if (has(type, ActorType::Ambient)) return AMBIENT;
    if (has(type, ActorType::Animal)) return CREATURE;
    return -1;
}

StatsSnapshot sampleStats(Level& level, Player& player) {
    StatsSnapshot s;
    if (auto si = ll::service::getServerInstance()) {
        if (auto* perf = si->mServerPerformanceData.get()) s.mspt = perf->mServerGameTickTime->mAverageOverLastSecond * 1000.0;
    }
    // A tick can't run more often than every 50 ms.
    s.tps = s.mspt <= 50.0 ? 20.0 : 1000.0 / s.mspt;

    auto const dimId  = player.getDimensionId();
    auto       actors = level.getRuntimeActorList();
    s.entityCount     = actors.size();
    for (auto* a : actors) {
        if (!a || a->getDimensionId() != dimId) continue;
        int const cat = mobCategoryOf(static_cast<int>(a->getEntityTypeId()));
        if (cat >= 0) ++s.mobCounts[static_cast<std::size_t>(cat)];
    }
    Dimension& dim = player.getDimension();
    if (auto* cs = dim.mChunkSource.get()) s.loadedChunks = cs->getStorage().size();
    s.difficultyMultiplier = level.getSpecialMultiplier(dimId);
    s.time                 = level.getTime();
    s.tick                 = static_cast<std::int64_t>(level.getCurrentTick().tickID);
    s.valid                = true;
    return s;
}

} // namespace minihud::common
