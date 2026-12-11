// SPDX-License-Identifier: LGPL-3.0-only
#include "data/ServerTargetData.h"

#include <atomic>
#include <chrono>
#include <mutex>


#include "ll/api/service/Bedrock.h"
#include "ll/api/thread/ServerThreadExecutor.h"

#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/level/Level.h"

#include "net/ServerLink.h"

namespace minihud::data::ServerTargetData {

namespace {

std::mutex        gMu;
Snapshot          gSnap;
std::atomic<bool> gPending{false};
std::atomic<int>  gGeneration{0};
std::int64_t      gLastRequest = 0;

std::int64_t millis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

void request(int /*dimension*/, std::int64_t playerId, std::optional<BPos> block, std::int64_t entityId) {
    std::int64_t const now = millis();
    if (!ll::service::getServerInstance()) {
        // Dedicated server: ask the MiniHUD server mod, if it is there.
        if (now - gLastRequest < 250 || !net::ServerLink::available()) return;
        gLastRequest = now;
        net::ServerLink::requestTarget(block, entityId);
        return;
    }
    if (gPending.load() || now - gLastRequest < 200) return;
    gLastRequest  = now;
    gPending      = true;
    int const gen = gGeneration.load();
    ll::thread::ServerThreadExecutor::getDefault().execute([gen, playerId, block, entityId] {
        Snapshot s;
        if (auto level = ll::service::getLevel()) s = common::sampleTarget(*level, level->fetchEntity(ActorUniqueID{playerId}, false), block, entityId);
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

} // namespace minihud::data::ServerTargetData
