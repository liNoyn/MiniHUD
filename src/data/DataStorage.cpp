// SPDX-License-Identifier: LGPL-3.0-only
#include "data/DataStorage.h"

#include <fstream>
#include <numeric>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/world/gamemode/GameMode.h"
#include "mc/world/level/BlockPos.h"

#include "config/ConfigStorage.h"
#include "gui/MessageOverlay.h"
#include "util/Lang.h"
#include "util/Log.h"
#include "util/StringUtils.h"

namespace minihud::data {

namespace {

bool gHooked = false;

std::string sanitize(std::string s) {
    for (char& c : s) {
        if (c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' || c == '*'
            || static_cast<unsigned char>(c) < 0x20) {
            c = '_';
        }
    }
    while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back();
    if (s.empty()) s = "world";
    return s;
}

} // namespace

// MiniHUD counts the blocks the player breaks (ClientPlayerInteractionManager
// mixin); on Bedrock the client side GameMode of the local player does the
// same job.
LL_TYPE_INSTANCE_HOOK(
    MiniHudDestroyBlockHook,
    ll::memory::HookPriority::Normal,
    GameMode,
    &GameMode::$destroyBlock,
    bool,
    ::BlockPos const& pos,
    uchar             face
) {
    bool const result = origin(pos, face);
    if (result) {
        auto ci = ll::service::getClientInstance();
        if (ci && static_cast<Player*>(ci->getLocalPlayer()) == &mPlayer) DataStorage::get().onPlayerBlockBreak();
    }
    return result;
}

DataStorage& DataStorage::get() {
    static DataStorage instance;
    return instance;
}

bool DataStorage::install() {
    if (!gHooked) gHooked = MiniHudDestroyBlockHook::hook() == 0;
    return gHooked;
}

void DataStorage::uninstall() {
    if (gHooked) MiniHudDestroyBlockHook::unhook();
    gHooked = false;
}

void DataStorage::registerSection(std::string name, ToJson save, FromJson load, Clear clear) {
    mSections.push_back({std::move(name), std::move(save), std::move(load), std::move(clear)});
}

void DataStorage::onWorldJoin() {
    bool const integrated = static_cast<bool>(ll::service::getServerInstance());
    mWorldId              = std::string(integrated ? "sp_" : "mp_") + sanitize(mLevelName);
    mWorldLoaded          = true;
    mBlockBreakCounter.fill(0);
    mDistanceRef = {};
    mTick        = 0;
    for (auto& s : mSections) {
        if (s.clear) s.clear();
    }
    loadWorldData();
    if (auto ci = ll::service::getClientInstance(); ci && ci->getLocalPlayer()) {
        Vec3 const p = ci->getLocalPlayer()->getFeetPos();
        mCurPos = mPrevPos = {p.x, p.y, p.z};
    }
}

void DataStorage::onWorldLeave() {
    if (!mWorldLoaded) return;
    saveWorldData();
    mWorldLoaded = false;
    for (auto& s : mSections) {
        if (s.clear) s.clear();
    }
    mWorldSpawn.reset();
}

void DataStorage::onClientTick() {
    ++mTick;
    // MiniHUD's clearBlockBreakCounter(): the slot of the current tick starts at zero.
    mBlockBreakCounter[mTick % mBlockBreakCounter.size()] = 0;
    if (auto ci = ll::service::getClientInstance(); ci && ci->getLocalPlayer()) {
        Vec3 const p = ci->getLocalPlayer()->getFeetPos();
        mPrevPos     = mCurPos;
        mCurPos      = {p.x, p.y, p.z};
    }
}

bool DataStorage::setDistanceReferencePoint() {
    auto ci = ll::service::getClientInstance();
    if (!ci || !ci->getLocalPlayer()) return false;
    Vec3 const p = ci->getLocalPlayer()->getFeetPos();
    mDistanceRef = {p.x, p.y, p.z};
    gui::MessageOverlay::get().add(
        tr("minihud.message.info.distance_reference_point_set",
           {str::sprintf("%.2f", mDistanceRef.x), str::sprintf("%.2f", mDistanceRef.y), str::sprintf("%.2f", mDistanceRef.z)}),
        3000
    );
    markWorldDataDirty();
    return true;
}

void DataStorage::onPlayerBlockBreak() { ++mBlockBreakCounter[mTick % mBlockBreakCounter.size()]; }

double DataStorage::getBlockBreakingSpeed() const {
    // MiscUtils.intAverage(counter) * 20
    double const sum = std::accumulate(mBlockBreakCounter.begin(), mBlockBreakCounter.end(), 0.0);
    return sum / static_cast<double>(mBlockBreakCounter.size()) * 20.0;
}

void DataStorage::setWorldSpawn(BPos p, bool announce) {
    mWorldSpawn = p;
    if (!announce) return;
    gui::MessageOverlay::get().add(
        tr("minihud.message.info.spawn_set", {std::to_string(p.x) + ", " + std::to_string(p.y) + ", " + std::to_string(p.z)}),
        3000
    );
}

std::filesystem::path DataStorage::worldFile() const { return config::configDir() / "worlds" / (mWorldId + ".json"); }

void DataStorage::loadWorldData() {
    std::ifstream in(worldFile(), std::ios::binary);
    if (!in) return;
    auto root = nlohmann::json::parse(in, nullptr, false);
    if (!root.is_object()) {
        log::warn("Could not parse {}", worldFile().string());
        return;
    }
    try {
        if (auto it = root.find("distance_pos"); it != root.end() && it->is_array() && it->size() == 3) {
            mDistanceRef = {(*it)[0].get<double>(), (*it)[1].get<double>(), (*it)[2].get<double>()};
        }
    } catch (std::exception const& e) {
        log::warn("Bad data in {}: {}", worldFile().string(), e.what());
    }
    for (auto& s : mSections) {
        auto it = root.find(s.name);
        if (it == root.end() || !s.load) continue;
        try {
            s.load(*it);
        } catch (std::exception const& e) {
            log::warn("Bad '{}' data in {}: {}", s.name, worldFile().string(), e.what());
        }
    }
    mWorldDirty = false;
}

void DataStorage::saveWorldData() {
    if (!mWorldLoaded || mWorldId.empty()) return;
    nlohmann::json root;
    root["distance_pos"] = {mDistanceRef.x, mDistanceRef.y, mDistanceRef.z};
    for (auto& s : mSections) {
        if (s.save) root[s.name] = s.save();
    }
    std::error_code ec;
    std::filesystem::create_directories(worldFile().parent_path(), ec);
    auto tmp = worldFile();
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            log::error("Could not write {}", tmp.string());
            return;
        }
        out << root.dump(2) << '\n';
    }
    std::filesystem::rename(tmp, worldFile(), ec);
    if (ec) log::error("Could not replace {}: {}", worldFile().string(), ec.message());
    mWorldDirty = false;
}

void DataStorage::saveWorldDataIfDirty() {
    if (mWorldDirty) saveWorldData();
}

} // namespace minihud::data
