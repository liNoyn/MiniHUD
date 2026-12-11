// SPDX-License-Identifier: MIT
// Adapted from ch1-k-mc/BetterF3-Bedrock src/net/NetStats.cpp and
// src/hooks/RenderStats.cpp (Copyright (c) 2020 - 2026 cominixo / TreyRuffy
// and contributors, MIT; see licenses/BetterF3-Bedrock-MIT.txt).
// Modified for MiniHUD.
#include "data/ClientStats.h"

#include <atomic>
#include <chrono>
#include <mutex>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/game/MinecraftGame.h"
#include "mc/client/network/LegacyClientNetworkHandler.h"
#include "mc/client/renderer/chunks/RenderChunkBuilder.h"
#include "mc/client/renderer/game/LevelRendererCamera.h"
#include "mc/network/ClientNetworkSystem.h"
#include "mc/network/NetworkConnection.h"
#include "mc/network/NetworkPeer.h"
#include "mc/network/packet/StartGamePacket.h"
#include "mc/network/packet/StartGamePacketPayload.h"
#include "mc/profile/ProfilerLite.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/LevelSettings.h"

#include "data/DataStorage.h"

namespace minihud::data::ClientStats {

namespace {

std::mutex                 gMu;
std::string                gServerVersion;
std::string                gLevelName;
std::atomic<int>           gBuilds{0};
int                        gChunkUpdates = 0;
std::int64_t               gLastSecond   = 0;
float                      gPing         = -1;
std::atomic<std::uint64_t> gRendered{0};
std::atomic<std::uint64_t> gTerrain{0};
std::atomic<std::uint64_t> gActorQueue{0};
std::atomic<float>         gRenderDistance{0};
bool                       gHooked = false;

std::int64_t millis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

LL_TYPE_INSTANCE_HOOK(
    MiniHudStartGameHook,
    ll::memory::HookPriority::Normal,
    LegacyClientNetworkHandler,
    &LegacyClientNetworkHandler::$handle,
    void,
    ::NetworkIdentifier const& source,
    ::StartGamePacket const&   packet
) {
    {
        std::lock_guard lk(gMu);
        gServerVersion = packet.mServerVersion;
        gLevelName     = packet.mLevelName;
    }
    DataStorage::get().setLevelName(packet.mLevelName);
    origin(source, packet);
    // MiniHUD learns the world spawn from SPacketSpawnPosition; on Bedrock it
    // is part of the start game packet (y == 32767 means "top block").
    BlockPos const spawn = packet.mSettings->mDefaultSpawn;
    int const      y     = (spawn.y == 32767 || spawn.y == INT32_MIN) ? 64 : spawn.y;
    DataStorage::get().setWorldSpawn({spawn.x, y, spawn.z}, false);
    DataStorage::get().setSimulationDistance(packet.mSettings->mServerChunkTickRange);
}

// Java's RenderChunk.renderChunksUpdated counter.
LL_TYPE_INSTANCE_HOOK(
    MiniHudRenderChunkBuildHook,
    ll::memory::HookPriority::Normal,
    RenderChunkBuilder,
    &RenderChunkBuilder::build,
    void,
    ::RenderChunkGeometry&                                     renderChunkGeometry,
    bool                                                       transparentLeaves,
    ::BakedBlockLightType                                      lightingType,
    bool                                                       forExport,
    ::mce::framebuilder::FrameLightingModelCapabilities const& lightingModelCapabilities
) {
    origin(renderChunkGeometry, transparentLeaves, lightingType, forExport, lightingModelCapabilities);
    if (!forExport) ++gBuilds;
}

LL_TYPE_INSTANCE_HOOK(
    MiniHudLevelRendererCameraRenderHook,
    ll::memory::HookPriority::Normal,
    LevelRendererCamera,
    &LevelRendererCamera::$render,
    void,
    ::BaseActorRenderContext& baseEntityRenderContext,
    ::ViewRenderObject const& renderObj,
    ::IClientInstance&        ci
) {
    origin(baseEntityRenderContext, renderObj, ci);
    gRendered = static_cast<std::uint64_t>(mChunkQueueSize);
    std::uint64_t terrain = 0;
    auto const* queues    = reinterpret_cast<std::uint64_t const*>(&mTerrainChunkQueueSize);
    for (std::size_t i = 0; i < 3 * 17; ++i) terrain += queues[i];
    gTerrain        = terrain;
    gActorQueue     = mActorRenderQueue->keys().size();
    gRenderDistance = mRenderDistance;
}

bool install() {
    if (gHooked) return true;
    bool ok = MiniHudStartGameHook::hook() == 0;
    ok      = (MiniHudRenderChunkBuildHook::hook() == 0) && ok;
    ok      = (MiniHudLevelRendererCameraRenderHook::hook() == 0) && ok;
    gHooked = true;
    return ok;
}

void uninstall() {
    if (!gHooked) return;
    MiniHudStartGameHook::unhook();
    MiniHudRenderChunkBuildHook::unhook();
    MiniHudLevelRendererCameraRenderHook::unhook();
    gHooked = false;
}

void onFrame() {
    std::int64_t const now = millis();
    if (now - gLastSecond < 1000) return;
    gLastSecond   = now;
    gChunkUpdates = gBuilds.exchange(0);

    gPing = -1;
    if (ll::service::getServerInstance()) return; // the ping is useless in single player (MiniHUD)
    if (auto ci = ll::service::getClientInstance(); ci && ci->getLocalPlayer()) {
        auto& mg  = static_cast<MinecraftGame&>(ci->getMinecraftGame());
        auto& sys = mg.getClientNetworkSystem();
        std::lock_guard lk(*sys.mConnectionsMutex);
        for (auto const& c : *sys.mConnections) {
            if (!c) continue;
            auto peer = c->mPeer.get();
            if (!peer) continue;
            auto status = peer->getNetworkStatus();
            gPing       = static_cast<float>(status.mAveragePing->count());
            break;
        }
    }
}

void clear() {
    gBuilds       = 0;
    gChunkUpdates = 0;
    gPing         = -1;
}

Snapshot get() {
    Snapshot s;
    s.pingMs           = gPing;
    s.remoteTickMs     = ProfilerLite::gProfilerLiteInstance().mDebugRemoteServerTickTime;
    s.renderedChunks   = gRendered;
    s.terrainQueued    = gTerrain;
    s.chunkUpdates     = gChunkUpdates;
    s.renderDistance   = gRenderDistance;
    s.actorRenderQueue = gActorQueue;
    std::lock_guard lk(gMu);
    s.serverVersion = gServerVersion;
    s.levelName     = gLevelName;
    return s;
}

} // namespace minihud::data::ClientStats
