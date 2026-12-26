// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.config.Configs (maruohon/minihud, LGPL-3.0).
//
// Options that only make sense on Java Edition (chunk unload buckets, the
// dropped-chunks HashSet size, Carpet wool counters, vanilla debug renderer
// GL fixes, per-dimension world seeds, spawnable sub-chunk checks) are not
// part of this port; see docs/PORTING.md. Options marked "port:" are
// additions for Bedrock.
#pragma once

#include <string>
#include <vector>

#include "config/Options.h"

namespace minihud::config {

struct Category {
    std::string                 id;    // json key and tab id
    std::string                 title; // translation key
    std::vector<ConfigOption*>  options;
};

namespace Generic {
extern HotkeyedBooleanConfig INFO_LINES_RENDERING_TOGGLE;
extern HotkeyedBooleanConfig OVERLAYS_RENDERING_TOGGLE;

extern BooleanConfig BEACON_RANGE_AUTO_UPDATE;
extern IntegerConfig BLOCK_GRID_OVERLAY_RADIUS;
extern StringConfig  COORDINATE_FORMAT_STRING;
extern BooleanConfig COORDINATE_FORMAT_CUSTOMIZED;
extern BooleanConfig DEBUG_MESSAGES;
extern BooleanConfig LIGHT_LEVEL_AUTO_HEIGHT;
extern BooleanConfig LIGHT_LEVEL_COLLISION_CHECK;
extern BooleanConfig LIGHT_LEVEL_COLORED_NUMBERS;
extern DoubleConfig  LIGHT_LEVEL_MARKER_SIZE;
extern Vec2dConfig   LIGHT_LEVEL_NUMBER_OFFSET_BLOCK;
extern Vec2dConfig   LIGHT_LEVEL_NUMBER_OFFSET_SKY;
extern BooleanConfig LIGHT_LEVEL_NUMBER_ROTATION;
extern IntegerConfig LIGHT_LEVEL_RANGE;
extern BooleanConfig LIGHT_LEVEL_RENDER_THROUGH;
extern BooleanConfig LIGHT_LEVEL_SKIP_BLOCK_CHECK;
extern IntegerConfig LIGHT_LEVEL_THRESHOLD_DIM;
extern IntegerConfig LIGHT_LEVEL_THRESHOLD_SAFE;
extern BooleanConfig LIGHT_LEVEL_UNDER_WATER;
extern DoubleConfig  LIGHT_LEVEL_Z_OFFSET;
extern StringConfig  MC_TIME_FORMAT;
extern StringConfig  REAL_TIME_FORMAT;
extern BooleanConfig REQUIRE_SNEAK;
extern IntegerConfig SLIME_CHUNK_OVERLAY_RADIUS;
extern BooleanConfig SLIME_CHUNK_RENDER_THROUGH;
extern BooleanConfig SLIME_CHUNK_TOP_TO_PLAYER;
extern BooleanConfig STRUCTURES_RENDER_THROUGH;
extern BooleanConfig STRUCTURES_SPAWN_AREAS;
extern BooleanConfig STRUCTURES_RENDER_OUTLINES;
extern BooleanConfig STRUCTURES_RENDER_OUTLINES_WHITE;
extern IntegerConfig SPAWNABLE_COLUMNS_OVERLAY_RADIUS;
extern BooleanConfig SORT_LINES_BY_LENGTH;
extern BooleanConfig SORT_LINES_REVERSED;
extern BooleanConfig SPAWNER_POSITION_PRINT;
extern IntegerConfig TIME_DAY_DIVISOR;
extern IntegerConfig TIME_TOTAL_DIVISOR;

extern OptionConfig BLOCK_GRID_OVERLAY_MODE;
extern OptionConfig COPPER_AGING_MODE;
extern OptionConfig LIGHT_LEVEL_MARKER_MODE;
extern OptionConfig LIGHT_LEVEL_NUMBER_MODE;
extern OptionConfig LIGHT_LEVEL_MARKER_CONDITION;
extern OptionConfig LIGHT_LEVEL_NUMBER_CONDITION;

// port: the malilib info widget settings ("Info Lines HUD Settings")
extern DoubleConfig  HUD_SCALE;
extern ColorConfig   HUD_TEXT_COLOR;
extern ColorConfig   HUD_BACKGROUND_COLOR;
extern BooleanConfig HUD_BACKGROUND_ENABLED;
extern BooleanConfig HUD_TEXT_SHADOW;
extern IntegerConfig HUD_OFFSET_X;
extern IntegerConfig HUD_OFFSET_Y;
extern StringConfig  LANGUAGE;
// port: Bedrock specific
extern IntegerConfig RANDOM_TICKS_SIMULATION_DISTANCE;
extern IntegerConfig SPAWNER_SCAN_RADIUS;
extern IntegerConfig DEBUG_RENDERER_RADIUS;
// MiniHUD 1.21 (sakura-ryoko/minihud)
extern BooleanConfig BIOME_OVERLAY_FIXED;
extern IntegerConfig BIOME_OVERLAY_RANGE;
extern IntegerConfig BIOME_OVERLAY_RANGE_VERTICAL;
extern BooleanConfig BIOME_OVERLAY_SINGLE_COLOR;
extern BooleanConfig CONDUIT_RANGE_OVERLAY_RENDER_OUTLINES;
extern BooleanConfig CONDUIT_RANGE_OVERLAY_RENDER_THROUGH;
extern BooleanConfig VILLAGER_CONVERSION_TICKS;
extern BooleanConfig VILLAGER_OFFER_ENCHANTMENT_BOOKS;
extern BooleanConfig VILLAGER_OFFER_HIGHEST_LEVEL_ONLY;
extern BooleanConfig VILLAGER_OFFER_LOWEST_PRICE_NEARBY;
extern BooleanConfig VILLAGER_OFFER_PRICE_RANGE;
extern DoubleConfig  VILLAGER_OFFER_PRICE_THRESHOLD;
extern DoubleConfig  VILLAGER_TEXT_SCALE;
extern BooleanConfig VILLAGER_JOB_SITE_LINKS;
extern BooleanConfig VILLAGER_BED_LINKS;
extern BooleanConfig VILLAGER_LINK_COLORS;
extern OptionConfig  VILLAGER_LINK_MODE;
extern BooleanConfig VILLAGE_INFO_TEXT;
// MiniHUD 1.21: item tooltips and previews
extern BooleanConfig AXOLOTL_TOOLTIPS;
extern BooleanConfig BEE_TOOLTIPS;
extern BooleanConfig FOOD_TOOLTIPS;
extern BooleanConfig HONEY_TOOLTIPS;
extern BooleanConfig ITEM_MODEL_TOOLTIPS;
extern BooleanConfig ITEM_MODEL_TOOLTIPS_SHOW_VANILLA;
extern BooleanConfig LODESTONE_TOOLTIPS;
extern BooleanConfig SALMON_TOOLTIPS;
extern BooleanConfig SHULKER_BOX_PREVIEW;
extern BooleanConfig SHULKER_DISPLAY_BG_COLOR;
extern BooleanConfig SHULKER_DISPLAY_ENDER_CHEST;
extern BooleanConfig SHULKER_DISPLAY_REQUIRE_SHIFT;
extern BooleanConfig MAP_PREVIEW;
extern BooleanConfig MAP_PREVIEW_REQUIRE_SHIFT;
extern IntegerConfig MAP_PREVIEW_SIZE;
extern DoubleConfig  CONFIG_SCREEN_SCALE; // port: size of the MiniHUD screens
extern BooleanConfig INVENTORY_PREVIEW_ENABLED;
// MiniHUD 1.21: HUD and info line options
extern BooleanConfig HUD_DISPLAY_CHAT;
extern BooleanConfig HUD_DISPLAY_INVENTORY;
extern BooleanConfig HARNESS_HUD_LINES; // port: the lines of other mods (mod/HarnessLink.h)
extern OptionConfig  SPEED_UNITS;
extern StringConfig  BLOCK_POS_FORMAT;
extern OptionConfig  DATE_FORMAT_TYPE;
extern OptionConfig  DURATION_FORMAT_TYPE;
extern StringConfig  DURATION_FORMAT_STRING;
extern BooleanConfig BEACON_RANGE_CHECK_PRIMARY_EFFECT;
extern BooleanConfig ITEM_NBT_ENABLED;
} // namespace Generic

namespace Colors {
extern ColorConfig BEACON_RANGE_LVL1_OVERLAY_COLOR;
extern ColorConfig BEACON_RANGE_LVL2_OVERLAY_COLOR;
extern ColorConfig BEACON_RANGE_LVL3_OVERLAY_COLOR;
extern ColorConfig BEACON_RANGE_LVL4_OVERLAY_COLOR;
extern ColorConfig BLOCK_GRID_OVERLAY_COLOR;
extern ColorConfig HARDCODED_SPAWN_AREA_COLOR;
extern ColorConfig LIGHT_LEVEL_MARKER_BLOCK_LIT;
extern ColorConfig LIGHT_LEVEL_MARKER_DARK;
extern ColorConfig LIGHT_LEVEL_MARKER_DIM;
extern ColorConfig LIGHT_LEVEL_MARKER_LIT;
extern ColorConfig LIGHT_LEVEL_NUMBER_BLOCK_DARK;
extern ColorConfig LIGHT_LEVEL_NUMBER_BLOCK_DIM;
extern ColorConfig LIGHT_LEVEL_NUMBER_BLOCK_LIT;
extern ColorConfig LIGHT_LEVEL_NUMBER_SKY_DARK;
extern ColorConfig LIGHT_LEVEL_NUMBER_SKY_DIM;
extern ColorConfig LIGHT_LEVEL_NUMBER_SKY_LIT;
extern ColorConfig RANDOM_TICKS_FIXED_OVERLAY_COLOR;
extern ColorConfig RANDOM_TICKS_PLAYER_OVERLAY_COLOR;
extern ColorConfig REGION_OVERLAY_COLOR;
extern ColorConfig SHAPE_ADJUSTABLE_SPAWN_SPHERE;
extern ColorConfig SHAPE_BOX;
extern ColorConfig SHAPE_CAN_DESPAWN_SPHERE;
extern ColorConfig SHAPE_CAN_SPAWN_SPHERE;
extern ColorConfig SHAPE_CIRCLE;
extern ColorConfig SHAPE_CONE;
extern ColorConfig SHAPE_DESPAWN_SPHERE;
extern ColorConfig SHAPE_DIAMOND_PYRAMID;
extern ColorConfig SHAPE_LINE_BLOCKY;
extern ColorConfig SHAPE_OCTAGON_PYRAMID;
extern ColorConfig SHAPE_PYRAMID;
extern ColorConfig SHAPE_RHOMBUS;
extern ColorConfig SHAPE_SPHERE_BLOCKY;
extern ColorConfig SHAPE_SQUARE;
extern ColorConfig SLIME_CHUNKS_OVERLAY_COLOR;
extern ColorConfig SPAWNABLE_CHUNKS_FIXED;
extern ColorConfig VILLAGE_BOUNDS;
extern ColorConfig VILLAGE_POI_BED;
extern ColorConfig VILLAGE_POI_MEETING;
extern ColorConfig VILLAGE_POI_JOB_SITE;
extern ColorConfig SPAWNABLE_CHUNKS_PLAYER;
extern ColorConfig SPAWNABLE_COLUMNS_OVERLAY_COLOR;
extern ColorConfig SPAWNER_POSITIONS_OVERLAY_COLOR;
extern ColorConfig WATER_FALL_POSITIONS_OVERLAY_COLOR;
// port: the debug renderers that vanilla Java draws itself
extern ColorConfig DEBUG_COLLISION_BOX_COLOR;
extern ColorConfig DEBUG_HEIGHT_MAP_COLOR;
extern ColorConfig DEBUG_SOLID_FACE_COLOR;
extern ColorConfig DEBUG_WATER_COLOR;
extern ColorConfig DEBUG_LAVA_COLOR;
// MiniHUD 1.21 (sakura-ryoko/minihud)
extern ColorConfig CONDUIT_RANGE_OVERLAY_COLOR;
extern ColorConfig CONDUIT_RANGE_OUTLINES;
extern ColorConfig LIGHTNING_ROD_RANGE_OVERLAY_COLOR;
extern ColorConfig LIGHTNING_ROD_DAMAGE_ZONE_COLOR;
} // namespace Colors

namespace Hotkeys {
extern HotkeyConfig OPEN_CONFIG_GUI;
extern HotkeyConfig OPEN_SHAPE_EDITOR;
extern HotkeyConfig OPEN_SHAPE_MANAGER;
extern HotkeyConfig REQUIRED_KEY;
extern HotkeyConfig SET_DISTANCE_REFERENCE_POINT;
extern HotkeyConfig INVENTORY_PREVIEW;
extern HotkeyConfig MOVE_SHAPE_TO_PLAYER;
extern HotkeyConfig ITEM_NBT_KEY_PRETTY;
extern HotkeyConfig ITEM_NBT_KEY_STRING;
} // namespace Hotkeys

namespace Internal {
extern OptionConfig HUD_LOCATION;
extern DoubleConfig SLIME_CHUNKS_OVERLAY_TOP_Y;
} // namespace Internal

// All categories, in the order of malilib's config screen tabs.
std::vector<Category> const& categories();

// Every hotkey that the InputHandler must update.
std::vector<KeyBind*> allKeyBinds();

// Wires translation keys and callbacks (call once at startup).
void init();

} // namespace minihud::config
