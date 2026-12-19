// SPDX-License-Identifier: LGPL-3.0-only
#include "config/Configs.h"

#include <climits>

#include "config/Toggles.h"
#include "config/Values.h"
#include "util/StringUtils.h"

namespace minihud::config {

namespace Generic {
HotkeyedBooleanConfig INFO_LINES_RENDERING_TOGGLE("infoLinesRendering", true, "H", KeyBindSettings::INGAME_RELEASE_EXCLUSIVE());
HotkeyedBooleanConfig OVERLAYS_RENDERING_TOGGLE("overlaysRendering", true, "");

BooleanConfig BEACON_RANGE_AUTO_UPDATE("beaconRangeAutoUpdate", false);
IntegerConfig BLOCK_GRID_OVERLAY_RADIUS("blockGridOverlayRadius", 16, 0, 64);
StringConfig  COORDINATE_FORMAT_STRING("coordinateFormat", "x: %.1f y: %.1f z: %.1f");
BooleanConfig COORDINATE_FORMAT_CUSTOMIZED("coordinateFormatCustomized", false);
BooleanConfig DEBUG_MESSAGES("debugMessages", false);
BooleanConfig LIGHT_LEVEL_AUTO_HEIGHT("lightLevelAutoHeight", false);
BooleanConfig LIGHT_LEVEL_COLLISION_CHECK("lightLevelCollisionCheck", false);
BooleanConfig LIGHT_LEVEL_COLORED_NUMBERS("lightLevelColoredNumbers", true);
DoubleConfig  LIGHT_LEVEL_MARKER_SIZE("lightLevelMarkerSize", 0.84, 0.0, 1.0);
Vec2dConfig   LIGHT_LEVEL_NUMBER_OFFSET_BLOCK("lightLevelNumberOffsetBlock", 0.24, 0.32, 0.0, 1.0);
Vec2dConfig   LIGHT_LEVEL_NUMBER_OFFSET_SKY("lightLevelNumberOffsetSky", 0.42, 0.56, 0.0, 1.0);
BooleanConfig LIGHT_LEVEL_NUMBER_ROTATION("lightLevelNumberRotation", true);
IntegerConfig LIGHT_LEVEL_RANGE("lightLevelRange", 24, 1, 64);
BooleanConfig LIGHT_LEVEL_RENDER_THROUGH("lightLevelRenderThrough", false);
BooleanConfig LIGHT_LEVEL_SKIP_BLOCK_CHECK("lightLevelSkipBlockCheck", false);
// sakura-ryoko/minihud: lightLevelThreshold became the dim and safe thresholds
// (1.18+: hostile mobs spawn at block light 0, like on Bedrock Edition).
IntegerConfig LIGHT_LEVEL_THRESHOLD_DIM("lightLevelThresholdDim", 0, 0, 15);
IntegerConfig LIGHT_LEVEL_THRESHOLD_SAFE("lightLevelThresholdSafe", 1, 0, 15);
BooleanConfig LIGHT_LEVEL_UNDER_WATER("lightLevelUnderWater", false);
DoubleConfig  LIGHT_LEVEL_Z_OFFSET("lightLevelZOffset", 0.005, 0.0, 1.0);
StringConfig  MC_TIME_FORMAT("mcTimeFormat", "MC time: (day {DAY}) {HOUR}:{MIN}:xx");
StringConfig  REAL_TIME_FORMAT("realTimeFormat", "yyyy-MM-dd HH:mm:ss");
BooleanConfig REQUIRE_SNEAK("requireSneak", false);
IntegerConfig SLIME_CHUNK_OVERLAY_RADIUS("slimeChunkOverlayRadius", -1, -1, 64);
BooleanConfig SLIME_CHUNK_RENDER_THROUGH("slimeChunkRenderThrough", false);
BooleanConfig SLIME_CHUNK_TOP_TO_PLAYER("slimeChunkTopToPlayer", true);
BooleanConfig STRUCTURES_RENDER_THROUGH("structuresRenderThrough", false);
// Bedrock: the hardcoded spawn areas with the structure overlay
BooleanConfig STRUCTURES_SPAWN_AREAS("structuresHardcodedSpawnAreas", true);
// Default on: maruohon/minihud always draws the edges.
BooleanConfig STRUCTURES_RENDER_OUTLINES("structuresRenderOutlines", true);
BooleanConfig STRUCTURES_RENDER_OUTLINES_WHITE("structuresRenderOutlinesWhite", false);
IntegerConfig SPAWNABLE_COLUMNS_OVERLAY_RADIUS("spawnableColumnHeightsOverlayRadius", 40, 0, 128);
BooleanConfig SORT_LINES_BY_LENGTH("sortLinesByLength", false);
BooleanConfig SORT_LINES_REVERSED("sortLinesReversed", false);
BooleanConfig SPAWNER_POSITION_PRINT("spawnerPositionPrint", false);
IntegerConfig TIME_DAY_DIVISOR("timeDayDivisor", 24000, 1, INT_MAX);
IntegerConfig TIME_TOTAL_DIVISOR("timeTotalDivisor", 24000, 1, INT_MAX);

OptionConfig COPPER_AGING_MODE(
    "copperAgingMode",
    {{"none", "minihud.label.copper_aging.none"},
     {"mc_time", "minihud.label.copper_aging.mc_time"},
     {"real_time", "minihud.label.copper_aging.real_time"},
     {"ticks", "minihud.label.copper_aging.ticks"},
     {"mc_real", "minihud.label.copper_aging.mc_real"},
     {"mc_ticks", "minihud.label.copper_aging.mc_ticks"},
     {"real_ticks", "minihud.label.copper_aging.real_ticks"},
     {"all", "minihud.label.copper_aging.all"}},
    1
);
OptionConfig BLOCK_GRID_OVERLAY_MODE("blockGridOverlayMode", blockGridModeValues(), static_cast<int>(BlockGridMode::ALL));
OptionConfig LIGHT_LEVEL_MARKER_MODE("lightLevelMarkers", lightLevelMarkerModeValues(), static_cast<int>(LightLevelMarkerMode::SQUARE));
OptionConfig LIGHT_LEVEL_NUMBER_MODE("lightLevelNumbers", lightLevelNumberModeValues(), static_cast<int>(LightLevelNumberMode::BLOCK));
OptionConfig LIGHT_LEVEL_MARKER_CONDITION(
    "lightLevelMarkerCondition",
    lightLevelRenderConditionValues(),
    static_cast<int>(LightLevelRenderCondition::SPAWNABLE)
);
OptionConfig LIGHT_LEVEL_NUMBER_CONDITION(
    "lightLevelNumberCondition",
    lightLevelRenderConditionValues(),
    static_cast<int>(LightLevelRenderCondition::ALWAYS)
);

DoubleConfig  HUD_SCALE("hudScale", 1.0, 0.1, 4.0);
ColorConfig   HUD_TEXT_COLOR("hudTextColor", "#FFE0E0E0");
ColorConfig   HUD_BACKGROUND_COLOR("hudBackgroundColor", "#A0505050");
BooleanConfig HUD_BACKGROUND_ENABLED("hudBackgroundEnabled", true);
BooleanConfig HUD_TEXT_SHADOW("hudTextShadow", false);
IntegerConfig HUD_OFFSET_X("hudOffsetX", 1, -4096, 4096);
IntegerConfig HUD_OFFSET_Y("hudOffsetY", 1, -4096, 4096);
StringConfig  LANGUAGE("language", "auto");
IntegerConfig RANDOM_TICKS_SIMULATION_DISTANCE("randomTicksSimulationDistance", -1, -1, 12);
IntegerConfig SPAWNER_SCAN_RADIUS("spawnerScanChunkRadius", 8, 1, 32);
IntegerConfig DEBUG_RENDERER_RADIUS("debugRendererRadius", 8, 1, 32);
BooleanConfig BIOME_OVERLAY_FIXED("biomeOverlayFixed", false);
IntegerConfig BIOME_OVERLAY_RANGE("biomeOverlayRange", 4, 0, 32);
IntegerConfig BIOME_OVERLAY_RANGE_VERTICAL("biomeOverlayRangeVertical", 0, 0, 32);
BooleanConfig BIOME_OVERLAY_SINGLE_COLOR("biomeOverlaySingleColor", true);
BooleanConfig CONDUIT_RANGE_OVERLAY_RENDER_OUTLINES("conduitRangeOverlayOutlines", false);
BooleanConfig CONDUIT_RANGE_OVERLAY_RENDER_THROUGH("conduitRangeOverlayThrough", false);
BooleanConfig VILLAGER_CONVERSION_TICKS("villagerConversionTicks", true);
BooleanConfig VILLAGER_OFFER_ENCHANTMENT_BOOKS("villagerOfferEnchantmentBooks", true);
BooleanConfig VILLAGER_OFFER_HIGHEST_LEVEL_ONLY("villagerOfferHighestLevelOnly", false);
BooleanConfig VILLAGER_OFFER_LOWEST_PRICE_NEARBY("villagerOfferLowestPriceNearby", false);
BooleanConfig VILLAGER_OFFER_PRICE_RANGE("villagerOfferPriceRange", true);
DoubleConfig  VILLAGER_OFFER_PRICE_THRESHOLD("villagerOfferPriceThreshold", 1.0, 0.0, 1.0);
DoubleConfig  VILLAGER_TEXT_SCALE("villagerTextScale", 2.0, 0.5, 5.0);
BooleanConfig VILLAGER_JOB_SITE_LINKS("villagerJobSiteLinks", true);
BooleanConfig VILLAGER_BED_LINKS("villagerBedLinks", false);
BooleanConfig VILLAGER_LINK_COLORS("villagerLinkColors", true);
OptionConfig  VILLAGER_LINK_MODE(
    "villagerLinkMode",
    {{"all", "minihud.label.villager_link_mode.all"},
     {"highlight", "minihud.label.villager_link_mode.highlight"},
     {"target", "minihud.label.villager_link_mode.target"}},
    1
);
BooleanConfig VILLAGE_INFO_TEXT("villageInfoText", true);
BooleanConfig AXOLOTL_TOOLTIPS("axolotlTooltips", false);
BooleanConfig BEE_TOOLTIPS("beeTooltips", false);
BooleanConfig FOOD_TOOLTIPS("foodTooltips", false);
BooleanConfig HONEY_TOOLTIPS("honeyTooltips", false);
BooleanConfig ITEM_MODEL_TOOLTIPS("itemModelTooltips", false);
BooleanConfig ITEM_MODEL_TOOLTIPS_SHOW_VANILLA("itemModelTooltipsShowVanilla", false);
BooleanConfig LODESTONE_TOOLTIPS("lodestoneTooltips", false);
BooleanConfig SALMON_TOOLTIPS("salmonTooltips", false);
BooleanConfig SHULKER_BOX_PREVIEW("shulkerBoxPreview", false);
BooleanConfig SHULKER_DISPLAY_BG_COLOR("shulkerDisplayBgColor", true);
BooleanConfig SHULKER_DISPLAY_ENDER_CHEST("shulkerDisplayEnderChest", false);
BooleanConfig SHULKER_DISPLAY_REQUIRE_SHIFT("shulkerDisplayRequireShift", true);
BooleanConfig MAP_PREVIEW("mapPreview", false);
BooleanConfig MAP_PREVIEW_REQUIRE_SHIFT("mapPreviewRequireShift", true);
IntegerConfig MAP_PREVIEW_SIZE("mapPreviewSize", 160, 16, 512);
// port: screen pixels per layout unit of the MiniHUD screens; 0 = from the
// window height (about the size of Item Scroller's screens)
DoubleConfig  CONFIG_SCREEN_SCALE("configScreenScale", 0.0, 0.0, 8.0);
OptionConfig  CONFIG_SCREEN_STYLE("configScreenStyle", uiStyleValues(), static_cast<int>(UiStyle::ORE_UI));
BooleanConfig INVENTORY_PREVIEW_ENABLED("inventoryPreviewEnabled", false);
BooleanConfig HUD_DISPLAY_CHAT("hudDisplayChat", true);
BooleanConfig HUD_DISPLAY_INVENTORY("hudDisplayInventory", false);
OptionConfig  SPEED_UNITS(
    "speedUnits",
    {{"mps", "minihud.label.speed_units.mps"},
     {"kmph", "minihud.label.speed_units.kmph"},
     {"fps", "minihud.label.speed_units.fps"},
     {"mph", "minihud.label.speed_units.mph"},
     {"c", "minihud.label.speed_units.c"},
     {"mach", "minihud.label.speed_units.mach"}},
    0
);
StringConfig  BLOCK_POS_FORMAT("blockPosFormat", "Block: %d, %d, %d");
// "formatted" (the default here) uses realTimeFormat, which is what this port
// always did; sakura's default is "regular".
OptionConfig  DATE_FORMAT_TYPE(
    "dateFormatType",
    {{"regular", "minihud.label.time_format.regular"},
     {"iso_local", "minihud.label.time_format.iso_local"},
     {"iso_offset", "minihud.label.time_format.iso_offset"},
     {"formatted", "minihud.label.time_format.formatted"},
     {"rfc1123", "minihud.label.time_format.rfc1123"},
     {"time_only", "minihud.label.time_format.time_only"},
     {"time_am_pm", "minihud.label.time_format.time_am_pm"},
     {"day_am_pm", "minihud.label.time_format.day_am_pm"},
     {"date_am_pm", "minihud.label.time_format.date_am_pm"},
     {"date_only", "minihud.label.time_format.date_only"}},
    3
);
// "classic" (the default here) is maruohon's "1h 02m 03s"; sakura's default is "pretty".
OptionConfig  DURATION_FORMAT_TYPE(
    "durationFormatType",
    {{"classic", "minihud.label.duration_format.classic"},
     {"regular", "minihud.label.duration_format.regular"},
     {"pretty", "minihud.label.duration_format.pretty"},
     {"iso_extended", "minihud.label.duration_format.iso_extended"},
     {"formatted", "minihud.label.duration_format.formatted"}},
    0
);
StringConfig  DURATION_FORMAT_STRING("durationFormatString", "HH:mm:ss.SSS");
BooleanConfig BEACON_RANGE_CHECK_PRIMARY_EFFECT("beaconRangeOverlayCheckPrimaryEffect", false);
BooleanConfig ITEM_NBT_ENABLED("itemNbtEnabled", false);
} // namespace Generic

namespace Colors {
ColorConfig BEACON_RANGE_LVL1_OVERLAY_COLOR("beaconRangeLvl1", "#30E060FF");
ColorConfig BEACON_RANGE_LVL2_OVERLAY_COLOR("beaconRangeLvl2", "#30FFB040");
ColorConfig BEACON_RANGE_LVL3_OVERLAY_COLOR("beaconRangeLvl3", "#30FFF040");
ColorConfig BEACON_RANGE_LVL4_OVERLAY_COLOR("beaconRangeLvl4", "#2060FF40");
ColorConfig BLOCK_GRID_OVERLAY_COLOR("blockGrid", "#80FFFFFF");
ColorConfig HARDCODED_SPAWN_AREA_COLOR("hardcodedSpawnAreaColor", "#60FF3030");
ColorConfig LIGHT_LEVEL_MARKER_BLOCK_LIT("lightLevelMarkerBlockLit", "#FF209040");
ColorConfig LIGHT_LEVEL_MARKER_DARK("lightLevelMarkerDark", "#FFFF4848");
ColorConfig LIGHT_LEVEL_MARKER_DIM("lightLevelMarkerDim", "#FFC0C040");
ColorConfig LIGHT_LEVEL_MARKER_LIT("lightLevelMarkerLit", "#FFFFFF33");
ColorConfig LIGHT_LEVEL_NUMBER_BLOCK_DARK("lightLevelNumberBlockDark", "#FFC03030");
ColorConfig LIGHT_LEVEL_NUMBER_BLOCK_DIM("lightLevelNumberBlockDim", "#FFC0C040");
ColorConfig LIGHT_LEVEL_NUMBER_BLOCK_LIT("lightLevelNumberBlockLit", "#FF20FF40");
ColorConfig LIGHT_LEVEL_NUMBER_SKY_DARK("lightLevelNumberSkyDark", "#FFFFF030");
ColorConfig LIGHT_LEVEL_NUMBER_SKY_DIM("lightLevelNumberSkyDim", "#FFC0C030");
ColorConfig LIGHT_LEVEL_NUMBER_SKY_LIT("lightLevelNumberSkyLit", "#FF40E0FF");
ColorConfig RANDOM_TICKS_FIXED_OVERLAY_COLOR("randomTicksFixed", "#30F9F225");
ColorConfig RANDOM_TICKS_PLAYER_OVERLAY_COLOR("randomTicksPlayer", "#3030FE73");
ColorConfig REGION_OVERLAY_COLOR("regionFileBorders", "#30FF8019");
ColorConfig SHAPE_ADJUSTABLE_SPAWN_SPHERE("shapeAdjustableSpawnSphere", "#6030B0B0");
ColorConfig SHAPE_BOX("shapeBox", "#6050A0A0");
ColorConfig SHAPE_CAN_DESPAWN_SPHERE("shapeCanDespawnSphere", "#60A04050");
ColorConfig SHAPE_CAN_SPAWN_SPHERE("shapeCanSpawnSphere", "#60A04050");
ColorConfig SHAPE_CIRCLE("shapeCircle", "#6030B0B0");
ColorConfig SHAPE_CONE("shapeCone", "#60FFAA00");
ColorConfig SHAPE_DESPAWN_SPHERE("shapeDespawnSphere", "#60A04050");
ColorConfig SHAPE_DIAMOND_PYRAMID("shapeDiamondPyramid", "#60B030B0");
ColorConfig SHAPE_LINE_BLOCKY("shapeLineBlocky", "#6030F0B0");
ColorConfig SHAPE_OCTAGON_PYRAMID("shapeOctagonPyramid", "#60FF5050");
ColorConfig SHAPE_PYRAMID("shapePyramid", "#6040FF40");
ColorConfig SHAPE_RHOMBUS("shapeRhombus", "#60B030B0");
ColorConfig SHAPE_SPHERE_BLOCKY("shapeSphereBlocky", "#6030B0B0");
ColorConfig SHAPE_SQUARE("shapeSquare", "#6030B0B0");
ColorConfig SLIME_CHUNKS_OVERLAY_COLOR("slimeChunks", "#3020F020");
ColorConfig SPAWNABLE_CHUNKS_FIXED("spawnableChunkFixed", "#40FF2090");
ColorConfig SPAWNABLE_CHUNKS_PLAYER("spawnableChunksPlayer", "#40FF3030");
ColorConfig SPAWNABLE_COLUMNS_OVERLAY_COLOR("spawnableColumnHeights", "#A0FF00FF");
ColorConfig SPAWNER_POSITIONS_OVERLAY_COLOR("spawnerPositions", "#40FF8019");
ColorConfig WATER_FALL_POSITIONS_OVERLAY_COLOR("waterFallPositions", "#40326BF3");
ColorConfig DEBUG_COLLISION_BOX_COLOR("debugCollisionBoxes", "#FF000000");
ColorConfig DEBUG_HEIGHT_MAP_COLOR("debugHeightMap", "#800080FF");
ColorConfig DEBUG_SOLID_FACE_COLOR("debugSolidFaces", "#60FF2020");
ColorConfig DEBUG_WATER_COLOR("debugWater", "#A04060FF");
ColorConfig DEBUG_LAVA_COLOR("debugLava", "#A0FF6000");
ColorConfig CONDUIT_RANGE_OVERLAY_COLOR("conduitRange", "#4030FFFF");
ColorConfig VILLAGE_BOUNDS("villageBounds", "#C0FFD040");
ColorConfig VILLAGE_POI_BED("villagePoiBed", "#FFFF5050");
ColorConfig VILLAGE_POI_MEETING("villagePoiMeeting", "#FFFFD700");
ColorConfig VILLAGE_POI_JOB_SITE("villagePoiJobSite", "#FF40C0FF");
ColorConfig CONDUIT_RANGE_OUTLINES("conduitRangeOutlines", "#80FFFFFF");
ColorConfig LIGHTNING_ROD_RANGE_OVERLAY_COLOR("lightningRodRange", "#6030C0FF");
ColorConfig LIGHTNING_ROD_DAMAGE_ZONE_COLOR("lightningRodDamageZone", "#60FF4040");
} // namespace Colors

namespace Hotkeys {
HotkeyConfig OPEN_CONFIG_GUI("openConfigGui", "H,C");
HotkeyConfig OPEN_SHAPE_EDITOR("openShapeEditor", "");
HotkeyConfig OPEN_SHAPE_MANAGER("openShapeManager", "");
HotkeyConfig REQUIRED_KEY("requiredKey", "", KeyBindSettings::INGAME_MODIFIER_EMPTY());
HotkeyConfig SET_DISTANCE_REFERENCE_POINT("setDistanceReferencePoint", "");
HotkeyConfig INVENTORY_PREVIEW("inventoryPreview", "LEFT_ALT", KeyBindSettings::INGAME_MODIFIER_EMPTY());
HotkeyConfig MOVE_SHAPE_TO_PLAYER("moveShapeToPlayer", "");
HotkeyConfig ITEM_NBT_KEY_PRETTY("itemNbtKeyPretty", "LEFT_ALT", KeyBindSettings::GUI_MODIFIER());
HotkeyConfig ITEM_NBT_KEY_STRING("itemNbtKeyString", "", KeyBindSettings::GUI_MODIFIER());
} // namespace Hotkeys

namespace Internal {
OptionConfig HUD_LOCATION("infoLinesHudLocation", screenLocationValues(), static_cast<int>(ScreenLocation::TOP_LEFT));
DoubleConfig SLIME_CHUNKS_OVERLAY_TOP_Y("slimeChunksOverlayTopY", 80);
} // namespace Internal

namespace {

void setKeys(ConfigOption& o, std::string const& prefix) {
    auto const lower = str::toLower(o.getName());
    o.setNameKey(prefix + ".name." + lower).setCommentKey(prefix + ".comment." + lower);
}

std::vector<Category> buildCategories() {
    using namespace Generic;
    std::vector<Category> list;
    list.push_back({"Generic",
                    "minihud.config.tab.generic",
                    {
                        &AXOLOTL_TOOLTIPS,
                        &BEACON_RANGE_AUTO_UPDATE,
                        &BEACON_RANGE_CHECK_PRIMARY_EFFECT,
                        &BEE_TOOLTIPS,
                        &BIOME_OVERLAY_FIXED,
                        &BIOME_OVERLAY_RANGE,
                        &BIOME_OVERLAY_RANGE_VERTICAL,
                        &BIOME_OVERLAY_SINGLE_COLOR,
                        &BLOCK_GRID_OVERLAY_MODE,
                        &BLOCK_GRID_OVERLAY_RADIUS,
                        &BLOCK_POS_FORMAT,
                        &CONDUIT_RANGE_OVERLAY_RENDER_OUTLINES,
                        &CONDUIT_RANGE_OVERLAY_RENDER_THROUGH,
                        &COORDINATE_FORMAT_CUSTOMIZED,
                        &COORDINATE_FORMAT_STRING,
                        &COPPER_AGING_MODE,
                        &DATE_FORMAT_TYPE,
                        &DEBUG_MESSAGES,
                        &DEBUG_RENDERER_RADIUS,
                        &CONFIG_SCREEN_SCALE,
                        &CONFIG_SCREEN_STYLE,
                        &DURATION_FORMAT_STRING,
                        &DURATION_FORMAT_TYPE,
                        &FOOD_TOOLTIPS,
                        &HONEY_TOOLTIPS,
                        &HUD_BACKGROUND_COLOR,
                        &HUD_BACKGROUND_ENABLED,
                        &HUD_DISPLAY_CHAT,
                        &HUD_DISPLAY_INVENTORY,
                        &HUD_OFFSET_X,
                        &HUD_OFFSET_Y,
                        &HUD_SCALE,
                        &HUD_TEXT_COLOR,
                        &HUD_TEXT_SHADOW,
                        &INFO_LINES_RENDERING_TOGGLE,
                        &INVENTORY_PREVIEW_ENABLED,
                        &ITEM_NBT_ENABLED,
                        &ITEM_MODEL_TOOLTIPS,
                        &ITEM_MODEL_TOOLTIPS_SHOW_VANILLA,
                        &LANGUAGE,
                        &LIGHT_LEVEL_AUTO_HEIGHT,
                        &LIGHT_LEVEL_COLLISION_CHECK,
                        &LIGHT_LEVEL_COLORED_NUMBERS,
                        &LIGHT_LEVEL_MARKER_CONDITION,
                        &LIGHT_LEVEL_MARKER_MODE,
                        &LIGHT_LEVEL_MARKER_SIZE,
                        &LIGHT_LEVEL_NUMBER_CONDITION,
                        &LIGHT_LEVEL_NUMBER_MODE,
                        &LIGHT_LEVEL_NUMBER_OFFSET_BLOCK,
                        &LIGHT_LEVEL_NUMBER_OFFSET_SKY,
                        &LIGHT_LEVEL_NUMBER_ROTATION,
                        &LIGHT_LEVEL_RANGE,
                        &LIGHT_LEVEL_RENDER_THROUGH,
                        &LIGHT_LEVEL_SKIP_BLOCK_CHECK,
                        &LIGHT_LEVEL_THRESHOLD_DIM,
                        &LIGHT_LEVEL_THRESHOLD_SAFE,
                        &LIGHT_LEVEL_UNDER_WATER,
                        &LIGHT_LEVEL_Z_OFFSET,
                        &LODESTONE_TOOLTIPS,
                        &MAP_PREVIEW,
                        &MAP_PREVIEW_REQUIRE_SHIFT,
                        &MAP_PREVIEW_SIZE,
                        &MC_TIME_FORMAT,
                        &OVERLAYS_RENDERING_TOGGLE,
                        &RANDOM_TICKS_SIMULATION_DISTANCE,
                        &REAL_TIME_FORMAT,
                        &REQUIRE_SNEAK,
                        &SALMON_TOOLTIPS,
                        &SHULKER_BOX_PREVIEW,
                        &SHULKER_DISPLAY_BG_COLOR,
                        &SHULKER_DISPLAY_ENDER_CHEST,
                        &SHULKER_DISPLAY_REQUIRE_SHIFT,
                        &SLIME_CHUNK_OVERLAY_RADIUS,
                        &SLIME_CHUNK_RENDER_THROUGH,
                        &SLIME_CHUNK_TOP_TO_PLAYER,
                        &SORT_LINES_BY_LENGTH,
                        &SORT_LINES_REVERSED,
                        &SPAWNABLE_COLUMNS_OVERLAY_RADIUS,
                        &SPAWNER_POSITION_PRINT,
                        &SPAWNER_SCAN_RADIUS,
                        &SPEED_UNITS,
                        &STRUCTURES_RENDER_OUTLINES,
                        &STRUCTURES_RENDER_OUTLINES_WHITE,
                        &STRUCTURES_RENDER_THROUGH,
                        &STRUCTURES_SPAWN_AREAS,
                        &TIME_DAY_DIVISOR,
                        &TIME_TOTAL_DIVISOR,
                        &VILLAGER_BED_LINKS,
                        &VILLAGER_CONVERSION_TICKS,
                        &VILLAGER_JOB_SITE_LINKS,
                        &VILLAGER_LINK_COLORS,
                        &VILLAGER_LINK_MODE,
                        &VILLAGER_OFFER_ENCHANTMENT_BOOKS,
                        &VILLAGER_OFFER_HIGHEST_LEVEL_ONLY,
                        &VILLAGER_OFFER_LOWEST_PRICE_NEARBY,
                        &VILLAGER_OFFER_PRICE_RANGE,
                        &VILLAGER_OFFER_PRICE_THRESHOLD,
                        &VILLAGER_TEXT_SCALE,
                        &VILLAGE_INFO_TEXT,
                    }});
    list.push_back({"Hotkeys",
                    "minihud.config.tab.hotkeys",
                    {
                        &Hotkeys::OPEN_CONFIG_GUI,
                        &Hotkeys::OPEN_SHAPE_EDITOR,
                        &Hotkeys::OPEN_SHAPE_MANAGER,
                        &Hotkeys::REQUIRED_KEY,
                        &Hotkeys::SET_DISTANCE_REFERENCE_POINT,
                        &Hotkeys::INVENTORY_PREVIEW,
                        &Hotkeys::MOVE_SHAPE_TO_PLAYER,
                        &Hotkeys::ITEM_NBT_KEY_PRETTY,
                        &Hotkeys::ITEM_NBT_KEY_STRING,
                    }});
    list.push_back({"Colors",
                    "minihud.config.tab.colors",
                    {
                        &Colors::BEACON_RANGE_LVL1_OVERLAY_COLOR,
                        &Colors::BEACON_RANGE_LVL2_OVERLAY_COLOR,
                        &Colors::BEACON_RANGE_LVL3_OVERLAY_COLOR,
                        &Colors::BEACON_RANGE_LVL4_OVERLAY_COLOR,
                        &Colors::BLOCK_GRID_OVERLAY_COLOR,
                        &Colors::CONDUIT_RANGE_OVERLAY_COLOR,
                        &Colors::CONDUIT_RANGE_OUTLINES,
                        &Colors::DEBUG_COLLISION_BOX_COLOR,
                        &Colors::DEBUG_HEIGHT_MAP_COLOR,
                        &Colors::DEBUG_SOLID_FACE_COLOR,
                        &Colors::DEBUG_WATER_COLOR,
                        &Colors::DEBUG_LAVA_COLOR,
                        &Colors::HARDCODED_SPAWN_AREA_COLOR,
                        &Colors::LIGHT_LEVEL_MARKER_BLOCK_LIT,
                        &Colors::LIGHT_LEVEL_MARKER_DARK,
                        &Colors::LIGHT_LEVEL_MARKER_DIM,
                        &Colors::LIGHT_LEVEL_MARKER_LIT,
                        &Colors::LIGHT_LEVEL_NUMBER_BLOCK_DARK,
                        &Colors::LIGHT_LEVEL_NUMBER_BLOCK_DIM,
                        &Colors::LIGHT_LEVEL_NUMBER_BLOCK_LIT,
                        &Colors::LIGHT_LEVEL_NUMBER_SKY_DARK,
                        &Colors::LIGHT_LEVEL_NUMBER_SKY_DIM,
                        &Colors::LIGHT_LEVEL_NUMBER_SKY_LIT,
                        &Colors::LIGHTNING_ROD_DAMAGE_ZONE_COLOR,
                        &Colors::LIGHTNING_ROD_RANGE_OVERLAY_COLOR,
                        &Colors::RANDOM_TICKS_FIXED_OVERLAY_COLOR,
                        &Colors::RANDOM_TICKS_PLAYER_OVERLAY_COLOR,
                        &Colors::REGION_OVERLAY_COLOR,
                        &Colors::SHAPE_ADJUSTABLE_SPAWN_SPHERE,
                        &Colors::SHAPE_BOX,
                        &Colors::SHAPE_CAN_DESPAWN_SPHERE,
                        &Colors::SHAPE_CAN_SPAWN_SPHERE,
                        &Colors::SHAPE_CIRCLE,
                        &Colors::SHAPE_CONE,
                        &Colors::SHAPE_DESPAWN_SPHERE,
                        &Colors::SHAPE_DIAMOND_PYRAMID,
                        &Colors::SHAPE_LINE_BLOCKY,
                        &Colors::SHAPE_OCTAGON_PYRAMID,
                        &Colors::SHAPE_PYRAMID,
                        &Colors::SHAPE_RHOMBUS,
                        &Colors::SHAPE_SPHERE_BLOCKY,
                        &Colors::SHAPE_SQUARE,
                        &Colors::SLIME_CHUNKS_OVERLAY_COLOR,
                        &Colors::SPAWNABLE_CHUNKS_FIXED,
                        &Colors::SPAWNABLE_CHUNKS_PLAYER,
                        &Colors::SPAWNABLE_COLUMNS_OVERLAY_COLOR,
                        &Colors::SPAWNER_POSITIONS_OVERLAY_COLOR,
                        &Colors::WATER_FALL_POSITIONS_OVERLAY_COLOR,
                        &Colors::VILLAGE_BOUNDS,
                        &Colors::VILLAGE_POI_BED,
                        &Colors::VILLAGE_POI_MEETING,
                        &Colors::VILLAGE_POI_JOB_SITE,
                    }});
    list.push_back({"InfoToggles", "minihud.config.tab.info_toggles", toggles::infoToggleConfigs()});
    list.push_back({"InfoHotkeys", "minihud.config.tab.info_hotkeys", toggles::infoHotkeyConfigs()});
    list.push_back({"InfoLineOrders", "minihud.config.tab.info_line_orders", toggles::infoLineOrderConfigs()});
    list.push_back({"Internal",
                    "minihud.config.tab.internal",
                    {
                        &Internal::HUD_LOCATION,
                        &Internal::SLIME_CHUNKS_OVERLAY_TOP_Y,
                    }});
    list.push_back({"RendererToggles", "minihud.config.tab.renderer_toggles", toggles::rendererToggleConfigs()});
    list.push_back({"RendererHotkeys", "minihud.config.tab.renderer_hotkeys", toggles::rendererHotkeyConfigs()});
    list.push_back({"StructureToggles", "minihud.config.tab.structure_toggles", toggles::structureToggleConfigs()});
    list.push_back({"StructureHotkeys", "minihud.config.tab.structure_hotkeys", toggles::structureHotkeyConfigs()});
    list.push_back({"StructureColors", "minihud.config.tab.structure_colors", toggles::structureColorConfigs()});
    return list;
}

} // namespace

std::vector<Category> const& categories() {
    static std::vector<Category> list = buildCategories();
    return list;
}

std::vector<KeyBind*> allKeyBinds() {
    std::vector<KeyBind*> v{
        &Generic::INFO_LINES_RENDERING_TOGGLE.getKeyBind(),
        &Generic::OVERLAYS_RENDERING_TOGGLE.getKeyBind(),
        &Hotkeys::OPEN_CONFIG_GUI.getKeyBind(),
        &Hotkeys::OPEN_SHAPE_EDITOR.getKeyBind(),
        &Hotkeys::OPEN_SHAPE_MANAGER.getKeyBind(),
        &Hotkeys::REQUIRED_KEY.getKeyBind(),
        &Hotkeys::SET_DISTANCE_REFERENCE_POINT.getKeyBind(),
        &Hotkeys::INVENTORY_PREVIEW.getKeyBind(),
        &Hotkeys::MOVE_SHAPE_TO_PLAYER.getKeyBind(),
        &Hotkeys::ITEM_NBT_KEY_PRETTY.getKeyBind(),
        &Hotkeys::ITEM_NBT_KEY_STRING.getKeyBind(),
    };
    for (auto* k : toggles::keyBinds()) v.push_back(k);
    return v;
}

void init() {
    static bool done = false;
    if (done) return;
    done = true;
    for (auto const& cat : categories()) {
        if (cat.id == "Generic" || cat.id == "Internal") {
            for (auto* o : cat.options) setKeys(*o, "minihud.config");
        } else if (cat.id == "Colors") {
            for (auto* o : cat.options) setKeys(*o, "minihud.config");
        } else if (cat.id == "Hotkeys") {
            for (auto* o : cat.options) setKeys(*o, "minihud.hotkey");
        }
    }
}

} // namespace minihud::config
