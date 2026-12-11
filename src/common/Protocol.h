// SPDX-License-Identifier: LGPL-3.0-only
// The MiniHUD client <-> MiniHUD-Server protocol: one LeviLamina custom
// packet carrying a message type and a JSON body.
//
// The packet is optional: LeviLamina negotiates custom packets when a client
// joins, so a server without MiniHUD-Server (or a client without MiniHUD)
// simply never gets one. This header is shared by both mods and only uses
// headers that exist in the client and the server SDK.
//
// Messages (client -> server, then the answer):
//   HELLO {protocol, version}                   -> HELLO_ACK {protocol, version, features}
//   STATS_REQUEST {}                            -> STATS (common::toJson(StatsSnapshot))
//   TARGET_REQUEST {block?, entity}             -> TARGET (TargetSnapshot)
//   STRUCTURES_REQUEST {dim, cx, cz, range, gen} -> STRUCTURES {gen, data: StructureSet}
//   VILLAGERS_REQUEST {dim, pos}                -> VILLAGERS [VillagerRecord]
//   VILLAGES_REQUEST  {dim, pos}                -> VILLAGES  [VillageRecord]
// A feature the server turned off is left out of `features` and its requests
// are ignored.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "ll/api/network/packet/Packet.h"
#include "mc/deps/core/utility/BinaryStream.h"
#include "mc/deps/core/utility/ReadOnlyBinaryStream.h"

namespace minihud::net {

inline constexpr int kProtocolVersion = 1;
// A body is never larger than this (the structure list is the biggest).
inline constexpr std::uint64_t kMaxBodyBytes = 4u << 20;

enum class Msg : std::uint8_t {
    HELLO              = 1,
    HELLO_ACK          = 2,
    STATS_REQUEST      = 3,
    STATS              = 4,
    TARGET_REQUEST     = 5,
    TARGET             = 6,
    STRUCTURES_REQUEST = 7,
    STRUCTURES         = 8,
    VILLAGERS_REQUEST  = 9,
    VILLAGERS          = 10,
    VILLAGES_REQUEST   = 11,
    VILLAGES           = 12,
};

inline constexpr std::string_view kFeatureStats      = "stats";
inline constexpr std::string_view kFeatureTarget     = "target";
inline constexpr std::string_view kFeatureStructures = "structures";
inline constexpr std::string_view kFeatureVillagers  = "villagers";
inline constexpr std::string_view kFeatureVillages   = "villages";

class MiniHudPacket : public ll::network::PacketBase<MiniHudPacket> {
public:
    // A fixed id, so the client and the server mod agree on it whatever
    // their C++ namespaces.
    static constexpr std::string_view CustomPacketId{"minihud:data"};
    static constexpr bool             Optional{true};

    Msg         type = Msg::HELLO;
    std::string body; // JSON

    MiniHudPacket() = default;
    MiniHudPacket(Msg t, std::string b) : type(t), body(std::move(b)) {}

    void write(::BinaryStream& stream) const override {
        stream.writeByte(static_cast<uchar>(type), nullptr, nullptr);
        stream.writeString(body, nullptr, nullptr);
    }

    [[nodiscard]] ::Bedrock::Result<void> read(::ReadOnlyBinaryStream& stream) override {
        auto t = stream.getByte();
        if (!t) return nonstd::make_unexpected(t.error());
        type   = static_cast<Msg>(*t);
        auto b = stream.getString(kMaxBodyBytes);
        if (!b) return nonstd::make_unexpected(b.error());
        body = std::move(*b);
        return {};
    }
};

} // namespace minihud::net
