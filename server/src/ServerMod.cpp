// SPDX-License-Identifier: LGPL-3.0-only
// MiniHUD-Server: answers the MiniHUD clients' requests for the server side
// data (common/Protocol.h). The values are read with the same code the client
// mod uses for the integrated server (common/ServerData.h).
//
// Every request is checked against the sender: it only gets data around
// itself, in its own dimension, within the configured distances.
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/service/Bedrock.h"

#include "mc/legacy/ActorUniqueID.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/server/ServerPlayer.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"

#include "common/Protocol.h"
#include "common/ServerData.h"

namespace minihud::server {

using nlohmann::json;
using net::Msg;
using net::MiniHudPacket;

struct Config {
    bool stats      = true;
    bool target     = true;
    bool structures = true;
    bool villagers  = true;
    bool villages   = true;
    // Only operators get data.
    bool requireOp = false;
    // Blocks / entities further from the player than this are not read.
    double maxTargetDistance = 64;
    // The largest structure request radius, in chunks.
    int maxStructureRange = 16;

    [[nodiscard]] json toJson() const {
        return {
            {"stats",             stats            },
            {"target",            target           },
            {"structures",        structures       },
            {"villagers",         villagers        },
            {"villages",          villages         },
            {"requireOp",         requireOp        },
            {"maxTargetDistance", maxTargetDistance},
            {"maxStructureRange", maxStructureRange},
        };
    }
    void fromJson(json const& j) {
        stats             = j.value("stats", stats);
        target            = j.value("target", target);
        structures        = j.value("structures", structures);
        villagers         = j.value("villagers", villagers);
        villages          = j.value("villages", villages);
        requireOp         = j.value("requireOp", requireOp);
        maxTargetDistance = j.value("maxTargetDistance", maxTargetDistance);
        maxStructureRange = j.value("maxStructureRange", maxStructureRange);
    }
};

class ServerMod {
public:
    static ServerMod& getInstance() {
        static ServerMod instance;
        return instance;
    }

    ServerMod() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load() {
        loadConfig();
        return true;
    }
    bool enable() {
        getSelf().getLogger().info(
            "MiniHUD-Server {} ready (stats: {}, target: {}, structures: {}, villagers: {}, villages: {})",
            MINIHUD_VERSION,
            mConfig.stats,
            mConfig.target,
            mConfig.structures,
            mConfig.villagers,
            mConfig.villages
        );
        return true;
    }
    bool disable() { return true; }

