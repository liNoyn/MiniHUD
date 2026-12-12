// SPDX-License-Identifier: LGPL-3.0-only
#include "config/Toggles.h"

#include <array>

#include "util/StringUtils.h"

namespace minihud {

using namespace config;

// ---------------------------------------------------------------- info lines

InfoLineToggle::InfoLineToggle(std::string name, bool def, int lineOrder, KeyBindSettings settings)
: mToggle(name, def),
  mHotkey(name, "", settings),
  mOrder(name, lineOrder) {
    auto const lower      = str::toLower(name);
    auto const nameKey    = "minihud.info_line.name." + lower;
    auto const commentKey = "minihud.info_line.comment." + lower;
    mToggle.setNameKey(nameKey).setCommentKey(commentKey);
    mHotkey.setNameKey(nameKey).setCommentKey(commentKey);
    mOrder.setNameKey(nameKey).setCommentKey(commentKey);
    mHotkey.getKeyBind().setCallback(toggleWithMessage(mToggle));
}

namespace {

std::array<InfoLineToggle, static_cast<std::size_t>(InfoLine::COUNT)>& infoLines() {
    // Same names, defaults and line orders as MiniHUD.
    static std::array<InfoLineToggle, static_cast<std::size_t>(InfoLine::COUNT)> lines{{
        {"infoBiomeName", false, 19},
        {"infoBiomeRegistryName", false, 20},
        {"infoBlockBreakSpeed", false, 6},
        {"infoBlockEntities", false, 32},
        {"infoBlockInChunk", false, 28},
        {"infoBlockPosition", false, 6},
        {"infoBlockProperties", false, 27},
        {"infoChunkPosition", false, 7},
        {"infoChunkSections", false, 14},
        {"infoChunkSectionsLine", false, 15},
        {"infoChunkUpdates", false, 16},
        {"infoCoordinates", true, 4},
        {"infoDifficulty", false, 18},
        {"infoDimensionId", false, 5},
        {"infoDistance", false, 33},
        {"infoEntities", false, 21},
        {"infoEntitiesClientWorld", false, 22},
        {"infoEntityRegistryName", false, 24},
        {"infoFPS", false, 0},
        {"infoLightLevel", false, 10},
        {"infoLoadedChunksCount", false, 31},
        {"infoLookingAtBlock", false, 25},
        {"infoLookingAtBlockInChunk", false, 26},
        {"infoLookingAtEntity", false, 23},
        {"infoMemoryUsage", false, 0},
        {"infoMobCaps", false, 40},
        {"infoParticleCount", false, 17},
        {"infoPing", false, 36},
        {"infoPlayerFacing", true, 8},
        {"infoPlayerPitchRotation", false, 12},
        {"infoPlayerYawRotation", false, 11},
        {"infoRegionFile", false, 29},
        {"infoServerTPS", false, 9},
        {"infoSlimeChunk", false, 22},
        {"infoSpeed", false, 13},
        {"infoSpeedAxis", false, 13},
        {"infoTimeIRL", true, 1},
        {"infoTimeDayModulo", false, 35},
        {"infoTimeTotalModulo", false, 34},
        {"infoTimeWorld", false, 2},
        {"infoWorldTimeFormatted", false, 3},
        // MiniHUD 1.21 (sakura-ryoko/minihud)
        {"infoCoordinatesScaled", false, 4},
        {"infoPlayerExperience", false, 41},
        {"infoSneaking", false, 42},
        {"infoSprinting", false, 42},
        {"infoSpeedHV", false, 13},
        {"infoSculkWarningLevel", false, 43},
        {"infoWeather", false, 44},
        {"infoBeeCount", false, 45},
        {"infoComparatorOutput", false, 46},
        {"infoHoneyLevel", false, 47},
        {"infoFurnaceXp", false, 48},
        {"infoLookingAtEffects", false, 49},
        {"infoLookingAtPlayerExp", false, 50},
        {"infoZombieConversion", false, 51},
        {"infoHorseSpeed", false, 52},
        {"infoHorseJump", false, 53},
        {"infoHorseMaxHealth", false, 54},
        {"infoPandaGene", false, 55},
        {"infoEntityVariant", false, 56},
        {"infoEntityHomePos", false, 57},
        {"infoDolphinTreasure", false, 58},
        {"infoEntityCopperAging", false, 59},
        {"infoGoatType", false, 60},
    }};
    return lines;
}

} // namespace

InfoLineToggle& infoLine(InfoLine type) { return infoLines()[static_cast<std::size_t>(type)]; }

// ---------------------------------------------------------------- renderers

RendererToggle::RendererToggle(std::string name, KeyBindSettings settings, bool def) : mToggle(name, def), mHotkey(name, "", settings) {
    auto const lower      = str::toLower(name);
    auto const nameKey    = "minihud.renderer_toggle.name." + lower;
    auto const commentKey = "minihud.renderer_toggle.comment." + lower;
    mToggle.setNameKey(nameKey).setCommentKey(commentKey);
    mHotkey.setNameKey(nameKey).setCommentKey(commentKey);
    mHotkey.getKeyBind().setCallback(toggleWithMessage(mToggle));
}

namespace {

std::array<RendererToggle, static_cast<std::size_t>(Renderer::COUNT)>& renderers() {
    static std::array<RendererToggle, static_cast<std::size_t>(Renderer::COUNT)> list{{
        RendererToggle{"beaconRange"},
        RendererToggle{"blockGrid"},
        RendererToggle{"lightLevel"},
        RendererToggle{"randomTicksFixed"},
        RendererToggle{"randomTicksPlayer"},
        RendererToggle{"regionFile"},
        RendererToggle{"shapeRenderer"},
        RendererToggle{"slimeChunks", KeyBindSettings::INGAME_BOTH()},
        RendererToggle{"spawnableChunksFixed"},
        RendererToggle{"spawnableChunksPlayer"},
        RendererToggle{"spawnableColumnHeights"},
        RendererToggle{"spawnerPositions"},
        RendererToggle{"structureMainToggle"},
        RendererToggle{"waterFalls"},
        RendererToggle{"overlayBiomeBorder"},
        RendererToggle{"overlayConduitRange"},
        RendererToggle{"overlayLightningRodRange"},
        RendererToggle{"overlayVillagerInfo", KeyBindSettings::INGAME_DEFAULT(), true},
        RendererToggle{"overlayVillages"},
        RendererToggle{"debugBlockCollisionBoxes"},
        RendererToggle{"debugBlockSolidFaces"},
        RendererToggle{"debugHeightMap"},
        RendererToggle{"debugWater"},
        RendererToggle{"debugChunkBorder"},
        RendererToggle{"debugLavaEnabled"},
        RendererToggle{"debugBlockLightEnabled"},
        RendererToggle{"debugSkyLightEnabled"},
        RendererToggle{"debugEntityHitboxes"},
        RendererToggle{"debugSupportingBlock"},
    }};
    return list;
}

} // namespace

RendererToggle& renderer(Renderer type) { return renderers()[static_cast<std::size_t>(type)]; }

// ---------------------------------------------------------------- structures

StructureToggle::StructureToggle(std::string name, std::string colorMain, std::string colorComponents)
: mToggle(name, false),
  mHotkey(name, ""),
  mColorMain(name + " Main", colorMain),
  mColorComponents(name + " Components", colorComponents) {
    auto const lower      = str::toLower(name);
    auto const nameKey    = "minihud.structure_toggle.name." + lower;
    auto const commentKey = "minihud.structure_toggle.comment." + lower;
    mToggle.setNameKey(nameKey).setCommentKey(commentKey);
    mHotkey.setNameKey(nameKey).setCommentKey(commentKey);
    mColorMain.setNameKey("minihud.structure_toggle.color.main." + lower);
    mColorComponents.setNameKey("minihud.structure_toggle.color.components." + lower);
    mHotkey.getKeyBind().setCallback(toggleWithMessage(mToggle));
}

namespace {

std::array<StructureToggle, static_cast<std::size_t>(Structure::COUNT)>& structures() {
    static std::array<StructureToggle, static_cast<std::size_t>(Structure::COUNT)> list{{
        {"desertPyramid", "#30FFFF00", "#30FFFF00"},
        {"endCity", "#30EB07EB", "#30EB07EB"},
        {"igloo", "#300FAFE4", "#300FAFE4"},
        {"jungleTemple", "#3099FF00", "#3099FF00"},
        {"mansion", "#30FF6500", "#30FF6500"},
        {"mineshaft", "#30F8D650", "#30F8D650"},
        {"oceanMonument", "#3029E6EF", "#3029E6EF"},
        {"netherFortress", "#30FC381D", "#30FC381D"},
        {"stronghold", "#30009999", "#30009999"},
        {"village", "#3054CB4E", "#3054CB4E"},
        {"swampHut", "#30BE1DFC", "#300099FF"},
        // port: Bedrock / newer structures (colors from sakura-ryoko/minihud 1.21)
        {"pillagerOutpost", "#300FAD83", "#300FAD83"},
        {"ancientCity", "#30D10AE6", "#30D506C9"},
        {"bastionRemnant", "#302171F5", "#302171F5"},
        {"ruinedPortal", "#309F03D3", "#309F03D3"},
        {"shipwreck", "#30EB1995", "#30EB1995"},
        {"oceanRuin", "#300FAD83", "#300FAD83"},
        {"buriedTreasure", "#302298E6", "#302298E6"},
        {"trailRuins", "#307F5AFF", "#307F5AFF"},
        {"trialChambers", "#3099664E", "#30CC8868"},
        {"unknown", "#50FFFFFF", "#50FFFFFF"},
    }};
    return list;
}

} // namespace

StructureToggle& structure(Structure type) { return structures()[static_cast<std::size_t>(type)]; }

Structure structureFromId(std::string const& rawId) {
    std::string id = str::toLower(rawId);
    if (auto p = id.find(':'); p != std::string::npos) id = id.substr(p + 1);
    auto has = [&](char const* s) { return id.find(s) != std::string::npos; };
    if (has("village")) return Structure::VILLAGE;
    if (has("fortress")) return Structure::NETHER_FORTRESS;
    if (has("monument")) return Structure::OCEAN_MONUMENT;
    if (has("witch") || has("swamp")) return Structure::SWAMP_HUT;
    if (has("pillager") || has("outpost")) return Structure::PILLAGER_OUTPOST;
    if (has("desert_pyramid") || has("desert_temple")) return Structure::DESERT_PYRAMID;
    if (has("jungle")) return Structure::JUNGLE_TEMPLE;
    if (has("igloo")) return Structure::IGLOO;
    if (has("mansion")) return Structure::MANSION;
    if (has("mineshaft")) return Structure::MINESHAFT;
    if (has("stronghold")) return Structure::STRONGHOLD;
    if (has("end_city") || has("endcity")) return Structure::END_CITY;
    if (has("ancient_city")) return Structure::ANCIENT_CITY;
    if (has("bastion")) return Structure::BASTION_REMNANT;
    if (has("ruined_portal")) return Structure::RUINED_PORTAL;
    if (has("shipwreck")) return Structure::SHIPWRECK;
    if (has("buried_treasure")) return Structure::BURIED_TREASURE;
    if (has("trail_ruins")) return Structure::TRAIL_RUINS;
    if (has("ocean_ruin") || has("ruins")) return Structure::OCEAN_RUIN; // Bedrock: minecraft:ruins
    if (has("trial_chamber")) return Structure::TRIAL_CHAMBERS;
    return Structure::UNKNOWN;
}

namespace toggles {

std::vector<ConfigOption*> infoToggleConfigs() {
    std::vector<ConfigOption*> v;
    for (auto& t : infoLines()) v.push_back(&t.getBooleanConfig());
    return v;
}
std::vector<ConfigOption*> infoHotkeyConfigs() {
    std::vector<ConfigOption*> v;
    for (auto& t : infoLines()) v.push_back(&t.getHotkeyConfig());
    return v;
}
std::vector<ConfigOption*> infoLineOrderConfigs() {
    std::vector<ConfigOption*> v;
    for (auto& t : infoLines()) v.push_back(&t.getLineOrderConfig());
    return v;
}
std::vector<ConfigOption*> rendererToggleConfigs() {
    std::vector<ConfigOption*> v;
    for (auto& t : renderers()) v.push_back(&t.getBooleanConfig());
    return v;
}
std::vector<ConfigOption*> rendererHotkeyConfigs() {
    std::vector<ConfigOption*> v;
    for (auto& t : renderers()) v.push_back(&t.getHotkeyConfig());
    return v;
}
std::vector<ConfigOption*> structureToggleConfigs() {
    std::vector<ConfigOption*> v;
    for (auto& t : structures()) v.push_back(&t.getBooleanConfig());
    return v;
}
std::vector<ConfigOption*> structureHotkeyConfigs() {
    std::vector<ConfigOption*> v;
    for (auto& t : structures()) v.push_back(&t.getHotkeyConfig());
    return v;
}
std::vector<ConfigOption*> structureColorConfigs() {
    std::vector<ConfigOption*> v;
    for (auto& t : structures()) {
        v.push_back(&t.getColorMain());
        v.push_back(&t.getColorComponents());
    }
    return v;
}
std::vector<KeyBind*> keyBinds() {
    std::vector<KeyBind*> v;
    for (auto& t : infoLines()) v.push_back(&t.getHotkeyConfig().getKeyBind());
    for (auto& t : renderers()) v.push_back(&t.getHotkeyConfig().getKeyBind());
    for (auto& t : structures()) v.push_back(&t.getHotkeyConfig().getKeyBind());
    return v;
}

} // namespace toggles

} // namespace minihud
