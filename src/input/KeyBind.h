// SPDX-License-Identifier: LGPL-3.0-only
// A C++ port of malilib's multi-key keybinds (malilib.input.KeyBindImpl /
// KeyBindSettings, LGPL-3.0): ordered key combinations such as "H,C" with
// per-bind activation, context, exclusivity and cancel settings.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

namespace minihud {

enum class KeyAction { PRESS, RELEASE, BOTH };
enum class KeyContext { INGAME, GUI, ANY };

struct KeyBindSettings {
    KeyContext context        = KeyContext::INGAME;
    KeyAction  activateOn     = KeyAction::PRESS;
    bool       allowEmpty     = false;
    bool       allowExtraKeys = false;
    bool       orderSensitive = true;
    bool       exclusive      = false;
    bool       cancel         = true;

    bool operator==(KeyBindSettings const&) const = default;

    static KeyBindSettings INGAME_DEFAULT() { return {}; }
    static KeyBindSettings INGAME_RELEASE_EXCLUSIVE() {
        KeyBindSettings s;
        s.activateOn = KeyAction::RELEASE;
        s.exclusive  = true;
        return s;
    }
    static KeyBindSettings INGAME_BOTH() {
        KeyBindSettings s;
        s.activateOn = KeyAction::BOTH;
        return s;
    }
    static KeyBindSettings INGAME_MODIFIER_EMPTY() {
        KeyBindSettings s;
        s.allowEmpty     = true;
        s.allowExtraKeys = true;
        s.cancel         = false;
        return s;
    }
    static KeyBindSettings GUI_MODIFIER() {
        KeyBindSettings s;
        s.context        = KeyContext::GUI;
        s.allowExtraKeys = true;
        s.cancel         = false;
        return s;
    }

    [[nodiscard]] nlohmann::json toJson() const;
    void                         fromJson(nlohmann::json const& j);
};

class KeyBind {
public:
    // Returns true if the action did something (used for event cancelling).
    using Callback = std::function<bool(KeyAction)>;

    KeyBind(std::string defaultKeys, KeyBindSettings settings);

    [[nodiscard]] std::vector<int> const& keys() const { return mKeys; }
    [[nodiscard]] std::string             keysString() const;
    [[nodiscard]] std::string const&      defaultKeysString() const { return mDefaultKeys; }
    bool                                  setKeysFromString(std::string const& s);
    void                                  setKeys(std::vector<int> keys);
    void                                  clearKeys() { mKeys.clear(); }

    [[nodiscard]] KeyBindSettings const& settings() const { return mSettings; }
    [[nodiscard]] KeyBindSettings const& defaultSettings() const { return mDefaultSettings; }
    void                                 setSettings(KeyBindSettings s) { mSettings = s; }

    void setCallback(Callback cb) { mCallback = std::move(cb); }
    [[nodiscard]] bool hasCallback() const { return static_cast<bool>(mCallback); }
    // Does what a press of the keys does.
    void trigger() {
        if (mCallback) mCallback(KeyAction::PRESS);
    }

    [[nodiscard]] bool isModified() const;
    void               resetToDefault();
    // malilib KeybindMulti.overlaps: pressing this bind's keys also matches `other`.
    [[nodiscard]] bool overlaps(KeyBind const& other) const;

    // True while the combination is held (and, for an empty bind with allowEmpty, always).
    [[nodiscard]] bool isKeyBindHeld() const;

    // Called by the InputHandler for each key event. `pressed` is the ordered
    // list of currently held keys (after the event). Returns true when the
    // event should be cancelled.
    bool update(std::vector<int> const& pressed, int key, bool down, bool contextOk);

    // Forgets the held state (world exit, screen change).
    void reset();

    [[nodiscard]] nlohmann::json toJson() const;
    void                         fromJson(nlohmann::json const& j);

private:
    [[nodiscard]] bool matches(std::vector<int> const& pressed) const;

    std::string      mDefaultKeys;
    std::vector<int> mKeys;
    KeyBindSettings  mSettings;
    KeyBindSettings  mDefaultSettings;
    Callback         mCallback;
    bool             mPressed       = false;
    bool             mInterrupted   = false; // another key was pressed while held (exclusive release)
};

} // namespace minihud
