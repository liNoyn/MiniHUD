// SPDX-License-Identifier: LGPL-3.0-only
#include "util/Lang.h"

#include <fstream>

#include <nlohmann/json.hpp>

#include "util/StringUtils.h"

#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"

namespace minihud {

namespace {

std::unordered_map<std::string, std::string> readFile(std::filesystem::path const& file) {
    std::unordered_map<std::string, std::string> out;
    std::ifstream                                in(file, std::ios::binary);
    if (!in) return out;
    auto json = nlohmann::json::parse(in, nullptr, false);
    if (!json.is_object()) return out;
    for (auto const& [k, v] : json.items()) {
        if (v.is_string()) out.emplace(k, v.get<std::string>());
    }
    return out;
}

} // namespace

Lang& Lang::get() {
    static Lang instance;
    return instance;
}

void Lang::load(std::filesystem::path const& dir, std::string const& code) {
    mDir      = dir;
    mFallback = readFile(dir / "en_US.json");
    // Strings added by the port (malilib's own strings, Bedrock specific lines).
    for (auto& [k, v] : readFile(dir / "en_US.port.json")) mFallback.insert_or_assign(k, v);
    setCode(code);
}

std::string Lang::resolve(std::string const& setting) const {
    if (!setting.empty() && str::toLower(setting) != "auto") return setting;
    // The game's I18n isn't set up yet while the mods load; refresh() asks
    // again from the client tick.
    if (!mGameReady) return "en_US";
    // The game's language ("ja_JP", "zh_TW", ...); the bundled languages
    // are English, Japanese, Chinese (simplified / traditional) and Korean,
    // others use English.
    std::string game;
    try {
        game = getI18n().getCurrentLanguage()->mCode;
    } catch (...) {
    }
    game = str::toLower(game);
    if (game.starts_with("ja")) return "ja_JP";
    if (game.starts_with("ko")) return "ko_KR";
    if (game == "zh_tw" || game == "zh_hk" || game == "zh_mo" || game.starts_with("zh_hant")) return "zh_TW";
    if (game.starts_with("zh")) return "zh_CN";
    return "en_US";
}

void Lang::setCode(std::string const& setting) {
    mSetting           = setting;
    std::string const code = resolve(setting);
    auto              t    = std::make_shared<Tables>();
    t->code                = code;
    if (code != "en_US") {
        t->current = readFile(mDir / (code + ".json"));
        for (auto& [k, v] : readFile(mDir / (code + ".port.json"))) t->current.insert_or_assign(k, v);
    }
    std::lock_guard lock(mMutex);
    mTables = std::move(t);
}

void Lang::refresh(std::string const& setting) {
    mGameReady = true;
    if (setting != mSetting || resolve(setting) != tables()->code) setCode(setting);
}

std::shared_ptr<Lang::Tables const> Lang::tables() const {
    std::lock_guard lock(mMutex);
    return mTables;
}

std::string Lang::code() const { return tables()->code; }

bool Lang::has(std::string_view key) const {
    std::string k(key);
    return tables()->current.contains(k) || mFallback.contains(k);
}

std::string Lang::translate(std::string_view key) const {
    std::string k(key);
    auto const  t = tables();
    if (auto it = t->current.find(k); it != t->current.end()) return it->second;
    if (auto it = mFallback.find(k); it != mFallback.end()) return it->second;
    return k;
}

std::string Lang::translate(std::string_view key, std::vector<std::string> const& args) const {
    return str::substitute(translate(key), args);
}

} // namespace minihud
