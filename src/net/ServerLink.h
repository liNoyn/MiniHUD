// SPDX-License-Identifier: LGPL-3.0-only
// The client end of the MiniHUD-Server link (common/Protocol.h): on a
// dedicated server with the MiniHUD server mod, the server side data
// (TPS, mob counts, the looked-at block / entity values, structures,
// villager trades) is asked from the server instead of the integrated
// server.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "util/Geometry.h"

namespace minihud::net::ServerLink {

// The server mod answered the handshake.
[[nodiscard]] bool available();
[[nodiscard]] bool hasFeature(std::string_view feature);
// For /minihud server: the link state in one line.
[[nodiscard]] std::string status();

// Client tick: starts the handshake once the server allows the packet.
void tick();
// World change: forget the server.
void reset();

void requestStats();
void requestTarget(std::optional<BPos> block, std::int64_t entityId);
void requestStructures(int dimension, int chunkX, int chunkZ, int chunkRange, std::uint64_t generation);
void requestVillagers(int dimension, DVec3 const& center);
void requestVillages(int dimension, DVec3 const& center);

} // namespace minihud::net::ServerLink
