// SPDX-License-Identifier: LGPL-3.0-only
#include "config/ConfigStorage.h"

#include <fstream>
#include <string_view>

#include <nlohmann/json.hpp>

#include "config/Configs.h"
#include "util/Log.h"

namespace minihud::config {

namespace {

// 2: "language" defaults to "auto"
// 3: default colors of Java MiniHUD 1.21 (see kOldDefaults)
constexpr int         kConfigVersion = 3;
std::filesystem::path gDir;
bool                  gDirty = false;

std::filesystem::path file() { return gDir / "minihud.json"; }

struct OldDefault {
    std::string_view category, name, value;
};

// Defaults of config version 2 and older that have changed since. Every value
// is saved, so a file still holding one of these gets the new default; values
// changed by the user are kept. (The old slime chunk color was drawn with 1/6
// of its alpha, and would be a nearly opaque wall now.)
constexpr OldDefault kOldDefaults[]{
    {"Generic", "hudTextColor", "#FFFFFFFF"},
    {"Generic", "hudBackgroundColor", "#80505050"},
    {"Colors", "beaconRangeLvl1", "#20E060FF"},
    {"Colors", "beaconRangeLvl2", "#20FFB040"},
    {"Colors", "beaconRangeLvl3", "#20FFF040"},
    {"Colors", "lightLevelNumberBlockLit", "#FF209040"},
    {"Colors", "randomTicksFixed", "#40F9F225"},
    {"Colors", "randomTicksPlayer", "#4030FE73"},
    {"Colors", "regionFileBorders", "#40FF8019"},
    {"Colors", "slimeChunks", "#B020F020"},
    {"StructureColors", "mineshaft Main", "#30E0E000"},
    {"StructureColors", "mineshaft Components", "#30E0E000"},
    {"StructureColors", "pillagerOutpost Main", "#30A0A0A0"},
    {"StructureColors", "pillagerOutpost Components", "#30A0A0A0"},
    {"StructureColors", "ancientCity Main", "#30304060"},
    {"StructureColors", "ancientCity Components", "#30304060"},
    {"StructureColors", "bastionRemnant Main", "#30302020"},
    {"StructureColors", "bastionRemnant Components", "#30302020"},
    {"StructureColors", "ruinedPortal Main", "#30B030F0"},
    {"StructureColors", "ruinedPortal Components", "#30B030F0"},
    {"StructureColors", "shipwreck Main", "#30906030"},
    {"StructureColors", "shipwreck Components", "#30906030"},
    {"StructureColors", "oceanRuin Main", "#3030A0A0"},
    {"StructureColors", "oceanRuin Components", "#3030A0A0"},
    {"StructureColors", "buriedTreasure Main", "#30FFD700"},
    {"StructureColors", "buriedTreasure Components", "#30FFD700"},
    {"StructureColors", "trailRuins Main", "#30C08060"},
    {"StructureColors", "trailRuins Components", "#30C08060"},
    {"StructureColors", "trialChambers Main", "#30E08030"},
    {"StructureColors", "trialChambers Components", "#30E08030"},
    {"StructureColors", "unknown Main", "#30FFFFFF"},
    {"StructureColors", "unknown Components", "#30FFFFFF"},
};

void migrateOldDefaults() {
    for (auto const& cat : categories()) {
        for (auto* option : cat.options) {
            for (auto const& old : kOldDefaults) {
                if (old.category == cat.id && old.name == option->getName() && option->valueString() == old.value) {
                    option->resetToDefault();
                    break;
                }
            }
        }
    }
}

} // namespace

void setConfigDir(std::filesystem::path dir) { gDir = std::move(dir); }

std::filesystem::path const& configDir() { return gDir; }

void load() {
    std::ifstream in(file(), std::ios::binary);
    if (!in) return;
    auto root = nlohmann::json::parse(in, nullptr, false);
    if (!root.is_object()) {
        log::warn("Could not parse {}, using the defaults", file().string());
        return;
    }
    for (auto const& cat : categories()) {
        auto it = root.find(cat.id);
        if (it == root.end() || !it->is_object()) continue;
        for (auto* option : cat.options) {
            auto v = it->find(option->getName());
            if (v == it->end()) continue;
            try {
                option->fromJson(*v);
            } catch (std::exception const& e) {
                log::warn("Bad value for {}/{}: {}", cat.id, option->getName(), e.what());
            }
        }
    }
    // Version 1 saved the old "en_US" default: follow the game's language now.
    int const version = root.value("config_version", 1);
    if (version < 2 && Generic::LANGUAGE.getValue() == "en_US") Generic::LANGUAGE.resetToDefault();
    if (version < 3) migrateOldDefaults();
    if (version < kConfigVersion) gDirty = true; // write the new version
}

void save() {
    nlohmann::json root;
    root["config_version"] = kConfigVersion;
    for (auto const& cat : categories()) {
        auto& obj = root[cat.id];
        obj       = nlohmann::json::object();
        for (auto* option : cat.options) obj[option->getName()] = option->toJson();
    }
    std::error_code ec;
    std::filesystem::create_directories(gDir, ec);
    auto tmp = file();
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            log::error("Could not write {}", tmp.string());
            return;
        }
        out << root.dump(2) << '\n';
    }
    std::filesystem::rename(tmp, file(), ec);
    if (ec) log::error("Could not replace {}: {}", file().string(), ec.message());
    gDirty = false;
}

void markDirty() { gDirty = true; }

void saveIfDirty() {
    if (gDirty) save();
}

} // namespace minihud::config
