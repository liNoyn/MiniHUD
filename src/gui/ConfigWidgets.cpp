// SPDX-License-Identifier: LGPL-3.0-only
#include "gui/ConfigWidgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "config/ConfigStorage.h"
#include "config/Configs.h"
#include "config/Options.h"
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

// ---------------------------------------------------------------- KeyBindButton

KeyBindButton::KeyBindButton(Rect r, minihud::KeyBind& bind, std::function<void()> onChange, std::string name)
: mBind(bind),
  mOnChange(std::move(onChange)),
  mName(std::move(name)) {
    rect   = r;
    mHover = tr("minihud.gui.label.hotkey_hint");
}

void KeyBindButton::render(Gui2d& g, float mx, float my) {
    if (!visible) return;
    bool const unset = mBind.keysString().empty();
    theme::button(g, rect, prettyKeys(mBind), theme::ButtonStyle::Gray, !mCapturing && rect.contains(mx, my),
                  unset ? theme::kButtonFaint : theme::kButtonText);
}

void KeyBindButton::renderOverlay(Gui2d& g, float mx, float my) {
    if (!mCapturing) return;
    // Item Scroller's key assignment dialog
    theme::fillLarge(g, 0.f, 0.f, g.width(), g.height(), theme::kBackdrop);
    std::string const l1 = mName;
    std::string const l2 = tr("minihud.gui.label.hotkey_capture");
    std::string const l3 = mKeys.empty() ? std::string("-") : prettyList(mKeys);
    std::string const cancel = tr("minihud.gui.button.cancel");
    float const lh = g.lineHeight();
    float       w  = std::max({g.textWidth(l1), g.textWidth(l2), g.textWidth(l3)}) + 32.f;
    w              = std::max(w, 180.f);
    float const h  = theme::kHeaderH + 10.f + 3.f * (lh + 5.f) + theme::kCtlH + 10.f;
    Rect const  r{std::round((g.width() - w) / 2), std::round((g.height() - h) / 2), w, h};
    theme::fill(g, r, theme::kEdge);
    Rect const body = theme::inset(r, 1.f);
    theme::fill(g, body, theme::kPanel);
    Rect const hd{body.x, body.y, body.w, theme::kHeaderH};
    theme::fill(g, hd, theme::kHeader);
    theme::fill(g, {hd.x, hd.y + hd.h - 1.f, hd.w, 1.f}, theme::kEdge);
    std::string const title = tr("minihud.gui.title.hotkey_capture");
    g.text(title, hd.x + (hd.w - g.textWidth(title)) / 2, theme::textY(g, hd.y, hd.h - 1.f), theme::kText, false);
    float y = hd.y + hd.h + 10.f;
    g.text(l1, body.x + 10.f, y, theme::kText, false);
    y += lh + 5.f;
    g.text(l2, body.x + 10.f, y, theme::kTextDim, false);
    y += lh + 5.f;
    g.text(l3, body.x + 10.f, y, theme::kGreenText, false);
    y += lh + 5.f;
    float const cw = theme::buttonWidth(g, cancel);
    mCancel        = {body.x + body.w - 10.f - cw, y, cw, theme::kCtlH};
    theme::button(g, mCancel, cancel, theme::ButtonStyle::Gray, mCancel.contains(mx, my));
}

bool KeyBindButton::mouseClicked(float x, float y, MouseButton b) {
    if (mCapturing) {
        if (b == MouseButton::Left && mCancel.contains(x, y)) finish(false);
        return true;
    }
    if (!visible || !enabled || !rect.contains(x, y)) return false;
    if (b == MouseButton::Left) {
        mCapturing = true;
        mKeys.clear();
        mHeld.clear();
    } else if (b == MouseButton::Right) {
        mBind.clearKeys();
        if (mOnChange) mOnChange();
    }
    return true;
}

