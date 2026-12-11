// SPDX-License-Identifier: LGPL-3.0-only
// The server side data MiniHUD shows, shared by the client mod and the
// MiniHUD server mod (MiniHUD-Server, the Bedrock counterpart of Servux).
//
// The values are read from the server's world: in single player (or when
// hosting) the client mod reads the integrated server directly; on a
// dedicated server with MiniHUD-Server installed they come over the network
// (see common/Protocol.h). The query functions only use headers that exist
// in both the client and the server SDK.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "util/Geometry.h"

class Actor;
class Dimension;
class Level;
class LevelChunk;
class Player;

namespace minihud::common {

// --- server stats (TPS, mob counts, ...) -----------------------------------

enum MobCategory { MONSTER, CREATURE, WATER, AMBIENT, MOB_CATEGORY_COUNT };

struct StatsSnapshot {
    bool                                valid = false;
    double                              mspt  = 0;
    double                              tps   = 0;
    std::array<int, MOB_CATEGORY_COUNT> mobCounts{};
    std::size_t                         entityCount          = 0;
    std::size_t                         loadedChunks         = 0;
    float                               difficultyMultiplier = 0;
    std::int64_t                        time                 = 0;
    std::int64_t                        tick                 = 0;
};

// Bedrock entity type -> Java style spawn category, or -1.
[[nodiscard]] int mobCategoryOf(int actorType);
// The stats seen by the player (mob counts of its dimension).
[[nodiscard]] StatsSnapshot sampleStats(Level& level, Player& player);

// --- the looked-at block / entity and the player ---------------------------

struct TargetSnapshot {
    bool valid = false;
    // looked-at block
    std::optional<BPos> blockPos;
    int                 comparatorOutput = -1;
    int                 furnaceXp        = -1;
    int                 beeCount         = -1;
    // looked-at entity
    std::int64_t        entityId        = 0;
    int                 conversionTicks = -1;
    std::optional<BPos> homePos;
    int                 homeRadius  = -1;
    int                 pandaMain   = -1;
    int                 pandaHidden = -1;
    struct Effect {
        std::string name;
        int         amplifier;
        int         duration; // ticks, -1 = infinite
    };
    std::vector<Effect> effects;
    // copper golem oxidation (properties) and the remaining ticks of the
    // entity's minecraft:timer (copper golem aging, dolphin drying out)
    std::string        copperLevel;
    int                copperWaxed    = -1;
    std::int64_t       timerRemaining = -1;
    std::optional<int> dryingTicks;
    bool               driedOut         = false;
    int                targetXpLevel    = -1;
    float              targetXpProgress = 0;
    // player / world
    int sculkWarningLevel = -1;
    int rainTime          = -1;
    int lightningTime     = -1;
};

// `player` may be null (then only the world values are read).
[[nodiscard]] TargetSnapshot sampleTarget(Level& level, Actor* player, std::optional<BPos> block, std::int64_t entityId);

// --- structures and hardcoded spawn areas ----------------------------------

struct StructureBox {
    int  minX, minY, minZ, maxX, maxY, maxZ; // inclusive
    bool operator==(StructureBox const&) const = default;
};

struct StructureRecord {
    std::string               id;         // Bedrock structure id
    StructureBox              box;        // enclosing box
    std::vector<StructureBox> components; // pieces
};

struct StructureSet {
    std::vector<StructureRecord> structures;
    std::vector<BPos>            spawnAreas; // hardcoded spawn area spots
};

// Collects the structures touching the chunks. The same structure is seen
// from every chunk it touches, so entries are merged by (id, box).
class StructureCollector {
public:
    void addChunk(LevelChunk& chunk);
    // The structure starts cached by the world generator (server only).
    void addFeatures(Dimension& dim, StructureBox const& area);
    [[nodiscard]] StructureSet take();

private:
    void merge(std::string const& id, StructureBox const& full, std::vector<StructureBox> const& pieces);

    StructureSet mSet;
};

// Server side: the loaded chunks within `chunkRange` of the chunk, plus the
// cached structure starts.
[[nodiscard]] StructureSet collectStructures(Dimension& dim, int chunkX, int chunkZ, int chunkRange);

// --- villager trades / zombie villager cure time ---------------------------

struct BookOffer {
    int         enchant;
    int         level;
    int         maxLevel;
    bool        treasure;
    std::string name;     // the game's translation key ("enchantment.mending")
    int         emeralds; // -1 if not paid with emeralds
};

struct VillagerRecord {
    std::int64_t           uniqueId;
    DVec3                  pos; // server position (fallback)
    std::vector<BookOffer> books;
    int                    conversionTicks = -1;
    std::optional<BPos>    jobSite; // the claimed job site POI
};

[[nodiscard]] std::vector<VillagerRecord>
collectVillagers(Level& level, int dimension, DVec3 const& center, bool books, bool conversion);

// --- villages ---------------------------------------------------------------

enum class PoiKind : int { Bed = 0, MeetingArea = 1, Jobsite = 2 };

struct PoiRecord {
    PoiKind                   kind;
    BPos                      pos;
    int                       capacity = 0;
    std::string               name;   // POI type name ("bed", "bell", "minecraft:lectern"...)
    std::vector<std::int64_t> owners; // the dwellers that claimed it
};

struct VillageRecord {
    std::string            id;
    double                 minX, minY, minZ, maxX, maxY, maxZ; // Village::mBounds
    std::array<int, 4>     dwellers{}; // villagers, iron golems, hostiles, cats (DwellerRole)
    std::vector<PoiRecord> pois;       // claimed and unclaimed
    bool                   raid = false;
};

// Server thread: the villages of the dimension whose bounds come within
// `range` blocks (horizontally) of the position.
[[nodiscard]] std::vector<VillageRecord> collectVillages(Level& level, int dimension, DVec3 const& center, double range);

// --- JSON (the network form) -----------------------------------------------

[[nodiscard]] nlohmann::json toJson(StatsSnapshot const& s);
[[nodiscard]] StatsSnapshot  statsFromJson(nlohmann::json const& j);
[[nodiscard]] nlohmann::json toJson(TargetSnapshot const& s);
[[nodiscard]] TargetSnapshot targetFromJson(nlohmann::json const& j);
[[nodiscard]] nlohmann::json toJson(StructureSet const& s);
[[nodiscard]] StructureSet   structuresFromJson(nlohmann::json const& j);
[[nodiscard]] nlohmann::json toJson(std::vector<VillagerRecord> const& list);
[[nodiscard]] std::vector<VillagerRecord> villagersFromJson(nlohmann::json const& j);
[[nodiscard]] nlohmann::json toJson(std::vector<VillageRecord> const& list);
[[nodiscard]] std::vector<VillageRecord> villagesFromJson(nlohmann::json const& j);

} // namespace minihud::common
