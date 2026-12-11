// SPDX-License-Identifier: MIT
// Adapted from ch1-k-mc/BetterF3-Bedrock src/utils/ServerSampler.cpp
// (Copyright (c) 2020 - 2026 cominixo / TreyRuffy and contributors, MIT; see
// licenses/BetterF3-Bedrock-MIT.txt). Modified for MiniHUD.
#include "data/ServerSampler.h"

#include <atomic>
#include <chrono>
#include <mutex>

#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/thread/ServerThreadExecutor.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

#include "net/ServerLink.h"

namespace minihud::data::ServerSampler {

namespace {

std::mutex        gMu;
Snapshot          gSnap;
std::atomic<bool> gPending{false};
std::int64_t      gLastRequest = 0;
std::atomic<int>  gGeneration{0};

std::int64_t millis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

Snapshot sample(std::string const& playerName) {
    auto level = ll::service::getLevel();
    if (!level) return {};
    Player* player = nullptr;
    level->forEachPlayer([&](Player& p) {
        if (!player || p.getNameTag() == playerName) player = &p;
        return p.getNameTag() != playerName;
    });
    if (!player) return {};
    return common::sampleStats(*level, *player);
}

} // namespace

void request() {
    std::int64_t const now = millis();
    if (!ll::service::getServerInstance()) {
        // Dedicated server: ask the MiniHUD server mod, if it is there.
        if (now - gLastRequest < 500 || !net::ServerLink::available()) return;
        gLastRequest = now;
        net::ServerLink::requestStats();
        return;
    }
    if (gPending.load() || now - gLastRequest < 250) return;
    std::string name;
    if (auto ci = ll::service::getClientInstance(); ci && ci->getLocalPlayer()) name = ci->getLocalPlayer()->getNameTag();
    gLastRequest  = now;
    gPending      = true;
    int const gen = gGeneration.load();
    ll::thread::ServerThreadExecutor::getDefault().execute([gen, name = std::move(name)] {
        Snapshot s = sample(name);
        if (gen == gGeneration.load()) {
            std::lock_guard lk(gMu);
            gSnap = s;
        }
        gPending = false;
    });
}

void set(Snapshot const& s) {
    std::lock_guard lk(gMu);
    gSnap = s;
}

Snapshot get() {
    std::lock_guard lk(gMu);
    return gSnap;
}

void clear() {
    ++gGeneration;
    std::lock_guard lk(gMu);
    gSnap = Snapshot{};
}

} // namespace minihud::data::ServerSampler
