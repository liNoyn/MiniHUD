// SPDX-License-Identifier: LGPL-3.0-only
#include "input/KeyBind.h"

#include <algorithm>

#include <nlohmann/json.hpp>

#include "input/KeyCodes.h"
#include "util/StringUtils.h"

namespace minihud {

namespace {

char const* actionName(KeyAction a) {
    switch (a) {
    case KeyAction::PRESS: return "press";
    case KeyAction::RELEASE: return "release";
    default: return "both";
    }
}

KeyAction actionFromName(std::string const& s, KeyAction fallback) {
    if (s == "press") return KeyAction::PRESS;
    if (s == "release") return KeyAction::RELEASE;
    if (s == "both") return KeyAction::BOTH;
    return fallback;
}

char const* contextName(KeyContext c) {
    switch (c) {
    case KeyContext::INGAME: return "ingame";
    case KeyContext::GUI: return "gui";
    default: return "any";
    }
}

KeyContext contextFromName(std::string const& s, KeyContext fallback) {
    if (s == "ingame") return KeyContext::INGAME;
    if (s == "gui") return KeyContext::GUI;
    if (s == "any") return KeyContext::ANY;
    return fallback;
}

std::vector<int> parseKeys(std::string const& s, bool& ok) {
    ok = true;
    std::vector<int> out;
    if (str::trim(s).empty()) return out;
    for (auto const& part : str::split(s, ',')) {
        auto vk = keys::fromName(part);
        if (!vk) {
            ok = false;
            return {};
        }
        if (std::find(out.begin(), out.end(), *vk) == out.end()) out.push_back(*vk);
    }
    return out;
}

} // namespace

nlohmann::json KeyBindSettings::toJson() const {
    return {
        {"context",          contextName(context)   },
        {"activate_on",      actionName(activateOn) },
        {"allow_empty",      allowEmpty             },
        {"allow_extra_keys", allowExtraKeys         },
        {"order_sensitive",  orderSensitive         },
        {"exclusive",        exclusive              },
        {"cancel",           cancel                 },
    };
}

void KeyBindSettings::fromJson(nlohmann::json const& j) {
    if (!j.is_object()) return;
    context        = contextFromName(j.value("context", std::string{}), context);
    activateOn     = actionFromName(j.value("activate_on", std::string{}), activateOn);
    allowEmpty     = j.value("allow_empty", allowEmpty);
    allowExtraKeys = j.value("allow_extra_keys", allowExtraKeys);
    orderSensitive = j.value("order_sensitive", orderSensitive);
    exclusive      = j.value("exclusive", exclusive);
    cancel         = j.value("cancel", cancel);
}

KeyBind::KeyBind(std::string defaultKeys, KeyBindSettings settings)
: mDefaultKeys(std::move(defaultKeys)),
  mSettings(settings),
  mDefaultSettings(settings) {
    bool ok = false;
    mKeys   = parseKeys(mDefaultKeys, ok);
}

std::string KeyBind::keysString() const {
    std::string out;
    for (std::size_t i = 0; i < mKeys.size(); ++i) {
        if (i) out += ",";
        out += keys::toName(mKeys[i]);
    }
    return out;
}

bool KeyBind::setKeysFromString(std::string const& s) {
    bool ok  = false;
    auto ks  = parseKeys(s, ok);
    if (!ok) return false;
    mKeys    = std::move(ks);
    mPressed = false;
    return true;
}

void KeyBind::setKeys(std::vector<int> keys) {
    mKeys    = std::move(keys);
    mPressed = false;
}

bool KeyBind::overlaps(KeyBind const& other) const {
    auto const &a = mKeys, &b = other.mKeys;
    if (&other == this || a.empty() || b.empty() || b.size() > a.size()) return false;
    auto const &s1 = mSettings, &s2 = other.mSettings;
    if (s1.context != KeyContext::ANY && s2.context != KeyContext::ANY && s1.context != s2.context) return false;
    if (s1.activateOn != KeyAction::BOTH && s2.activateOn != KeyAction::BOTH && s1.activateOn != s2.activateOn) return false;
    if (!s2.allowExtraKeys && b.size() < a.size() && a[0] != b[0]) return false;
    if (s1.orderSensitive && s2.orderSensitive) return std::search(a.begin(), a.end(), b.begin(), b.end()) != a.end();
    return std::all_of(b.begin(), b.end(), [&a](int k) { return std::find(a.begin(), a.end(), k) != a.end(); });
}

bool KeyBind::isModified() const {
    bool ok = false;
    return mKeys != parseKeys(mDefaultKeys, ok) || !(mSettings == mDefaultSettings);
}

void KeyBind::resetToDefault() {
    bool ok   = false;
    mKeys     = parseKeys(mDefaultKeys, ok);
    mSettings = mDefaultSettings;
    mPressed  = false;
}

bool KeyBind::isKeyBindHeld() const {
    if (mKeys.empty()) return mSettings.allowEmpty;
    return mPressed;
}

bool KeyBind::matches(std::vector<int> const& pressed) const {
    if (mKeys.empty()) return false;
    if (!mSettings.allowExtraKeys && pressed.size() != mKeys.size()) return false;
    if (pressed.size() < mKeys.size()) return false;
    if (mSettings.orderSensitive) {
        // The bound keys must appear in the given order (other keys may be
        // interleaved only when extra keys are allowed).
        std::size_t k = 0;
        for (int p : pressed) {
            if (k < mKeys.size() && p == mKeys[k]) ++k;
            else if (!mSettings.allowExtraKeys) return false;
        }
        return k == mKeys.size();
    }
    for (int k : mKeys) {
        if (std::find(pressed.begin(), pressed.end(), k) == pressed.end()) return false;
    }
    return true;
}

bool KeyBind::update(std::vector<int> const& pressed, int key, bool down, bool contextOk) {
    bool const wasPressed = mPressed;
    bool const isBound    = std::find(mKeys.begin(), mKeys.end(), key) != mKeys.end();

    if (!contextOk) {
        mPressed     = false;
        mInterrupted = false;
        return false;
    }

    if (mPressed && down && !isBound) mInterrupted = true;
    // While held, any change to the held set that keeps the combo is fine;
    // releasing any bound key ends the hold.
    if (!mPressed) {
        mPressed = down && isBound && key == mKeys.back() && matches(pressed);
        if (mPressed) mInterrupted = false;
        // Order-insensitive binds may complete with any of their keys.
        if (!mPressed && down && isBound && !mSettings.orderSensitive) mPressed = matches(pressed);
    } else if (!down && isBound) {
        mPressed = false;
    } else if (!mSettings.allowExtraKeys && !matches(pressed)) {
        mPressed = false;
        mInterrupted = true;
    }

    bool cancel = false;
    auto fire   = [&](KeyAction a) {
        bool handled = mCallback ? mCallback(a) : false;
        if (mSettings.cancel && (handled || !mCallback)) cancel = true;
    };

    if (!wasPressed && mPressed) {
        if (mSettings.activateOn == KeyAction::PRESS || mSettings.activateOn == KeyAction::BOTH) fire(KeyAction::PRESS);
        else if (mSettings.cancel) cancel = true; // swallow the press of a release-activated bind
    } else if (wasPressed && !mPressed && !down && isBound) {
        bool const allowed = !(mSettings.exclusive && mInterrupted);
        if (allowed && (mSettings.activateOn == KeyAction::RELEASE || mSettings.activateOn == KeyAction::BOTH)) fire(KeyAction::RELEASE);
        mInterrupted = false;
    }
    return cancel;
}

void KeyBind::reset() {
    mPressed     = false;
    mInterrupted = false;
}

nlohmann::json KeyBind::toJson() const {
    nlohmann::json j{
        {"keys", keysString()},
    };
    if (!(mSettings == mDefaultSettings)) j["settings"] = mSettings.toJson();
    return j;
}

void KeyBind::fromJson(nlohmann::json const& j) {
    if (j.is_string()) {
        setKeysFromString(j.get<std::string>());
        return;
    }
    if (!j.is_object()) return;
    if (j.contains("keys") && j["keys"].is_string()) setKeysFromString(j["keys"].get<std::string>());
    if (j.contains("settings")) mSettings.fromJson(j["settings"]);
}

} // namespace minihud
