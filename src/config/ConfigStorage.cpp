// SPDX-License-Identifier: LGPL-3.0-only
#include "config/ConfigStorage.h"

#include <fstream>

#include <nlohmann/json.hpp>

#include "config/Configs.h"
#include "util/Log.h"

namespace minihud::config {

namespace {

constexpr int         kConfigVersion = 2; // 2: "language" defaults to "auto"
std::filesystem::path gDir;
bool                  gDirty = false;

std::filesystem::path file() { return gDir / "minihud.json"; }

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
    if (root.value("config_version", 1) < 2 && Generic::LANGUAGE.getValue() == "en_US") Generic::LANGUAGE.resetToDefault();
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
