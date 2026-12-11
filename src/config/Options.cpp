// SPDX-License-Identifier: LGPL-3.0-only
#include "config/Options.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "gui/MessageOverlay.h"
#include "util/Lang.h"
#include "util/StringUtils.h"

namespace minihud::config {

std::string ConfigOption::getDisplayName() const {
    if (!mNameKey.empty() && Lang::get().has(mNameKey)) return tr(mNameKey);
    return mName;
}

std::string ConfigOption::getComment() const {
    if (!mCommentKey.empty() && Lang::get().has(mCommentKey)) return tr(mCommentKey);
    return {};
}

// ---- Boolean

void BooleanConfig::setBooleanValue(bool v) {
    if (v == mValue) return;
    mValue = v;
    onValueChanged();
    if (v) {
        for (auto const& l : mEnableListeners) l();
    }
}

void BooleanConfig::fromJson(nlohmann::json const& j) {
    if (j.is_boolean()) mValue = j.get<bool>();
}

bool BooleanConfig::setValueFromString(std::string const& s) {
    auto v = str::toLower(str::trim(s));
    if (v == "true" || v == "on" || v == "1" || v == "yes") setBooleanValue(true);
    else if (v == "false" || v == "off" || v == "0" || v == "no") setBooleanValue(false);
    else if (v == "toggle") toggleBooleanValue();
    else return false;
    return true;
}

// ---- Integer

void IntegerConfig::setIntegerValue(int v) {
    v = std::clamp(v, mMin, mMax);
    if (v == mValue) return;
    mValue = v;
    onValueChanged();
}

void IntegerConfig::fromJson(nlohmann::json const& j) {
    if (j.is_number()) mValue = std::clamp(static_cast<int>(j.get<double>()), mMin, mMax);
}

bool IntegerConfig::setValueFromString(std::string const& s) {
    auto t = str::trim(s);
    if (t.empty()) return false;
    char* end = nullptr;
    long  v   = std::strtol(t.c_str(), &end, 10);
    if (*end != '\0') return false;
    setIntegerValue(static_cast<int>(std::clamp<long>(v, INT32_MIN, INT32_MAX)));
    return true;
}

// ---- Double

void DoubleConfig::setDoubleValue(double v) {
    if (!std::isfinite(v)) return;
    v = std::clamp(v, mMin, mMax);
    if (v == mValue) return;
    mValue = v;
    onValueChanged();
}

void DoubleConfig::fromJson(nlohmann::json const& j) {
    if (j.is_number()) {
        double v = j.get<double>();
        if (std::isfinite(v)) mValue = std::clamp(v, mMin, mMax);
    }
}

std::string DoubleConfig::valueString() const {
    auto s = str::sprintf("%.6f", mValue);
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.push_back('0');
    return s;
}

bool DoubleConfig::setValueFromString(std::string const& s) {
    auto t = str::trim(s);
    if (t.empty()) return false;
    char*  end = nullptr;
    double v   = std::strtod(t.c_str(), &end);
    if (*end != '\0' || !std::isfinite(v)) return false;
    setDoubleValue(v);
    return true;
}

// ---- String

void StringConfig::setValue(std::string v) {
    if (v == mValue) return;
    mValue = std::move(v);
    onValueChanged();
}

void StringConfig::fromJson(nlohmann::json const& j) {
    if (j.is_string()) mValue = j.get<std::string>();
}

// ---- Color

ColorConfig::ColorConfig(std::string name, std::string const& def) : ConfigOption(std::move(name)) {
    mDefault = Color4f::parse(def).value_or(0xFFFFFFFFu);
    mColor   = Color4f::fromColor(mDefault);
}

void ColorConfig::setIntegerValue(std::uint32_t argb) {
    if (argb == mColor.intValue) return;
    mColor = Color4f::fromColor(argb);
    onValueChanged();
}

void ColorConfig::fromJson(nlohmann::json const& j) {
    if (j.is_string()) {
        if (auto v = Color4f::parse(j.get<std::string>())) mColor = Color4f::fromColor(*v);
    } else if (j.is_number_integer()) {
        mColor = Color4f::fromColor(static_cast<std::uint32_t>(j.get<std::int64_t>()));
    }
}

bool ColorConfig::setValueFromString(std::string const& s) {
    auto v = Color4f::parse(s);
    if (!v) return false;
    setIntegerValue(*v);
    return true;
}

// ---- Option

void OptionConfig::setIndex(int i) {
    int const n = static_cast<int>(mValues.size());
    i           = ((i % n) + n) % n;
    if (i == mIndex) return;
    mIndex = i;
    onValueChanged();
}

void OptionConfig::cycle(bool forward) { setIndex(mIndex + (forward ? 1 : -1)); }

std::string OptionConfig::displayValue() const {
    auto const& e = mValues[static_cast<std::size_t>(mIndex)];
    if (!e.translationKey.empty() && Lang::get().has(e.translationKey)) return tr(e.translationKey);
    return e.name;
}

void OptionConfig::fromJson(nlohmann::json const& j) {
    if (!j.is_string()) return;
    auto s = j.get<std::string>();
    for (std::size_t i = 0; i < mValues.size(); ++i) {
        if (mValues[i].name == s) mIndex = static_cast<int>(i);
    }
}

bool OptionConfig::setValueFromString(std::string const& s) {
    auto t = str::toLower(str::trim(s));
    for (std::size_t i = 0; i < mValues.size(); ++i) {
        if (str::toLower(mValues[i].name) == t) {
            setIndex(static_cast<int>(i));
            return true;
        }
    }
    return false;
}

// ---- Vec2d

void Vec2dConfig::setValue(double x, double y) {
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    x = std::clamp(x, mMin, mMax);
    y = std::clamp(y, mMin, mMax);
    if (x == mX && y == mY) return;
    mX = x;
    mY = y;
    onValueChanged();
}

void Vec2dConfig::fromJson(nlohmann::json const& j) {
    if (!j.is_object()) return;
    double x = j.value("x", mX), y = j.value("y", mY);
    if (std::isfinite(x)) mX = std::clamp(x, mMin, mMax);
    if (std::isfinite(y)) mY = std::clamp(y, mMin, mMax);
}

std::string Vec2dConfig::valueString() const { return str::sprintf("%g,%g", mX, mY); }

bool Vec2dConfig::setValueFromString(std::string const& s) {
    auto parts = str::split(s, ',');
    if (parts.size() != 2) return false;
    char*  e1 = nullptr;
    char*  e2 = nullptr;
    auto   a  = str::trim(parts[0]);
    auto   b  = str::trim(parts[1]);
    double x  = std::strtod(a.c_str(), &e1);
    double y  = std::strtod(b.c_str(), &e2);
    if (a.empty() || b.empty() || *e1 != '\0' || *e2 != '\0') return false;
    setValue(x, y);
    return true;
}

// ---- HotkeyedBoolean

HotkeyedBooleanConfig::HotkeyedBooleanConfig(std::string name, bool def, std::string defaultKeys, KeyBindSettings settings)
: BooleanConfig(std::move(name), def),
  mKeyBind(std::move(defaultKeys), settings) {
    mKeyBind.setCallback(toggleWithMessage(*this));
}

nlohmann::json HotkeyedBooleanConfig::toJson() const { return {{"enabled", mValue}, {"hotkey", mKeyBind.toJson()}}; }

void HotkeyedBooleanConfig::fromJson(nlohmann::json const& j) {
    if (j.is_boolean()) {
        mValue = j.get<bool>();
        return;
    }
    if (!j.is_object()) return;
    if (j.contains("enabled") && j["enabled"].is_boolean()) mValue = j["enabled"].get<bool>();
    if (j.contains("hotkey")) mKeyBind.fromJson(j["hotkey"]);
}

KeyBind::Callback toggleWithMessage(BooleanConfig& cfg) {
    return [&cfg](KeyAction) {
        cfg.toggleBooleanValue();
        std::string const state = cfg.getBooleanValue() ? "§aON§r" : "§cOFF§r";
        gui::MessageOverlay::get().add(tr("minihud.message.toggled", {cfg.getDisplayName(), state}), 2000);
        return true;
    };
}

} // namespace minihud::config
