// SPDX-License-Identifier: LGPL-3.0-only
#include "mod/HarnessLink.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <mutex>
#include <optional>

#include "harness/harness.hpp"
#include "harness/keys.h"

#include "config/ConfigStorage.h"
#include "config/Configs.h"
#include "gui/ConfigTabs.h"
#include "gui/GuiManager.h"
#include "input/InputHandler.h"
#include "input/KeyBind.h"
#include "input/KeyCodes.h"
#include "util/Lang.h"
#include "util/Log.h"
#include "util/StringUtils.h"

namespace minihud::harness_link {

namespace {

using config::ConfigOption;
using config::Kind;

struct SharedKey {
    std::string      name;
    KeyBind*         bind;
    std::vector<int> told; // the keys Harness knows
};

::harness::Client      gClient;
std::vector<SharedKey> gKeys;
std::vector<HudLine>   gLines;
std::uint64_t          gHudRevision = 0;
std::string            gLang; // the language of the labels
int                    gTicks = 0;
int                    gPressIn = 0; // frames until Item Scroller is asked, 0: not

constexpr char kItemScroller[] = "itemscroller:openconfiggui";

// Options are read and changed on the client thread. Other mods may ask from
// any thread, so changes wait for the next frame and texts are kept as copies.
std::mutex                                 gTextMutex;
std::map<ConfigOption const*, std::string> gTexts;

void keepText(ConfigOption const& option) {
    std::string     text = option.valueString();
    std::lock_guard lock(gTextMutex);
    gTexts[&option] = std::move(text);
}

template <class F>
bool onClient(F&& f) {
    return gClient.runOnMainThread([f = std::forward<F>(f)] {
        f();
        config::markDirty();
    }) == HARNESS_OK;
}

std::string pathOf(std::string const& category, ConfigOption const& option) {
    std::string out = str::toLower(category + "/" + option.getName());
    for (auto& c : out) {
        bool const ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-' || c == '/';
        if (!ok) c = '_';
    }
    return "minihud:" + out;
}

// Without the color codes, and told apart from the toggle of the same line.
std::string labelOf(std::string const& category, ConfigOption const& option) {
    std::string label = str::stripFormatting(option.getDisplayName());
    if (category != "InfoLineOrders") return label;
    if (auto const colon = label.find(':'); colon != std::string::npos) label = str::trim(label.substr(colon + 1)); // "Info: FPS"
    return tr("minihud.label.line_order", {label});
}

std::string commentOf(ConfigOption const& option) {
    std::string text = str::stripFormatting(option.getComment());
    for (std::size_t at = 0; (at = text.find("\\n", at)) != std::string::npos; ++at) text.replace(at, 2, "\n"); // as MiniHUD's texts write it
    return text;
}

std::string keyText(std::vector<int> const& keys) {
    std::string out;
    for (int vk : keys) {
        char name[16];
        if (!Harness_KeyNameOf(vk, name, sizeof(name))) continue;
        if (!out.empty()) out += ",";
        out += name;
    }
    return out;
}

std::optional<std::vector<int>> keysOf(std::string text) {
    std::vector<int> out;
    std::replace(text.begin(), text.end(), '+', ',');
    if (str::trim(text).empty()) return out;
    for (auto const& part : str::split(text, ',')) {
        std::string name = str::trim(part);
        for (auto& c : name) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        }
        int const vk = keys::normalize(Harness_KeyCodeOf(name.c_str(), name.size()));
        // only keys that the config file can hold
        if (vk == 0 || keys::fromName(keys::toName(vk)) != vk) return std::nullopt;
        if (std::find(out.begin(), out.end(), vk) == out.end()) out.push_back(vk);
    }
    return out;
}

void syncKey(SharedKey& key) {
    if (key.told == key.bind->keys()) return;
    key.told = key.bind->keys();
    (void)gClient.updateKey(key.name.c_str(), keyText(key.told).c_str());
}

void addKey(std::string const& category, ConfigOption const& option, KeyBind& bind) {
    std::function<void()> press;
    if (bind.hasCallback()) {
        press = [&bind] {
            (void)gClient.runOnMainThread([&bind] {
                bool const onTitle = &bind == &config::Hotkeys::OPEN_CONFIG_GUI.getKeyBind() && input::isOnTitle(); // from another mod's list
                if (!onTitle && bind.settings().context != KeyContext::ANY && (!input::isInGame() || gui::GuiManager::get().isOpen())) return;
                bind.trigger();
            });
        };
    }
    std::size_t const index = gKeys.size();
    auto              rebind = [index](char const* text) {
        auto keys = keysOf(text);
        return keys && onClient([index, keys = *keys] {
            if (index >= gKeys.size()) return;
            gKeys[index].bind->setKeys(keys);
            syncKey(gKeys[index]);
        });
    };
    std::uint32_t contexts = 0;
    if (bind.settings().context == KeyContext::INGAME) contexts = HARNESS_KEY_IN_GAME;
    if (bind.settings().context == KeyContext::GUI) contexts = HARNESS_KEY_IN_SCREEN;
    std::string const name  = pathOf(category, option);
    std::string const label = "MiniHUD: " + labelOf(category, option);
    if (gClient.addKey(name.c_str(), label.c_str(), keyText(bind.keys()).c_str(), std::move(press), rebind, contexts))
        gKeys.push_back({name, &bind, bind.keys()});
}

// The bundled languages, as on MiniHUD's own screen.
void addLanguage(std::string const& tab, std::string const& name, std::string const& label, std::string const& tip) {
    static std::vector<std::string> const codes{"auto", "en_US", "ja_JP", "zh_CN", "zh_TW", "ko_KR"};
    auto&                                 o = config::Generic::LANGUAGE;
    keepText(o);
    gClient.addEnum(
        name.c_str(), label.c_str(), {tr("minihud.gui.label.language_auto"), "English", "日本語", "简体中文", "繁體中文", "한국어"},
        [] {
            std::lock_guard lock(gTextMutex);
            auto const      it = std::find_if(codes.begin(), codes.end(), [](auto const& c) { return str::toLower(c) == str::toLower(gTexts[&o]); });
            return it == codes.end() ? std::int64_t{0} : static_cast<std::int64_t>(it - codes.begin());
        },
        [](std::int64_t v) {
            return onClient([v] {
                o.setValue(codes[static_cast<std::size_t>(v)]);
                keepText(o);
            });
        },
        tab.c_str(), tip.c_str()
    );
}

void addSetting(std::string const& tab, std::string const& category, ConfigOption& option) {
    std::string const name = pathOf(category, option), label = labelOf(category, option), tip = commentOf(option);
    if (&option == &config::Generic::LANGUAGE) {
        addLanguage(tab, name, label, tip);
        return;
    }
    switch (option.kind()) {
    case Kind::Boolean:
    case Kind::HotkeyedBoolean: {
        auto& o = static_cast<config::BooleanConfig&>(option);
        gClient.addToggle(
            name.c_str(), label.c_str(), [&o] { return o.getBooleanValue(); },
            [&o](bool v) { return onClient([&o, v] { o.setBooleanValue(v); }); }, tab.c_str(), tip.c_str()
        );
        break;
    }
    case Kind::Integer: {
        auto&      o       = static_cast<config::IntegerConfig&>(option);
        bool const bounded = o.getMin() != INT32_MIN && o.getMax() != INT32_MAX;
        gClient.addInt(
            name.c_str(), label.c_str(), bounded ? o.getMin() : 0, bounded ? o.getMax() : 0, [&o] { return std::int64_t{o.getIntegerValue()}; },
            [&o](std::int64_t v) {
                if (v < o.getMin() || v > o.getMax()) return false;
                return onClient([&o, v] { o.setIntegerValue(static_cast<int>(v)); });
            },
            tab.c_str(), tip.c_str()
        );
        break;
    }
    case Kind::Double: {
        auto&      o       = static_cast<config::DoubleConfig&>(option);
        bool const bounded = o.getMin() > -1e299 && o.getMax() < 1e299;
        gClient.addFloat(
            name.c_str(), label.c_str(), bounded ? o.getMin() : 0, bounded ? o.getMax() : 0, 0, [&o] { return o.getDoubleValue(); },
            [&o](double v) { return onClient([&o, v] { o.setDoubleValue(v); }); }, tab.c_str(), tip.c_str()
        );
        break;
    }
    case Kind::Option: {
        auto&                    o = static_cast<config::OptionConfig&>(option);
        std::vector<std::string> choices;
        for (auto const& v : o.values()) {
            std::string text = tr(v.translationKey);
            choices.push_back(text.empty() ? v.name : std::move(text));
        }
        gClient.addEnum(
            name.c_str(), label.c_str(), choices, [&o] { return std::int64_t{o.getIndex()}; },
            [&o](std::int64_t v) { return onClient([&o, v] { o.setIndex(static_cast<int>(v)); }); }, tab.c_str(), tip.c_str()
        );
        break;
    }
    case Kind::String:
    case Kind::Color:
    case Kind::Vec2:
        keepText(option);
        gClient.addString(
            name.c_str(), label.c_str(),
            [&option] {
                std::lock_guard lock(gTextMutex);
                return gTexts[&option];
            },
            [&option](char const* text) {
                return onClient([&option, value = std::string(text)] {
                    option.setValueFromString(value);
                    keepText(option);
                });
            },
            tab.c_str(), tip.c_str()
        );
        break;
    case Kind::Hotkey: break; // shared as a key
    }
}

} // namespace

