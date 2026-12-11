// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.config.InfoLineToggle, RendererToggle and StructureToggle
// (maruohon/minihud, LGPL-3.0).
#pragma once

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "config/Options.h"

namespace minihud {

// ---------------------------------------------------------------- info lines

enum class InfoLine {
    BIOME,
    BIOME_REG_NAME,
    BLOCK_BREAK_SPEED,
    BLOCK_ENTITIES,
    BLOCK_IN_CHUNK,
    BLOCK_POS,
    BLOCK_PROPS,
    CHUNK_POS,
    CHUNK_SECTIONS,
    CHUNK_SECTIONS_FULL,
    CHUNK_UPDATES,
    COORDINATES,
    DIFFICULTY,
    DIMENSION,
    DISTANCE,
    ENTITIES,
    ENTITIES_CLIENT_WORLD,
    ENTITY_REG_NAME,
    FPS,
    LIGHT_LEVEL,
    LOADED_CHUNKS_COUNT,
    LOOKING_AT_BLOCK,
    LOOKING_AT_BLOCK_CHUNK,
    LOOKING_AT_ENTITY,
    MEMORY_USAGE,
    MOB_CAPS,
    PARTICLE_COUNT,
    PING,
    PLAYER_FACING,
    PLAYER_PITCH_ROTATION,
    PLAYER_YAW_ROTATION,
    REGION_FILE,
    SERVER_TPS,
    SLIME_CHUNK,
    SPEED,
    SPEED_AXIS,
    TIME_REAL,
    TIME_DAY_MODULO,
    TIME_TOTAL_MODULO,
    TIME_WORLD,
    TIME_WORLD_FORMATTED,
    // MiniHUD 1.21 (sakura-ryoko/minihud)
    COORDINATES_SCALED,
    PLAYER_EXPERIENCE,
    SNEAKING,
    SPRINTING,
    SPEED_HV,
    SCULK_WARNING_LEVEL,
    WEATHER,
    BEE_COUNT,
    COMPARATOR_OUTPUT,
    HONEY_LEVEL,
    FURNACE_XP,
    LOOKING_AT_EFFECTS,
    LOOKING_AT_PLAYER_EXP,
    ZOMBIE_CONVERSION,
    HORSE_SPEED,
    HORSE_JUMP,
    HORSE_MAX_HEALTH,
    PANDA_GENE,
    ENTITY_VARIANT,
    ENTITY_HOME_POS,
    DOLPHIN_TREASURE,
    ENTITY_COPPER_AGING,
    GOAT_TYPE,
    COUNT
};

class InfoLineToggle {
public:
    InfoLineToggle(std::string name, bool def, int lineOrder, KeyBindSettings settings = KeyBindSettings::INGAME_DEFAULT());

    [[nodiscard]] bool               getBooleanValue() const { return mToggle.getBooleanValue(); }
    [[nodiscard]] int                getLineOrder() const { return mOrder.getIntegerValue(); }
    [[nodiscard]] std::string const& getName() const { return mToggle.getName(); }
    [[nodiscard]] std::string        getDisplayName() const { return mToggle.getDisplayName(); }

    config::BooleanConfig& getBooleanConfig() { return mToggle; }
    config::HotkeyConfig&  getHotkeyConfig() { return mHotkey; }
    config::IntegerConfig& getLineOrderConfig() { return mOrder; }

private:
    config::BooleanConfig mToggle;
    config::HotkeyConfig  mHotkey;
    config::IntegerConfig mOrder;
};

InfoLineToggle& infoLine(InfoLine type);
inline bool     isEnabled(InfoLine type) { return infoLine(type).getBooleanValue(); }

// ---------------------------------------------------------------- renderers

enum class Renderer {
    BEACON_RANGE,
    BLOCK_GRID,
    LIGHT_LEVEL,
    RANDOM_TICKS_FIXED,
    RANDOM_TICKS_PLAYER,
    REGION_FILE,
    SHAPE_RENDERER,
    SLIME_CHUNKS,
    SPAWNABLE_CHUNKS_FIXED,
    SPAWNABLE_CHUNKS_PLAYER,
    SPAWNABLE_COLUMN_HEIGHTS,
    SPAWNER_POSITIONS,
    STRUCTURE_BOUNDING_BOXES,
    WATER_FALLS,
    // MiniHUD 1.21 (sakura-ryoko/minihud) overlays
    BIOME_BORDER,
    CONDUIT_RANGE,
    LIGHTNING_ROD_RANGE,
    VILLAGER_INFO,
    VILLAGES, // Bedrock addition

