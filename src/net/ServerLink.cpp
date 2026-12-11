// SPDX-License-Identifier: LGPL-3.0-only
#include "net/ServerLink.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <set>
#include <vector>

#include <nlohmann/json.hpp>

#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"

#include "common/Protocol.h"
#include "common/ServerData.h"
#include "data/ServerSampler.h"
#include "data/ServerTargetData.h"
#include "data/StructureData.h"
#include "util/Log.h"

namespace minihud::render {
void receiveVillagers(std::vector<common::VillagerRecord> list);
void receiveVillages(std::vector<common::VillageRecord> list);
}

namespace minihud::net::ServerLink {

namespace {

using nlohmann::json;

std::mutex                  gMu;
std::atomic<bool>           gAvailable{false};
bool                        gHelloSent = false;
std::int64_t                gHelloTime = 0;
int                         gHelloTries = 0;
std::set<std::string, std::less<>> gFeatures;
std::string                 gServerVersion;

std::int64_t millis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void send(Msg type, json const& body) {
    try {
        if (!MiniHudPacket::canSendToServer()) return;
        MiniHudPacket(type, body.dump()).sendToServer();
    } catch (std::exception const& e) {
        log::error("MiniHUD-Server: send failed: {}", e.what());
    }
}

void onHelloAck(json const& j) {
    std::lock_guard lk(gMu);
    if (j.value("protocol", 0) != kProtocolVersion) {
        log::warn("MiniHUD-Server: protocol {} not supported (this client: {})", j.value("protocol", 0), kProtocolVersion);
        return;
    }
    gFeatures.clear();
    if (auto it = j.find("features"); it != j.end() && it->is_array()) {
        for (auto const& f : *it) {
            if (f.is_string()) gFeatures.insert(f.get<std::string>());
        }
    }
    gServerVersion = j.value("version", std::string{});
    gAvailable     = true;
    log::info("MiniHUD-Server {} found: server data enabled", gServerVersion);
}

void dispatch(MiniHudPacket const& packet) {
    json j = json::parse(packet.body, nullptr, false);
    if (j.is_discarded()) return;
    switch (packet.type) {
    case Msg::HELLO_ACK: onHelloAck(j); break;
    case Msg::STATS:
        if (gAvailable) data::ServerSampler::set(common::statsFromJson(j));
        break;
    case Msg::TARGET:
        if (gAvailable) data::ServerTargetData::set(common::targetFromJson(j));
        break;
    case Msg::STRUCTURES:
        if (gAvailable) {
            auto set = common::structuresFromJson(j.value("data", json::object()));
            data::StructureData::get().receive(set.structures, std::move(set.spawnAreas), j.value("gen", std::uint64_t{0}));
        }
        break;
    case Msg::VILLAGERS:
        if (gAvailable) render::receiveVillagers(common::villagersFromJson(j));
        break;
    case Msg::VILLAGES:
        if (gAvailable) render::receiveVillages(common::villagesFromJson(j));
        break;
    default: break;
    }
}

class ClientHandler : public ll::network::PacketHandlerBase<ClientHandler, MiniHudPacket> {
public:
    void handlePacket(NetworkIdentifier const&, NetEventCallback&, ll::network::PacketSide side, MiniHudPacket const& packet) const {
        // The client mod only reads the server's answers.
        if (side != ll::network::PacketSide::Client) return;
        try {
            dispatch(packet);
        } catch (std::exception const& e) {
            log::error("MiniHUD-Server: bad message {}: {}", static_cast<int>(packet.type), e.what());
        }
    }
};


} // namespace

bool available() { return gAvailable; }

bool hasFeature(std::string_view feature) {
    std::lock_guard lk(gMu);
    return gAvailable && gFeatures.find(feature) != gFeatures.end();
}

std::string status() {
    if (ll::service::getServerInstance()) return "single player (integrated server)";
    std::lock_guard lk(gMu);
    if (gAvailable) {
        std::string features;
        for (auto const& f : gFeatures) features += (features.empty() ? "" : ", ") + f;
        return "MiniHUD-Server " + gServerVersion + " (" + features + ")";
    }
    return gHelloSent ? "no MiniHUD-Server on this server" : "not connected";
}

void tick() {
    if (gAvailable || ll::service::getServerInstance()) return;
    auto ci = ll::service::getClientInstance();
    if (!ci || !ci->getLocalPlayer()) return;
    std::int64_t const now = millis();
    // A few tries: the negotiation of the custom packets may finish after
    // the player has spawned.
    if (gHelloTries >= 5 || (gHelloSent && now - gHelloTime < 3000)) return;
    if (!MiniHudPacket::canSendToServer()) {
        if (!gHelloSent) {
            gHelloSent = true; // remember that we looked, for status()
            gHelloTime = now;
        } else {
            gHelloTime = now;
        }
        ++gHelloTries;
        return;
    }
    gHelloSent = true;
    gHelloTime = now;
    ++gHelloTries;
    send(Msg::HELLO, json{{"protocol", kProtocolVersion}, {"version", MINIHUD_VERSION}});
}

void reset() {
    std::lock_guard lk(gMu);
    gAvailable  = false;
    gHelloSent  = false;
    gHelloTries = 0;
    gFeatures.clear();
    gServerVersion.clear();
}

void requestStats() {
    if (hasFeature(kFeatureStats)) send(Msg::STATS_REQUEST, json::object());
}

void requestTarget(std::optional<BPos> block, std::int64_t entityId) {
    if (!hasFeature(kFeatureTarget)) return;
    json j{{"entity", entityId}};
    if (block) j["block"] = json::array({block->x, block->y, block->z});
    send(Msg::TARGET_REQUEST, j);
}

void requestStructures(int dimension, int chunkX, int chunkZ, int chunkRange, std::uint64_t generation) {
    if (!hasFeature(kFeatureStructures)) return;
    send(Msg::STRUCTURES_REQUEST, json{{"dim", dimension}, {"cx", chunkX}, {"cz", chunkZ}, {"range", chunkRange}, {"gen", generation}});
}

void requestVillagers(int dimension, DVec3 const& center) {
    if (!hasFeature(kFeatureVillagers)) return;
    send(Msg::VILLAGERS_REQUEST, json{{"dim", dimension}, {"pos", json::array({center.x, center.y, center.z})}});
}

void requestVillages(int dimension, DVec3 const& center) {
    if (!hasFeature(kFeatureVillages)) return;
    send(Msg::VILLAGES_REQUEST, json{{"dim", dimension}, {"pos", json::array({center.x, center.y, center.z})}});
}

} // namespace minihud::net::ServerLink
