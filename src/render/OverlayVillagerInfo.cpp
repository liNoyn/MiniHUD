// SPDX-License-Identifier: LGPL-3.0-only
// Port of the MiniHUD 1.21 OverlayRendererVillagerInfo
// (sakura-ryoko/minihud, LGPL-3.0): text plates over librarians showing the
// enchanted books they sell (with the price and the possible price range),
// and over curing zombie villagers showing the time left.
//
// Bedrock: the trades and the cure timer only exist on the server, so this
// works in single player / when hosting (integrated server, read on the
// server thread once per second) and on servers with the MiniHUD server mod. The plates follow the client entities.
// Price range of a book (Bedrock trade table "enchant_book_for_trading",
// same parameters as Java): 2 + 3 * level .. 6 + 13 * level, doubled for
// treasure enchantments and then capped at 64 (checked by disassembly of
// the enchant_book_for_trading loot function: base 2, random base 5,
// random per level 10, per level 3).
//
// The plates are malilib text plates like in Java (render/TextPlates.h): the
// game's font with the translated enchantment names, a translucent
// background, 0.8 blocks from the entity towards the camera at
// feet + 1.5 + 0.1 * lines, or above the job site when the villager stands
// at it.
#include "render/Overlays.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <map>
#include <mutex>
#include <numbers>
#include <optional>

#include "ll/api/service/Bedrock.h"
#include "ll/api/thread/ServerThreadExecutor.h"

#include "mc/deps/core/string/HashedString.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"

#include "common/ServerData.h"
#include "config/Configs.h"
#include "net/ServerLink.h"
#include "render/TextPlates.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/locale/I18n.h"
#include "render/WorldRenderer.h"