void connect() {
    gLang = Lang::get().code();
    if (!gClient.connect("MiniHUD", MINIHUD_VERSION)) return;

    std::map<ConfigOption const*, std::string> categoryOf;
    for (auto const& category : config::categories()) {
        for (auto* option : category.options) {
            categoryOf.emplace(option, category.id);
            if (option->kind() == Kind::Hotkey) addKey(category.id, *option, static_cast<config::HotkeyConfig*>(option)->getKeyBind());
            if (option->kind() == Kind::HotkeyedBoolean)
                addKey(category.id, *option, static_cast<config::HotkeyedBooleanConfig*>(option)->getKeyBind());
        }
    }
    // The tabs of MiniHUD's own screen. The first shows everything again.
    auto const& tabs = gui::configTabs();
    for (std::size_t i = 1; i < tabs.size(); ++i) {
        for (auto const& row : tabs[i].rows) {
            auto it = categoryOf.find(row.option);
            if (it == categoryOf.end()) continue;
            addSetting(tr(tabs[i].titleKey), it->second, *row.option);
            categoryOf.erase(it); // on its first tab only
        }
    }
    gClient.setOnSave([] { (void)gClient.runOnMainThread([] { config::saveIfDirty(); }); });
    log::info("Connected to Harness ({} hotkeys)", gKeys.size());
}

