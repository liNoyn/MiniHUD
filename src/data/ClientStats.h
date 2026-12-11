// SPDX-License-Identifier: MIT
// Adapted from ch1-k-mc/BetterF3-Bedrock src/net/NetStats.* and
// src/hooks/RenderStats.* (Copyright (c) 2020 - 2026 cominixo / TreyRuffy and
// contributors, MIT; see licenses/BetterF3-Bedrock-MIT.txt). Modified for
// MiniHUD: client side numbers for the info lines.
#pragma once

#include <cstdint>
#include <string>

namespace minihud::data::ClientStats {

bool install();
void uninstall();

// Call once per rendered HUD frame.
void onFrame();
void clear();

struct Snapshot {
    float         pingMs         = -1;  // < 0: unknown
    float         remoteTickMs   = 0;   // MSPT reported by a remote server, 0 if none
    std::uint64_t renderedChunks = 0;   // render chunks queued for drawing this frame
    std::uint64_t terrainQueued  = 0;   // sum of the per layer terrain queues
    int           chunkUpdates   = 0;   // render chunk (re)builds during the last second
    float         renderDistance = 0;   // in blocks
    std::uint64_t actorRenderQueue = 0;
    std::string   serverVersion;
    std::string   levelName;
};

[[nodiscard]] Snapshot get();

} // namespace minihud::data::ClientStats
