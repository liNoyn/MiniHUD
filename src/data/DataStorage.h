// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.data.DataStorage (maruohon/minihud, LGPL-3.0): the
// per-world state of the mod (distance reference point, block breaking
// speed, world spawn) plus the per-world save file that the shapes and the
// fixed-position renderers also store their data in.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "util/Geometry.h"

namespace minihud::data {

class DataStorage {
public:
    static DataStorage& get();

    bool install();
    void uninstall();

    // World lifecycle (MiniHUD's WorldLoadListener).
    void onWorldJoin();
    void onWorldLeave();
    [[nodiscard]] bool               isWorldLoaded() const { return mWorldLoaded; }
    [[nodiscard]] std::string const& worldId() const { return mWorldId; }

    // Called every client level tick.
    void onClientTick();
    [[nodiscard]] std::uint64_t clientTick() const { return mTick; }

    // Camera entity position at the last two ticks (Java's lastTickPos).
    [[nodiscard]] DVec3 const& currentTickPos() const { return mCurPos; }
    [[nodiscard]] DVec3 const& lastTickPos() const { return mPrevPos; }

    // Distance info line
    [[nodiscard]] DVec3 const& getDistanceReferencePoint() const { return mDistanceRef; }
    bool                       setDistanceReferencePoint();

    // Block breaking speed info line
    void                 onPlayerBlockBreak();
    [[nodiscard]] double getBlockBreakingSpeed() const;

    // World spawn (spawnable chunks overlay)
    [[nodiscard]] bool isWorldSpawnKnown() const { return mWorldSpawn.has_value(); }
    [[nodiscard]] BPos getWorldSpawn() const { return mWorldSpawn.value_or(BPos{}); }
    void               setWorldSpawn(BPos p, bool announce);

    // Level name reported by the server (StartGamePacket).
    void                             setLevelName(std::string name) { mLevelName = std::move(name); }
    [[nodiscard]] std::string const& levelName() const { return mLevelName; }

    // Simulation distance in chunks (StartGamePacket), 0 if unknown.
    void              setSimulationDistance(int chunks) { mSimulationDistance = chunks; }
    [[nodiscard]] int simulationDistance() const { return mSimulationDistance; }

    // Per-world file sections ("shapes", "renderers", ...).
    using ToJson   = std::function<nlohmann::json()>;
    using FromJson = std::function<void(nlohmann::json const&)>;
    using Clear    = std::function<void()>;
    void registerSection(std::string name, ToJson save, FromJson load, Clear clear);

    void saveWorldData();
    void markWorldDataDirty() { mWorldDirty = true; }
    void saveWorldDataIfDirty();

private:
    struct Section {
        std::string name;
        ToJson      save;
        FromJson    load;
        Clear       clear;
    };

    void                  loadWorldData();
    std::filesystem::path worldFile() const;

    std::vector<Section>  mSections;
    std::array<int, 100>  mBlockBreakCounter{};
    DVec3                 mDistanceRef{};
    std::optional<BPos>   mWorldSpawn;
    DVec3                 mCurPos{}, mPrevPos{};
    std::uint64_t         mTick        = 0;
    bool                  mWorldLoaded = false;
    bool                  mWorldDirty  = false;
    std::string           mWorldId;
    std::string           mLevelName;
    int                   mSimulationDistance = 0;
};

} // namespace minihud::data