bool KeyBindButton::keyPressed(int vk) {
    if (!mCapturing) return false;
    if (vk == keys::ESCAPE) {
        finish(false);
        return true;
    }
    int const key = keys::normalize(vk);
    if (std::find(mKeys.begin(), mKeys.end(), key) == mKeys.end()) mKeys.push_back(key);
    if (std::find(mHeld.begin(), mHeld.end(), key) == mHeld.end()) mHeld.push_back(key);
    return true;
}

bool KeyBindButton::keyReleased(int vk) {
    if (!mCapturing) return false;
    std::erase(mHeld, keys::normalize(vk));
    if (mHeld.empty() && !mKeys.empty()) finish(true); // all released: keep the combination
    return true;
}

void KeyBindButton::finish(bool commit) {
    mCapturing = false;
    if (commit) {
        mBind.setKeys(mKeys);
        if (mOnChange) mOnChange();
    }
    mKeys.clear();
    mHeld.clear();
}

// ---------------------------------------------------------------- ColorIndicator

void ColorIndicator::render(Gui2d& g, float, float) {
    if (!visible) return;
    theme::fill(g, rect, theme::kFaint);
    Rect const in = theme::inset(rect, 1.f);
    // checkerboard under the color, so the alpha is visible
    theme::fill(g, in, 0xFF000000);
    theme::fill(g, {in.x, in.y, in.w / 2, in.h / 2}, 0xFFC0C0C0);
    theme::fill(g, {in.x + in.w / 2, in.y + in.h / 2, in.w / 2, in.h / 2}, 0xFFC0C0C0);
    theme::fill(g, in, mColor());
}

// ---------------------------------------------------------------- editors