    DEBUG_BLOCK_COLLISION_BOXES,
    DEBUG_BLOCK_SOLID_FACES,
    DEBUG_HEIGHT_MAP,
    DEBUG_WATER,
    // MiniHUD 1.21 debug renderers reproducible on the client
    DEBUG_CHUNK_BORDER,
    DEBUG_LAVA,
    DEBUG_BLOCK_LIGHT,
    DEBUG_SKY_LIGHT,
    DEBUG_ENTITY_HITBOXES,
    DEBUG_SUPPORTING_BLOCK,
    COUNT
};

class RendererToggle {
public:
    explicit RendererToggle(std::string name, KeyBindSettings settings = KeyBindSettings::INGAME_DEFAULT(), bool def = false);

    [[nodiscard]] bool               isRendererEnabled() const { return mToggle.getBooleanValue(); }
    [[nodiscard]] std::string const& getName() const { return mToggle.getName(); }
    [[nodiscard]] std::string        getDisplayName() const { return mToggle.getDisplayName(); }

    config::BooleanConfig& getBooleanConfig() { return mToggle; }
    config::HotkeyConfig&  getHotkeyConfig() { return mHotkey; }

private:
    config::BooleanConfig mToggle;
    config::HotkeyConfig  mHotkey;
};

RendererToggle& renderer(Renderer type);
inline bool     isEnabled(Renderer type) { return renderer(type).isRendererEnabled(); }

// ---------------------------------------------------------------- structures

// Java's list, plus the Bedrock structures the game exposes to mods
// (hardcoded spawn areas and the jigsaw "v2" structures).
enum class Structure {
    DESERT_PYRAMID,
    END_CITY,
    IGLOO,
    JUNGLE_TEMPLE,
    MANSION,
    MINESHAFT,
    OCEAN_MONUMENT,
    NETHER_FORTRESS,
    STRONGHOLD,
    VILLAGE,
    SWAMP_HUT,
    PILLAGER_OUTPOST,
    ANCIENT_CITY,
    BASTION_REMNANT,
    RUINED_PORTAL,
    SHIPWRECK,
    OCEAN_RUIN,
    BURIED_TREASURE,
    TRAIL_RUINS,
    TRIAL_CHAMBERS,
    UNKNOWN,
    COUNT
};

class StructureToggle {
public:
    StructureToggle(std::string name, std::string colorMain, std::string colorComponents);

    [[nodiscard]] bool               isEnabled() const { return mToggle.getBooleanValue(); }
    [[nodiscard]] std::string const& getName() const { return mToggle.getName(); }

    config::BooleanConfig& getBooleanConfig() { return mToggle; }
    config::HotkeyConfig&  getHotkeyConfig() { return mHotkey; }
    config::ColorConfig&   getColorMain() { return mColorMain; }
    config::ColorConfig&   getColorComponents() { return mColorComponents; }

private:
    config::BooleanConfig mToggle;
    config::HotkeyConfig  mHotkey;
    config::ColorConfig   mColorMain;
    config::ColorConfig   mColorComponents;
};

StructureToggle& structure(Structure type);

// Maps a Bedrock structure id ("minecraft:village_plains", "fortress", ...)
// to the toggle it belongs to.
Structure structureFromId(std::string const& id);

namespace toggles {
std::vector<config::ConfigOption*> infoToggleConfigs();
std::vector<config::ConfigOption*> infoHotkeyConfigs();
std::vector<config::ConfigOption*> infoLineOrderConfigs();
std::vector<config::ConfigOption*> rendererToggleConfigs();
std::vector<config::ConfigOption*> rendererHotkeyConfigs();
std::vector<config::ConfigOption*> structureToggleConfigs();
std::vector<config::ConfigOption*> structureHotkeyConfigs();
std::vector<config::ConfigOption*> structureColorConfigs();
std::vector<KeyBind*>              keyBinds();
} // namespace toggles

} // namespace minihud
