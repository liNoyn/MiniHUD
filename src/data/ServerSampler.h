// SPDX-License-Identifier: MIT
// Adapted from ch1-k-mc/BetterF3-Bedrock src/utils/ServerSampler.*
// (Copyright (c) 2020 - 2026 cominixo / TreyRuffy and contributors, MIT; see
// licenses/BetterF3-Bedrock-MIT.txt). Modified for MiniHUD.
//
// Reads integrated server data on the server thread (MiniHUD's
// TpsDataManager.updateIntegratedServerTps(), MobCapDataHandler
// .updateIntegratedServerMobCaps(), and the "server world" halves of the
// entity / loaded chunk / difficulty lines).
#pragma once

#include "common/ServerData.h"

namespace minihud::data::ServerSampler {

using enum common::MobCategory;
using Snapshot = common::StatsSnapshot;

// Asks for a new sample (rate limited): from the integrated server, or from
// the MiniHUD server mod.
void request();
[[nodiscard]] Snapshot get();
// A sample received from the server mod.
void set(Snapshot const& s);
void clear();

// Bedrock entity type -> Java style spawn category, or -1.
[[nodiscard]] inline int mobCategoryOf(int actorType) { return common::mobCategoryOf(actorType); }

} // namespace minihud::data::ServerSampler