void disconnect() {
    (void)gClient.close();
    gKeys.clear();
    gLines.clear();
    gHudRevision = 0;
}

void followLanguage() {
    if (!gClient || Lang::get().code() == gLang) return;
    disconnect();
    connect();
}

std::string itemScrollerKey() {
    if (!gClient) return {};
    for (auto const& key : gClient.readKeys()) {
        if (key.name == kItemScroller) return key.name;
    }
    return {};
}

void pressItemScroller() { gPressIn = 20; }

void onFrame() {
    if (gClient && gPressIn > 0 && --gPressIn == 0) (void)gClient.pressKey(kItemScroller);
}

void onClientTick() {
    if (!gClient || ++gTicks % 20 != 0) return;
    for (auto& key : gKeys) syncKey(key);
    std::lock_guard lock(gTextMutex);
    for (auto& [option, text] : gTexts) text = option->valueString();
}

std::vector<HudLine> const& hudLines() {
    if (!gClient) return gLines;
    auto const revision = gClient.hudRevision();
    if (revision == gHudRevision) return gLines;
    gHudRevision = revision;
    gLines.clear();
    for (auto const& line : gClient.readHud()) {
        for (auto const& text : str::split(line.text, '\n')) {
            if (!text.empty()) gLines.push_back({text, line.color});
        }
    }
    return gLines;
}

} // namespace minihud::harness_link
