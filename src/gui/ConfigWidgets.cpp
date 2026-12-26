// SPDX-License-Identifier: LGPL-3.0-only
#include "gui/ConfigWidgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_set>

#include "config/ConfigStorage.h"
#include "config/Configs.h"
#include "config/Options.h"
#include "gui/ConfigTabs.h"
#include "gui/Gui2d.h"
#include "input/InputHandler.h"
#include "input/KeyBind.h"
#include "input/KeyCodes.h"
#include "util/Lang.h"
#include "util/StringUtils.h"

namespace minihud::gui {

namespace {

void changed() { config::markDirty(); }

std::string prettyKey(int vk) {
    std::string const n = keys::toName(vk);
    if (n == "CONTROL" || n == "LEFT_CONTROL" || n == "RIGHT_CONTROL") return "Ctrl";
    if (n == "SHIFT" || n == "LEFT_SHIFT" || n == "RIGHT_SHIFT") return "Shift";
    if (n == "ALT" || n == "LEFT_ALT" || n == "RIGHT_ALT") return "Alt";
    if (n.size() <= 1) return n;
    // "PAGE_UP" -> "Page Up"
    std::string out;
    bool        start = true;
    for (char c : n) {
        if (c == '_') {
            out += ' ';
            start = true;
            continue;
        }
        out += start ? c : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        start = false;
    }
    return out;
}

std::string prettyList(std::vector<int> const& ks) {
    std::string out;
    for (std::size_t i = 0; i < ks.size(); ++i) out += (i ? "+" : "") + prettyKey(ks[i]);
    return out;
}

// malilib's getKeysDisplayString(): "H + C"
std::string rawList(std::vector<int> const& ks) {
    std::string out;
    for (std::size_t i = 0; i < ks.size(); ++i) out += (i ? " + " : "") + keys::toName(ks[i]);
    return out.empty() ? "NONE" : out;
}

} // namespace

std::string prettyKeys(minihud::KeyBind const& bind) {
    std::vector<int> ks;
    if (std::string const s = bind.keysString(); !s.empty()) {
        for (auto const& name : str::split(s, ',')) {
            if (auto k = keys::fromName(name)) ks.push_back(*k);
        }
    }
    return ks.empty() ? tr("malilib.label.key_bind.none") : prettyList(ks);
}

namespace {
// The option a key bind belongs to.
std::string keyBindName(minihud::KeyBind const& bind) {
    for (auto const& tab : configTabs()) {
        for (auto const& r : tab.rows) {
            KeyBind const* k = r.hotkey                                           ? &r.hotkey->getKeyBind()
                             : r.option->kind() == config::Kind::Hotkey          ? &static_cast<config::HotkeyConfig*>(r.option)->getKeyBind()
                             : r.option->kind() == config::Kind::HotkeyedBoolean ? &static_cast<config::HotkeyedBooleanConfig*>(r.option)->getKeyBind()
                                                                                 : nullptr;
            if (k == &bind) return str::stripFormatting(r.option->getDisplayName());
        }
    }
    return "?";
}
} // namespace

// ---------------------------------------------------------------- KeyBindButton

KeyBindButton::KeyBindButton(Rect r, minihud::KeyBind& bind, std::function<void()> onChange, std::string name)
: mBind(bind),
  mOnChange(std::move(onChange)),
  mName(std::move(name)) {
    rect = r;
}

// malilib ConfigButtonKeybind: the keys are captured in the button itself
void KeyBindButton::render(Gui2d& g, float mx, float my) {
    if (!visible) return;
    std::string const keysText = rawList(mCapturing && !mKeys.empty() ? mKeys : mBind.keys());
    std::string const s        = mCapturing ? "> §e" + keysText + "§r <" : conflicts(nullptr) ? "§6" + keysText : keysText;
    theme::button(g, rect, s, theme::ButtonStyle::Normal, rect.contains(mx, my));
}

// Whether the keys overlap another hotkey's (malilib updateConflicts).
bool KeyBindButton::conflicts(std::string* info) const {
    if (!showConflicts) return false;
    bool any = false;
    for (auto const* other : config::allKeyBinds()) {
        if (!mBind.overlaps(*other)) continue;
        if (!info) return true;
        if (!any) *info = "MiniHUD";
        *info += "\n    - " + keyBindName(*other) + " [ §6" + rawList(other->keys()) + "§r ]";
        any = true;
    }
    return any;
}

std::string KeyBindButton::hoverText() const {
    std::string info;
    if (!conflicts(&info)) return {};
    return input::isShiftDown() ? info : "§o" + tr("malilib.gui.button.hover.hold_shift_for_info");
}

bool KeyBindButton::mouseClicked(float x, float y, MouseButton b) {
    if (mCapturing) {
        // a click anywhere ends it and keeps the keys pressed so far
        finish(!mKeys.empty());
        return true;
    }
    if (!visible || !enabled || !rect.contains(x, y)) return false;
    if (b == MouseButton::Left) {
        mCapturing = true;
        mKeys.clear();
    } else if (b == MouseButton::Right) {
        mBind.clearKeys();
        if (mOnChange) mOnChange();
    }
    return true;
}

bool KeyBindButton::keyPressed(int vk) {
    if (!mCapturing) return false;
    if (vk == keys::ESCAPE) {
        // malilib: ends it; as the first key it clears the hotkey
        finish(true);
        return true;
    }
    int const key = keys::normalize(vk);
    if (std::find(mKeys.begin(), mKeys.end(), key) == mKeys.end()) mKeys.push_back(key);
    return true;
}

// (malilib goes on until Escape or a click)
bool KeyBindButton::keyReleased(int) { return mCapturing; }

void KeyBindButton::finish(bool commit) {
    mCapturing = false;
    if (commit) {
        mBind.setKeys(mKeys);
        if (mOnChange) mOnChange();
    }
    mKeys.clear();
}

// ---------------------------------------------------------------- KeyBindSettingsButton

namespace {

constexpr int kSettingCount = 7;

char const* const kSettingNames[kSettingCount]{
    "activate_on", "context", "allow_empty_keybind", "allow_extra_keys", "order_sensitive", "exclusive", "cancel_further",
};

char const* actionText(KeyAction a) { return a == KeyAction::PRESS ? "PRESS" : a == KeyAction::RELEASE ? "RELEASE" : "BOTH"; }
char const* contextText(KeyContext c) { return c == KeyContext::INGAME ? "INGAME" : c == KeyContext::GUI ? "GUI" : "ANY"; }

bool* settingFlag(KeyBindSettings& s, int i) {
    switch (i) {
    case 2: return &s.allowEmpty;
    case 3: return &s.allowExtraKeys;
    case 4: return &s.orderSensitive;
    case 5: return &s.exclusive;
    case 6: return &s.cancel;
    default: return nullptr;
    }
}

std::string settingLabel(int i) { return tr(std::string("malilib.gui.label.keybind_settings.") + kSettingNames[i]); }

} // namespace

KeyBindSettingsButton::KeyBindSettingsButton(Rect r, minihud::KeyBind& bind, std::function<void()> onChange, std::string name)
: mBind(bind),
  mOnChange(std::move(onChange)),
  mName(std::move(name)) {
    rect = r;
}

void KeyBindSettingsButton::render(Gui2d& g, float, float) {
    if (!visible) return;
    theme::fill(g, rect, mBind.settings() == mBind.defaultSettings() ? 0xFFFFFFFF : 0xFFFFBB33);
    theme::fill(g, theme::inset(rect, 1.f), 0xFF000000);
    theme::keyBindSettingsIcon(g, mBind.settings(), rect.x + 1.f, rect.y + 1.f);
}

std::string KeyBindSettingsButton::hoverText() const {
    KeyBindSettings s   = mBind.settings();
    std::string     out = tr("malilib.gui.label.keybind_settings.title_advanced_keybind_settings");
    out += "\n" + settingLabel(0) + ": §9" + actionText(s.activateOn);
    for (int i : {2, 3, 4, 6, 5}) { // malilib's order and colors
        bool const v     = *settingFlag(s, i);
        bool const green = i <= 3 ? v : !v;
        out += "\n" + settingLabel(i) + ": " + (green ? "§a" : "§6") + tr(v ? "malilib.gui.label.yes" : "malilib.gui.label.no");
    }
    out += "\n" + settingLabel(1) + ": §9" + contextText(s.context);
    out += "\n\n" + tr("malilib.gui.label.keybind_settings.tips");
    return out;
}

void KeyBindSettingsButton::renderOverlay(Gui2d& g, float mx, float my) {
    if (!mOpen) return;
    std::string const heading = tr("malilib.gui.title.keybind_settings.advanced", {mName});
    float             labelW  = 0.f;
    for (int i = 0; i < kSettingCount; ++i) labelW = std::max(labelW, std::ceil(g.textWidth(settingLabel(i))));
    float const w = std::ceil(std::max(labelW + 130.f, g.textWidth(heading) + 20.f));
    float const h = static_cast<float>(kSettingCount) * 22.f + 30.f;
    mDialog       = {std::floor((g.width() - w) / 2.f), std::floor((g.height() - h) / 2.f), w, h};
    theme::fillLarge(g, mDialog.x, mDialog.y, mDialog.x + w, mDialog.y + h, 0xFF999999);
    Rect const in = theme::inset(mDialog, 1.f);
    theme::fillLarge(g, in.x, in.y, in.x + in.w, in.y + in.h, 0xFF000000);
    g.text(heading, mDialog.x + 10.f, mDialog.y + 5.f, theme::kText, true);

    KeyBindSettings s = mBind.settings();
    std::string     tip;
    mButtons.clear();
    for (int i = 0; i < kSettingCount; ++i) {
        float const x = mDialog.x + 10.f, y = mDialog.y + 24.f + static_cast<float>(i) * 22.f;
        g.text(settingLabel(i), x, y + 5.f, theme::kText, false);
        Rect const button{x + labelW + 10.f, y, 100.f, 20.f};
        mButtons.push_back(button);
        bool const* flag = settingFlag(s, i);
        theme::button(
            g,
            button,
            flag ? (*flag ? "true" : "false") : i == 0 ? actionText(s.activateOn) : contextText(s.context),
            theme::ButtonStyle::Normal,
            button.contains(mx, my),
            !flag ? 0 : *flag ? 0xFF00AA00 : 0xFFAA0000
        );
        if (Rect{x, y, labelW, 20.f}.contains(mx, my)) tip = tr(std::string("malilib.config.comment.keybind_settings.") + kSettingNames[i]);
    }
    if (!tip.empty()) theme::tooltip(g, g.width(), mx, my, tip);
}

bool KeyBindSettingsButton::mouseClicked(float x, float y, MouseButton b) {
    if (!mOpen) {
        if (!visible || !rect.contains(x, y)) return false;
        if (b == MouseButton::Left) {
            mOpen = true;
            mButtons.clear();
            mDialog = {};
        } else if (b == MouseButton::Right) {
            mBind.setSettings(mBind.defaultSettings());
            if (mOnChange) mOnChange();
        }
        return true;
    }
    for (std::size_t i = 0; i < mButtons.size(); ++i) {
        if (!mButtons[i].contains(x, y)) continue;
        KeyBindSettings s   = mBind.settings();
        int const       dir = b == MouseButton::Right ? 2 : 1; // of three values
        if (bool* flag = settingFlag(s, static_cast<int>(i))) *flag = !*flag;
        else if (i == 0) s.activateOn = static_cast<KeyAction>((static_cast<int>(s.activateOn) + dir) % 3);
        else s.context = static_cast<KeyContext>((static_cast<int>(s.context) + dir) % 3);
        mBind.setSettings(s);
        if (mOnChange) mOnChange();
        return true;
    }
    if (mDialog.w > 0 && !mDialog.contains(x, y)) mOpen = false;
    return true;
}

bool KeyBindSettingsButton::keyPressed(int vk) {
    if (!mOpen) return false;
    if (vk == keys::ESCAPE) mOpen = false;
    return true;
}

// ---------------------------------------------------------------- ColorIndicator

void ColorIndicator::render(Gui2d& g, float, float) {
    if (!visible) return;
    // malilib WidgetColorIndicator: the color without its alpha
    theme::fill(g, rect, 0xFFFFFFFF);
    theme::fill(g, theme::inset(rect, 1.f), 0xFF000000);
    theme::fill(g, theme::inset(rect, 2.f), 0xFF000000 | mColor());
}

// ---------------------------------------------------------------- editors

namespace {

// An icon without a button body (malilib ButtonGeneric with an icon only).
class IconButton : public Widget {
public:
    IconButton(Rect r, theme::Icon normal, theme::Icon hover, std::function<void()> action)
    : mNormal(normal),
      mHot(hover),
      mAction(std::move(action)) {
        rect = r;
    }
    void render(Gui2d& g, float mx, float my) override {
        if (visible) theme::icon(g, rect.contains(mx, my) ? mHot : mNormal, rect.x, rect.y);
    }
    bool mouseClicked(float x, float y, MouseButton b) override {
        if (!visible || b != MouseButton::Left || !rect.contains(x, y)) return false;
        mAction();
        return true;
    }

private:
    theme::Icon           mNormal, mHot;
    std::function<void()> mAction;
};

TextField& addTextEditor(Screen& screen, config::ConfigOption& option, Rect r) {
    auto& field    = screen.add<TextField>(r, option.valueString());
    field.reload   = [&option] { return option.valueString(); };
    field.onCommit = [&option](std::string const& s) {
        if (!option.setValueFromString(s)) return false;
        changed();
        return true;
    };
    return field;
}

float step(double range) { return range <= 2.0 ? 0.01f : range <= 100.0 ? 0.1f : 1.f; }

// malilib IConfigSlider: the numbers edited with a slider (a text
// field by default; not saved, like there).
std::unordered_set<config::ConfigOption const*> gUseSlider;

// A number field or, when there is a range, a slider, and a button that
// switches between them.
void addNumberEditor(Screen& screen, config::ConfigOption& option, float x, float cy, float avail) {
    using config::Kind;
    bool const isInt = option.kind() == Kind::Integer;
    double     lo = 0, hi = 0;
    if (isInt) {
        auto& c = static_cast<config::IntegerConfig&>(option);
        lo      = c.getMin();
        hi      = c.getMax();
    } else {
        auto& c = static_cast<config::DoubleConfig&>(option);
        lo      = c.getMin();
        hi      = c.getMax();
    }
    double const range = hi - lo;
    float const w         = avail - 18.f;
    float const top       = cy - theme::kCtlH / 2;
    bool const  useSlider = range > 0 && gUseSlider.contains(&option);
    screen.add<IconButton>(
        Rect{x + w + 2.f, top + 2.f, 16.f, 16.f},
        useSlider ? theme::Icon::TextField : theme::Icon::Slider,
        useSlider ? theme::Icon::TextFieldHover : theme::Icon::SliderHover,
        [&screen, &option] {
            if (!gUseSlider.insert(&option).second) gUseSlider.erase(&option);
            screen.requestInit();
        }
    );
    if (!useSlider) {
        addTextEditor(screen, option, Rect{x, top + 1.f, w - 4.f, theme::kCtlH - 3.f});
        return;
    }
    auto get = [&option, isInt, lo, range]() -> float {
        double const v = isInt ? static_cast<config::IntegerConfig&>(option).getIntegerValue()
                               : static_cast<config::DoubleConfig&>(option).getDoubleValue();
        return static_cast<float>((v - lo) / range);
    };
    auto set = [&option, isInt, lo, range](float t) {
        double const v = lo + t * range;
        if (isInt) {
            auto& c = static_cast<config::IntegerConfig&>(option);
            if (int const n = static_cast<int>(std::lround(v)); n != c.getIntegerValue()) {
                c.setIntegerValue(n);
                changed();
            }
        } else {
            auto&        c = static_cast<config::DoubleConfig&>(option);
            double const s = step(range);
            double const n = std::round(v / s) * s;
            if (n != c.getDoubleValue()) {
                c.setDoubleValue(n);
                changed();
            }
        }
    };
    auto& slider = screen.add<Slider>(Rect{x, top, w, theme::kCtlH}, get, set);
    slider.valueText = [&option] { return option.valueString(); };
}

} // namespace

// The language: a choice of the bundled languages, each named in its own
// language (the value stays a language code, "auto" follows the game).
static void addLanguageEditor(Screen& screen, config::StringConfig& cfg, Rect ctl) {
    struct Choice {
        char const* code;
        std::string label;
    };
    std::vector<Choice> const choices{
        {"auto", tr("minihud.gui.label.language_auto")},
        {"en_US", "English"},
        {"ja_JP", "\u65e5\u672c\u8a9e"},
        {"zh_CN", "\u7b80\u4f53\u4e2d\u6587"},
        {"zh_TW", "\u7e41\u9ad4\u4e2d\u6587"},
        {"ko_KR", "\ud55c\uad6d\uc5b4"},
    };
    auto select = [&cfg](std::string const& code) {
        cfg.setValue(code);
        Lang::get().refresh(code);
        changed();
    };
    auto current = [&cfg] {
        std::string const v = str::toLower(cfg.getValue());
        return v.empty() ? std::string("auto") : v;
    };
    auto& btn = screen.add<Button>(Rect{ctl.x, ctl.y, ctl.w, theme::kCtlH}, "", [select, current, choices](MouseButton mb) {
        std::size_t i = 0;
        while (i < choices.size() && str::toLower(choices[i].code) != current()) ++i;
        std::size_t const n = choices.size();
        i                   = i >= n ? 0 : (mb == MouseButton::Right ? i + n - 1 : i + 1) % n;
        select(choices[i].code);
    });
    btn.labelSupplier = [current, choices] {
        for (auto const& c : choices)
            if (str::toLower(c.code) == current()) return c.label;
        return current();
    };
}

void addConfigEditor(Screen& screen, config::ConfigOption& option, float x, float y, float h, float avail) {
    using config::Kind;
    float const cy = y + h / 2;
    Rect const  ctl{x, cy - theme::kCtlH / 2, avail, theme::kCtlH};
    if (&option == &config::Generic::LANGUAGE) {
        addLanguageEditor(screen, config::Generic::LANGUAGE, ctl);
        return;
    }

    switch (option.kind()) {
    case Kind::Boolean: {
        auto& cfg = static_cast<config::BooleanConfig&>(option);
        screen.add<Switch>(Rect{x, y, std::min(avail, Switch::layoutWidth()), h}, [&cfg] { return cfg.getBooleanValue(); }, [&cfg] {
            cfg.toggleBooleanValue();
            changed();
        });
        break;
    }
    case Kind::HotkeyedBoolean: {
        auto&       cfg = static_cast<config::HotkeyedBooleanConfig&>(option);
        float const sw  = Switch::layoutWidth();
        screen.add<Switch>(Rect{x, y, sw, h}, [&cfg] { return cfg.getBooleanValue(); }, [&cfg] {
            cfg.toggleBooleanValue();
            changed();
        });
        float const bx = x + sw + theme::kGap * 2;
        screen.add<KeyBindButton>(Rect{bx, ctl.y, std::min(theme::kCtlMaxW, x + avail - bx), theme::kCtlH}, cfg.getKeyBind(), changed,
                                  cfg.getDisplayName());
        break;
    }
    case Kind::Hotkey: {
        auto& cfg = static_cast<config::HotkeyConfig&>(option);
        screen.add<KeyBindButton>(Rect{x, ctl.y, std::min(avail, theme::kCtlMaxW), theme::kCtlH}, cfg.getKeyBind(), changed, cfg.getDisplayName());
        break;
    }
    case Kind::Option: {
        auto& cfg = static_cast<config::OptionConfig&>(option);
        // cycles (right click: backwards)
        auto& btn = screen.add<Button>(Rect{x, ctl.y, avail, theme::kCtlH}, "", [&cfg](MouseButton b) {
            cfg.cycle(b != MouseButton::Right);
            changed();
        });
        btn.labelSupplier = [&cfg] { return cfg.displayValue(); };
        break;
    }
    case Kind::Integer:
    case Kind::Double: addNumberEditor(screen, option, x, cy, avail); break;
    case Kind::Color: {
        auto&       cfg = static_cast<config::ColorConfig&>(option);
        float const fw  = std::min(avail - theme::kCtlH - theme::kGap, 80.f);
        addTextEditor(screen, option, Rect{x, ctl.y, fw, theme::kCtlH});
        screen.add<ColorIndicator>(Rect{x + fw + theme::kGap, ctl.y, theme::kCtlH, theme::kCtlH}, [&cfg] { return cfg.getIntegerValue(); });
        break;
    }
    default: addTextEditor(screen, option, ctl); break;
    }
}

void addToggleHotkeyEditor(Screen& screen, config::BooleanConfig& toggle, config::HotkeyConfig& hotkey, float x, float y, float h, float avail) {
    float const sw = Switch::layoutWidth();
    screen.add<Switch>(Rect{x, y, sw, h}, [&toggle] { return toggle.getBooleanValue(); }, [&toggle] {
        toggle.toggleBooleanValue();
        changed();
    });
    float const bx = x + sw + theme::kGap * 2;
    screen.add<KeyBindButton>(Rect{bx, y + (h - theme::kCtlH) / 2, std::max(40.f, std::min(theme::kCtlMaxW, x + avail - bx)), theme::kCtlH},
                              hotkey.getKeyBind(), changed, toggle.getDisplayName());
}

void addConfigRow(Screen& screen, config::ConfigOption& option, config::HotkeyConfig* hotkey, float x, float y, float configWidth) {
    using config::Kind;
    float const h = theme::kCtlH;
    Rect const  reset{x + configWidth + 2.f, y, resetButtonWidth(), h};
    auto        addKeys = [&](KeyBind& bind, float kx, float kw) {
        screen.add<KeyBindButton>(Rect{kx, y, kw, h}, bind, changed, option.getDisplayName());
        screen.add<KeyBindSettingsButton>(Rect{kx + kw + 2.f, y, 20.f, 20.f}, bind, changed, str::stripFormatting(option.getDisplayName()));
    };
    auto addToggle = [&](auto& cfg, float w) {
        screen.add<Switch>(Rect{x, y, w, h}, [&cfg] { return cfg.getBooleanValue(); }, [&cfg] {
            cfg.toggleBooleanValue();
            changed();
        });
    };
    if (hotkey) { // addBooleanAndHotkeyWidgets
        auto& cfg = static_cast<config::BooleanConfig&>(option);
        addToggle(cfg, 60.f);
        addKeys(hotkey->getKeyBind(), x + 62.f, configWidth - 84.f);
        addResetButton(screen, reset, [&cfg, hotkey] { return cfg.isModified() || hotkey->isModified(); }, [&cfg, hotkey] {
            cfg.resetToDefault();
            hotkey->resetToDefault();
        });
        return;
    }
    switch (option.kind()) {
    case Kind::Boolean: addToggle(static_cast<config::BooleanConfig&>(option), configWidth); break;
    case Kind::HotkeyedBoolean: {
        auto& cfg = static_cast<config::HotkeyedBooleanConfig&>(option);
        addToggle(cfg, 60.f);
        addKeys(cfg.getKeyBind(), x + 62.f, configWidth - 84.f);
        break;
    }
    case Kind::Hotkey: addKeys(static_cast<config::HotkeyConfig&>(option).getKeyBind(), x, configWidth - 22.f); break;
    case Kind::Color: {
        auto& cfg = static_cast<config::ColorConfig&>(option);
        addTextEditor(screen, option, Rect{x, y + 1.f, configWidth - 26.f, h - 3.f});
        screen.add<ColorIndicator>(Rect{x + configWidth - 20.f, y + 1.f, 19.f, 19.f}, [&cfg] { return cfg.getIntegerValue(); });
        break;
    }
    case Kind::Option:
    case Kind::Integer:
    case Kind::Double: addConfigEditor(screen, option, x, y, h, configWidth); break;
    default:
        if (&option == &config::Generic::LANGUAGE) addConfigEditor(screen, option, x, y, h, configWidth);
        else addTextEditor(screen, option, Rect{x, y + 1.f, configWidth - 4.f, h - 3.f});
        break;
    }
    addResetButton(screen, reset, [&option] { return option.isModified(); }, [&option] { option.resetToDefault(); });
}

namespace {
// (malilib's button reads "RESET")
std::string resetLabel() {
    std::string s = tr("malilib.button.misc.reset");
    for (char& c : s) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return s;
}
} // namespace

float resetButtonWidth() { return std::ceil(layoutTextWidth(resetLabel())) + theme::kButtonPad; }

void addResetButton(Screen& screen, Rect r, std::function<bool()> modified, std::function<void()> reset) {
    auto& b = screen.add<Button>(r, resetLabel(), [reset](MouseButton mb) {
        if (mb != MouseButton::Left) return;
        reset();
        changed();
    });
    b.labelSupplier = [&b, modified] {
        b.enabled = modified();
        return resetLabel();
    };
}

} // namespace minihud::gui