    void onMessage(ServerPlayer& player, MiniHudPacket const& packet) {
        if (mConfig.requireOp && !player.isOperator()) return;
        if (!allow(player, packet.type)) return;
        json const req = json::parse(packet.body, nullptr, false);
        if (req.is_discarded()) return;
        auto level = ll::service::getLevel();
        if (!level) return;

        switch (packet.type) {
        case Msg::HELLO: {
            json features = json::array();
            if (mConfig.stats) features.push_back(net::kFeatureStats);
            if (mConfig.target) features.push_back(net::kFeatureTarget);
            if (mConfig.structures) features.push_back(net::kFeatureStructures);
            if (mConfig.villagers) features.push_back(net::kFeatureVillagers);
            if (mConfig.villages) features.push_back(net::kFeatureVillages);
            reply(player, Msg::HELLO_ACK, {{"protocol", net::kProtocolVersion}, {"version", MINIHUD_VERSION}, {"features", features}});
            getSelf().getLogger().info("{} uses MiniHUD {}", player.getRealName(), req.value("version", std::string{"?"}));
            break;
        }
        case Msg::STATS_REQUEST:
            if (mConfig.stats) reply(player, Msg::STATS, common::toJson(common::sampleStats(*level, player)));
            break;
        case Msg::TARGET_REQUEST: {
            if (!mConfig.target) break;
            std::optional<BPos> block;
            if (auto it = req.find("block"); it != req.end() && it->is_array() && it->size() == 3) {
                BPos const p{(*it)[0].get<int>(), (*it)[1].get<int>(), (*it)[2].get<int>()};
                if (near(player, p.x + .5, p.y + .5, p.z + .5)) block = p;
            }
            std::int64_t entity = req.value("entity", std::int64_t{0});
            if (entity != 0) {
                Actor* a = level->fetchEntity(ActorUniqueID{entity}, false);
                if (!a || a->getDimensionId() != player.getDimensionId() || !near(player, a->getPosition().x, a->getPosition().y, a->getPosition().z)) {
                    entity = 0;
                }
            }
            reply(player, Msg::TARGET, common::toJson(common::sampleTarget(*level, &player, block, entity)));
            break;
        }
        case Msg::STRUCTURES_REQUEST: {
            if (!mConfig.structures) break;
            // Always the player's own dimension and chunk.
            Vec3 const& pos   = player.getPosition();
            int const   cx    = static_cast<int>(std::floor(pos.x)) >> 4;
            int const   cz    = static_cast<int>(std::floor(pos.z)) >> 4;
            int const   range = std::clamp(req.value("range", 8), 1, mConfig.maxStructureRange);
            common::StructureSet set = common::collectStructures(player.getDimension(), cx, cz, range);
            reply(player, Msg::STRUCTURES, {{"gen", req.value("gen", std::uint64_t{0})}, {"data", common::toJson(set)}});
            break;
        }
        case Msg::VILLAGERS_REQUEST: {
            if (!mConfig.villagers) break;
            Vec3 const& pos = player.getPosition();
            auto        list =
                common::collectVillagers(*level, static_cast<int>(player.getDimensionId()), DVec3{pos.x, pos.y, pos.z}, true, true);
            reply(player, Msg::VILLAGERS, common::toJson(list));
            break;
        }
        case Msg::VILLAGES_REQUEST: {
            if (!mConfig.villages) break;
            Vec3 const& pos = player.getPosition();
            // Villages within 64 blocks of the player (its own dimension).
            auto list = common::collectVillages(*level, static_cast<int>(player.getDimensionId()), DVec3{pos.x, pos.y, pos.z}, 64.0);
            reply(player, Msg::VILLAGES, common::toJson(list));
            break;
        }
        default: break;
        }
    }

private:
    void loadConfig() {
        auto const path = getSelf().getConfigDir() / "config.json";
        try {
            if (std::filesystem::exists(path)) {
                std::ifstream in(path);
                json          j = json::parse(in, nullptr, false);
                if (!j.is_discarded()) mConfig.fromJson(j);
            }
            std::filesystem::create_directories(path.parent_path());
            std::ofstream(path) << mConfig.toJson().dump(4) << '\n';
        } catch (std::exception const& e) {
            getSelf().getLogger().error("Config {}: {}", path.string(), e.what());
        }
    }

    [[nodiscard]] bool near(Player const& player, double x, double y, double z) const {
        Vec3 const& p  = player.getPosition();
        double const dx = p.x - x, dy = p.y - y, dz = p.z - z;
        return dx * dx + dy * dy + dz * dz <= mConfig.maxTargetDistance * mConfig.maxTargetDistance;
    }

    // At most one request of a type per interval and player.
    bool allow(Player const& player, Msg type) {
        using namespace std::chrono;
        auto const     now = steady_clock::now();
        milliseconds   interval{100};
        switch (type) {
        case Msg::STATS_REQUEST: interval = milliseconds{250}; break;
        case Msg::STRUCTURES_REQUEST:
        case Msg::VILLAGERS_REQUEST:
        case Msg::VILLAGES_REQUEST: interval = milliseconds{500}; break;
        case Msg::HELLO: interval = milliseconds{1000}; break;
        default: break;
        }
        std::lock_guard lk(mMu);
        auto&           last = mLast[{player.getOrCreateUniqueID().rawID, static_cast<int>(type)}];
        if (now - last < interval) return false;
        last = now;
        return true;
    }

    static void reply(Player& player, Msg type, json const& body) { MiniHudPacket(type, body.dump()).sendTo(player); }

    ll::mod::NativeMod&                                                 mSelf;
    Config                                                              mConfig;
    std::mutex                                                          mMu;
    std::map<std::pair<std::int64_t, int>, std::chrono::steady_clock::time_point> mLast;
};

namespace {

class ServerHandler : public ll::network::PacketHandlerBase<ServerHandler, MiniHudPacket> {
public:
    void handlePacket(NetworkIdentifier const& source, NetEventCallback& callback, ll::network::PacketSide side, MiniHudPacket const& packet) const {
        if (side != ll::network::PacketSide::Server) return;
        try {
            ServerPlayer* player = static_cast<ServerNetworkHandler&>(callback)._getServerPlayer(source, packet.mSenderSubId);
            if (player) ServerMod::getInstance().onMessage(*player, packet);
        } catch (std::exception const& e) {
            ServerMod::getInstance().getSelf().getLogger().error("Request {} failed: {}", static_cast<int>(packet.type), e.what());
        }
    }
};

} // namespace

} // namespace minihud::server

LL_REGISTER_MOD(minihud::server::ServerMod, minihud::server::ServerMod::getInstance());