namespace {

TextField& addTextEditor(Screen& screen, config::ConfigOption& option, Rect r) {
    auto& field    = screen.add<TextField>(r, option.valueString());
    field.reload   = [&option] { return option.valueString(); };
    field.onCommit = [&option](std::string const& s) {
        if (!option.setValueFromString(s)) return false;
        changed();
        return true;
    };
    field.mHover = tr("minihud.gui.label.field_hint");
    return field;
}

float step(double range) { return range <= 2.0 ? 0.01f : range <= 100.0 ? 0.1f : 1.f; }

// A number field and, when there is room and a range, a slider (Item Scroller).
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
    float const fieldW = std::min(avail, 38.f);
    auto&       field  = addTextEditor(screen, option, Rect{x, cy - theme::kCtlH / 2, fieldW, theme::kCtlH});
    double const range = hi - lo;
    auto wheel = [&option, isInt, range](int dir) {
        double const mult = input::isShiftDown() ? 10.0 : 1.0;
        if (isInt) {
            auto& c = static_cast<config::IntegerConfig&>(option);
            c.setIntegerValue(c.getIntegerValue() + static_cast<int>(dir * mult));
        } else {
            auto& c = static_cast<config::DoubleConfig&>(option);
            c.setDoubleValue(c.getDoubleValue() + dir * mult * step(range));
        }
        changed();
    };
    field.onWheel = wheel;
    bool const bounded = range > 0 && range <= (isInt ? 100000.0 : 10000.0);
    float const sw     = std::min(150.f, avail - fieldW - theme::kGap * 2);
    if (!bounded || sw < 30.f) return;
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
    auto& slider = screen.add<Slider>(Rect{x + fieldW + theme::kGap * 2, cy - 5.5f, sw, 11.f}, get, set);
    slider.onWheel = wheel;
    char buf[64];
    if (isInt) std::snprintf(buf, sizeof(buf), "%.0f - %.0f", lo, hi);
    else std::snprintf(buf, sizeof(buf), "%g - %g", lo, hi);
    slider.mHover = tr("minihud.gui.label.slider_hint") + "\n" + buf;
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
    std::vector<float> widths;
    float              total = 0.f;
    for (auto const& c : choices) {
        widths.push_back(layoutTextWidth(c.label) + 14.f);
        total += widths.back() + theme::kGap;
    }
    if (total <= ctl.w) {
        float bx = ctl.x;
        for (std::size_t i = 0; i < choices.size(); ++i) {
            std::string const code = choices[i].code;
            auto&             b    = screen.add<Button>(Rect{bx, ctl.y, widths[i], theme::kCtlH}, choices[i].label, [select, code](MouseButton mb) {
                if (mb == MouseButton::Left) select(code);
            });
            b.labelSupplier = [&b, current, code, label = choices[i].label] {
                b.selected = current() == str::toLower(code);
                return label;
            };
            bx += widths[i] + theme::kGap;
        }
        return;
    }
    auto& btn = screen.add<Button>(Rect{ctl.x, ctl.y, std::min(ctl.w, 130.f), theme::kCtlH}, "", [select, current, choices](MouseButton mb) {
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
    btn.mHover = tr("minihud.gui.label.cycle_hint");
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
        screen.add<KeyBindButton>(Rect{bx, ctl.y, std::min(130.f, x + avail - bx), theme::kCtlH}, cfg.getKeyBind(), changed,
                                  cfg.getDisplayName());
        break;
    }
    case Kind::Hotkey: {
        auto& cfg = static_cast<config::HotkeyConfig&>(option);
        screen.add<KeyBindButton>(Rect{x, ctl.y, std::min(avail, 130.f), theme::kCtlH}, cfg.getKeyBind(), changed, cfg.getDisplayName());
        break;
    }
    case Kind::Option: {
        auto& cfg = static_cast<config::OptionConfig&>(option);
        // a row of choices when they fit (the chosen one green), else a
        // button that cycles (right click: backwards)
        auto const&        values = cfg.values();
        std::vector<float> widths;
        float              total = 0.f;
        for (auto const& v : values) {
            std::string const label = !v.translationKey.empty() && Lang::get().has(v.translationKey) ? tr(v.translationKey) : v.name;
            widths.push_back(layoutTextWidth(label) + 14.f);
            total += widths.back() + theme::kGap;
        }
        if (values.size() <= 6 && total <= avail) {
            float bx = x;
            for (std::size_t i = 0; i < values.size(); ++i) {
                auto const&       v     = values[i];
                std::string const label = !v.translationKey.empty() && Lang::get().has(v.translationKey) ? tr(v.translationKey) : v.name;
                auto&             b     = screen.add<Button>(Rect{bx, ctl.y, widths[i], theme::kCtlH}, label, [&cfg, i](MouseButton mb) {
                    if (mb != MouseButton::Left) return;
                    cfg.setIndex(static_cast<int>(i));
                    changed();
                });
                b.labelSupplier = [&cfg, &b, i, label] {
                    b.selected = cfg.getIndex() == static_cast<int>(i);
                    return label;
                };
                bx += widths[i] + theme::kGap;
            }
        } else {
            auto& btn = screen.add<Button>(Rect{x, ctl.y, std::min(avail, 130.f), theme::kCtlH}, "", [&cfg](MouseButton b) {
                cfg.cycle(b != MouseButton::Right);
                changed();
            });
            btn.labelSupplier = [&cfg] { return cfg.displayValue(); };
            btn.mHover        = tr("minihud.gui.label.cycle_hint");
        }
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
    screen.add<KeyBindButton>(Rect{bx, y + (h - theme::kCtlH) / 2, std::max(40.f, std::min(130.f, x + avail - bx)), theme::kCtlH},
                              hotkey.getKeyBind(), changed, toggle.getDisplayName());
}

float resetButtonWidth() { return layoutTextWidth(tr("malilib.button.misc.reset")) + 14.f; }

void addResetButton(Screen& screen, Rect r, std::function<bool()> modified, std::function<void()> reset) {
    auto& b = screen.add<Button>(r, tr("malilib.button.misc.reset"), [reset](MouseButton mb) {
        if (mb != MouseButton::Left) return;
        reset();
        changed();
    });
    b.mHover        = tr("minihud.gui.label.reset_hint");
    b.labelSupplier = [&b, modified] {
        b.enabled = modified();
        return tr("malilib.button.misc.reset");
    };
}

} // namespace minihud::gui