namespace minihud::render {

namespace {

using BookOffer = common::BookOffer;
using Target    = common::VillagerRecord;

std::mutex          gMutex;
std::vector<Target> gTargets;
std::int64_t        gLastRequest = 0;
bool                gPending     = false;

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Enchantment.getFullname(): the translated name, and the level unless
// it is level 1 of a single level enchantment.
std::string fullName(BookOffer const& b) {
    auto translate = [](std::string const& key) {
        std::string s = getI18n().get(key, nullptr);
        return s;
    };
    std::string name = translate(b.name);
    if (b.level != 1 || b.maxLevel != 1) name += " " + translate("enchantment.level." + std::to_string(b.level));
    return name;
}

// OverlayRendererVillagerInfo.update(): the lines of a librarian.
std::vector<std::string> bookLines(Target const& t, std::map<std::pair<int, int>, int> const& lowestPrices) {
    using namespace config::Generic;
    std::vector<std::string> lines;
    for (BookOffer const& b : t.books) {
        std::string sb;
        if (b.maxLevel == b.level) {
            sb += "§6";
        } else if (VILLAGER_OFFER_HIGHEST_LEVEL_ONLY.getBooleanValue()) {
            continue;
        }
        sb += fullName(b);
        sb += "§r";
        if (b.emeralds >= 0) {
            sb += " ";
            if (VILLAGER_OFFER_LOWEST_PRICE_NEARBY.getBooleanValue()) {
                auto const it = lowestPrices.find({b.enchant, b.level});
                if (it != lowestPrices.end() && b.emeralds > it->second) continue;
            }
            int lowest  = 2 + 3 * b.level;
            int highest = 6 + 13 * b.level;
            if (b.treasure) {
                // Bedrock EnchantBookForTradingFunction: doubled, then capped
                // at the emerald's max stack size (64)
                lowest  = std::min(lowest * 2, 64);
                highest = std::min(highest * 2, 64);
            }
            auto lerp = [&](double d) { return lowest + d * (highest - lowest); };
            if (b.emeralds > lerp(VILLAGER_OFFER_PRICE_THRESHOLD.getDoubleValue())) continue;
            if (b.emeralds < lerp(1.0 / 3)) sb += "§a";
            if (b.emeralds > lerp(2.0 / 3)) sb += "§c";
            sb += std::to_string(b.emeralds);
            if (VILLAGER_OFFER_PRICE_RANGE.getBooleanValue()) sb += " (" + std::to_string(lowest) + "-" + std::to_string(highest) + ")";
            sb += "§r";
        }
        lines.push_back(std::move(sb));
    }
    return lines;
}

} // namespace

bool OverlayRendererVillagerInfo::shouldRender() const { return minihud::isEnabled(Renderer::VILLAGER_INFO); }

void OverlayRendererVillagerInfo::clear() {
    std::lock_guard lock(gMutex);
    gTargets.clear();
}

void OverlayRendererVillagerInfo::onClientTick(OverlayContext const& ctx) {
    if (!isEnabled() || !shouldRender() || !ctx.player) return;
    std::int64_t const now = nowMs();
    if (!ll::service::getServerInstance()) {
        // Dedicated server: the trades from the MiniHUD server mod, if it is there.
        if (!net::ServerLink::available()) return;
        {
            std::lock_guard lock(gMutex);
            if (now - gLastRequest < 1000) return;
            gLastRequest = now;
        }
        net::ServerLink::requestVillagers(ctx.dimension, ctx.entityPos);
        return;
    }
    {
        std::lock_guard lock(gMutex);
        if (gPending || now - gLastRequest < 1000) return;
        gLastRequest = now;
        gPending     = true;
    }
    int const   dimension = ctx.dimension;
    DVec3 const center    = ctx.entityPos;
    ll::thread::ServerThreadExecutor::getDefault().execute([dimension, center] {
        std::vector<Target> list;
        if (auto level = ll::service::getLevel()) {
            list = common::collectVillagers(
                *level,
                dimension,
                center,
                config::Generic::VILLAGER_OFFER_ENCHANTMENT_BOOKS.getBooleanValue(),
                config::Generic::VILLAGER_CONVERSION_TICKS.getBooleanValue()
            );
        }
        std::lock_guard     lock(gMutex);
        gTargets = std::move(list);
        gPending = false;
    });
}

void receiveVillagers(std::vector<common::VillagerRecord> list) {
    std::lock_guard lock(gMutex);
    gTargets = std::move(list);
}

void OverlayRendererVillagerInfo::producePlates(std::vector<TextPlate>& out) {
    if (!isEnabled() || !shouldRender()) return;
    auto ci = ll::service::getClientInstance();
    LocalPlayer* player = ci ? ci->getLocalPlayer() : nullptr;
    if (!player) return;
    Level& level = player->getLevel();
    std::vector<Target> targets;
    {
        std::lock_guard lock(gMutex);
        targets = gTargets;
    }
    if (targets.empty()) return;

    std::map<std::pair<int, int>, int> lowest;
    for (Target const& t : targets) {
        for (BookOffer const& b : t.books) {
            if (b.emeralds < 0) continue;
            auto [it, added] = lowest.try_emplace({b.enchant, b.level}, b.emeralds);
            if (!added) it->second = std::min(it->second, b.emeralds);
        }
    }
    float const  a     = platePartialTicks();
    double const scale = config::Generic::VILLAGER_TEXT_SCALE.getDoubleValue() * 0.01;
    Vec3 const   camV  = player->getInterpolatedPosition(a); // the eye
    DVec3 const  cam{camV.x, camV.y, camV.z};

    for (Target const& t : targets) {
        std::vector<std::string> lines;
        if (t.conversionTicks > 0) {
            lines.push_back(std::to_string(static_cast<int>(std::lround(t.conversionTicks / 20.0))) + "s");
        } else {
            lines = bookLines(t, lowest);
        }
        if (lines.empty()) continue;

        DVec3 target = t.pos;
        if (Actor* client = level.fetchEntity(ActorUniqueID{t.uniqueId}, false)) {
            // Bedrock positions can be above the feet (players: the eye).
            Vec3 const p      = client->getInterpolatedPosition(a);
            double const lift = client->getPosition().y - client->getFeetPos().y;
            target            = {p.x, p.y - lift, p.z};
        }
        double const hypot = std::sqrt((cam.x - target.x) * (cam.x - target.x) + (cam.z - target.z) * (cam.z - target.z));
        double       x     = target.x;
        double       z     = target.z;
        if (hypot > 1.0e-6) {
            x = target.x + (cam.x - target.x) / hypot * 0.8;
            z = target.z + (cam.z - target.z) / hypot * 0.8;
        }
        double const y = target.y + 1.5 + 0.1 * static_cast<double>(lines.size());
        // Render the overlay at its job site, this is useful in trading halls
        if (t.jobSite) {
            double const jx = t.jobSite->x + 0.5, jy = t.jobSite->y + 0.5, jz = t.jobSite->z + 0.5;
            double const dx = target.x - jx, dy = target.y - jy, dz = target.z - jz;
            if (std::sqrt(dx * dx + dy * dy + dz * dz) < 1.7) {
                x = jx;
                z = jz;
            }
        }
        out.push_back({std::move(lines), {x, y, z}, scale, false});
    }
}

} // namespace minihud::render
