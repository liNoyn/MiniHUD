// SPDX-License-Identifier: LGPL-3.0-only
// Server side values for the MiniHUD 1.21 info lines that Java MiniHUD gets
// from the integrated server or Servux (EntityDataManager / tile entity
// data): the cure timer of a zombie villager, an entity's home position,
// panda genes, a comparator's output, a furnace's stored XP, the bees in a
// hive, the player's sculk shrieker warning level and the weather timers.
//
// Bedrock clients don't receive these, so they are read on the integrated
// server's thread (single player / LAN host), or asked from the MiniHUD
// server mod, a few times per second.
#pragma once

#include "common/ServerData.h"

namespace minihud::data::ServerTargetData {

using Snapshot = common::TargetSnapshot;

// Asks for new values (rate limited): from the integrated server, or from
// the MiniHUD server mod.
void request(int dimension, std::int64_t playerId, std::optional<BPos> block, std::int64_t entityId);
[[nodiscard]] Snapshot get();
// Values received from the server mod.
void set(Snapshot const& s);
void clear();

} // namespace minihud::data::ServerTargetData
