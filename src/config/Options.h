// SPDX-License-Identifier: LGPL-3.0-only
// Typed config options, a C++ port of the subset of malilib's
// malilib.config.option.* (LGPL-3.0) that MiniHUD uses.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "input/KeyBind.h"
#include "util/Color.h"

namespace minihud::config {

enum class Kind { Boolean, Integer, Double, String, Color, Option, Vec2, Hotkey, HotkeyedBoolean };

class ConfigOption {
public:
    explicit ConfigOption(std::string name) : mName(std::move(name)) {}
    virtual ~ConfigOption() = default;
    ConfigOption(ConfigOption const&)            = delete;
    ConfigOption& operator=(ConfigOption const&) = delete;

    [[nodiscard]] std::string const& getName() const { return mName; }
    [[nodiscard]] virtual Kind       kind() const = 0;

    // Translation keys, like malilib's setNameTranslationKey()/setCommentTranslationKey().
    ConfigOption& setNameKey(std::string key) {
        mNameKey = std::move(key);
        return *this;
    }
    ConfigOption& setCommentKey(std::string key) {
        mCommentKey = std::move(key);
        return *this;
    }
    [[nodiscard]] std::string getDisplayName() const;
    [[nodiscard]] std::string getComment() const;

    [[nodiscard]] virtual nlohmann::json toJson() const                = 0;
    virtual void                         fromJson(nlohmann::json const&) = 0;
    [[nodiscard]] virtual bool           isModified() const            = 0;
    virtual void                         resetToDefault()              = 0;
    [[nodiscard]] virtual std::string    valueString() const           = 0;
    virtual bool                         setValueFromString(std::string const& s) = 0;

    void addValueChangeListener(std::function<void()> l) { mListeners.push_back(std::move(l)); }

protected:
    void onValueChanged() const {
        for (auto const& l : mListeners) l();
    }

    std::string                        mName;
    std::string                        mNameKey;
    std::string                        mCommentKey;
    std::vector<std::function<void()>> mListeners;
};

class BooleanConfig : public ConfigOption {
public:
    BooleanConfig(std::string name, bool def) : ConfigOption(std::move(name)), mValue(def), mDefault(def) {}
    [[nodiscard]] Kind kind() const override { return Kind::Boolean; }

    [[nodiscard]] bool getBooleanValue() const { return mValue; }
    void               setBooleanValue(bool v);
    void               toggleBooleanValue() { setBooleanValue(!mValue); }
    [[nodiscard]] bool getDefaultValue() const { return mDefault; }

    void addEnableListener(std::function<void()> l) { mEnableListeners.push_back(std::move(l)); }

    [[nodiscard]] nlohmann::json toJson() const override { return mValue; }
    void                         fromJson(nlohmann::json const& j) override;
    [[nodiscard]] bool           isModified() const override { return mValue != mDefault; }
    void                         resetToDefault() override { setBooleanValue(mDefault); }
    [[nodiscard]] std::string    valueString() const override { return mValue ? "true" : "false"; }
    bool                         setValueFromString(std::string const& s) override;

protected:
    bool                               mValue;
    bool                               mDefault;
    std::vector<std::function<void()>> mEnableListeners;
};

class IntegerConfig : public ConfigOption {
public:
    IntegerConfig(std::string name, int def, int min = INT32_MIN, int max = INT32_MAX)
    : ConfigOption(std::move(name)), mValue(def), mDefault(def), mMin(min), mMax(max) {}
    [[nodiscard]] Kind kind() const override { return Kind::Integer; }

    [[nodiscard]] int getIntegerValue() const { return mValue; }
    void              setIntegerValue(int v);
    [[nodiscard]] int getMin() const { return mMin; }
    [[nodiscard]] int getMax() const { return mMax; }

    [[nodiscard]] nlohmann::json toJson() const override { return mValue; }
    void                         fromJson(nlohmann::json const& j) override;
    [[nodiscard]] bool           isModified() const override { return mValue != mDefault; }
    void                         resetToDefault() override { setIntegerValue(mDefault); }
    [[nodiscard]] std::string    valueString() const override { return std::to_string(mValue); }
    bool                         setValueFromString(std::string const& s) override;

private:
    int mValue, mDefault, mMin, mMax;
};

class DoubleConfig : public ConfigOption {
public:
    DoubleConfig(std::string name, double def, double min = -1e300, double max = 1e300)
    : ConfigOption(std::move(name)), mValue(def), mDefault(def), mMin(min), mMax(max) {}
    [[nodiscard]] Kind kind() const override { return Kind::Double; }

    [[nodiscard]] double getDoubleValue() const { return mValue; }
    [[nodiscard]] float  getFloatValue() const { return static_cast<float>(mValue); }
    void                 setDoubleValue(double v);
    [[nodiscard]] double getMin() const { return mMin; }
    [[nodiscard]] double getMax() const { return mMax; }

    [[nodiscard]] nlohmann::json toJson() const override { return mValue; }
    void                         fromJson(nlohmann::json const& j) override;
    [[nodiscard]] bool           isModified() const override { return mValue != mDefault; }
    void                         resetToDefault() override { setDoubleValue(mDefault); }
    [[nodiscard]] std::string    valueString() const override;
    bool                         setValueFromString(std::string const& s) override;

private:
    double mValue, mDefault, mMin, mMax;
};

class StringConfig : public ConfigOption {
public:
    StringConfig(std::string name, std::string def) : ConfigOption(std::move(name)), mValue(def), mDefault(std::move(def)) {}
    [[nodiscard]] Kind kind() const override { return Kind::String; }

    [[nodiscard]] std::string const& getValue() const { return mValue; }
    void                             setValue(std::string v);

    [[nodiscard]] nlohmann::json toJson() const override { return mValue; }
    void                         fromJson(nlohmann::json const& j) override;
    [[nodiscard]] bool           isModified() const override { return mValue != mDefault; }
    void                         resetToDefault() override { setValue(mDefault); }
    [[nodiscard]] std::string    valueString() const override { return mValue; }
    bool                         setValueFromString(std::string const& s) override {
        setValue(s);
        return true;
    }

private:
    std::string mValue, mDefault;
};

class ColorConfig : public ConfigOption {
public:
    ColorConfig(std::string name, std::string const& def);
    [[nodiscard]] Kind kind() const override { return Kind::Color; }

    [[nodiscard]] Color4f const& getColor() const { return mColor; }
    [[nodiscard]] std::uint32_t  getIntegerValue() const { return mColor.intValue; }
    void                         setIntegerValue(std::uint32_t argb);

    [[nodiscard]] nlohmann::json toJson() const override { return Color4f::toHexString(mColor.intValue); }
    void                         fromJson(nlohmann::json const& j) override;
    [[nodiscard]] bool           isModified() const override { return mColor.intValue != mDefault; }
    void                         resetToDefault() override { setIntegerValue(mDefault); }
    [[nodiscard]] std::string    valueString() const override { return Color4f::toHexString(mColor.intValue); }
    bool                         setValueFromString(std::string const& s) override;

private:
    Color4f       mColor;
    std::uint32_t mDefault;
};

// An option list value (malilib OptionConfig<T>). Each entry has a saved
// name and a translation key for its display name.
struct OptionEntry {
    std::string name;
    std::string translationKey;
};

class OptionConfig : public ConfigOption {
public:
    OptionConfig(std::string name, std::vector<OptionEntry> values, int def)
    : ConfigOption(std::move(name)), mValues(std::move(values)), mIndex(def), mDefault(def) {}
    [[nodiscard]] Kind kind() const override { return Kind::Option; }

    [[nodiscard]] int                             getIndex() const { return mIndex; }
    void                                          setIndex(int i);
    void                                          cycle(bool forward);
    [[nodiscard]] std::vector<OptionEntry> const& values() const { return mValues; }
    [[nodiscard]] std::string                     displayValue() const;

    template <class E>
    [[nodiscard]] E getValue() const {
        return static_cast<E>(mIndex);
    }

    [[nodiscard]] nlohmann::json toJson() const override { return mValues[static_cast<std::size_t>(mIndex)].name; }
    void                         fromJson(nlohmann::json const& j) override;
    [[nodiscard]] bool           isModified() const override { return mIndex != mDefault; }
    void                         resetToDefault() override { setIndex(mDefault); }
    [[nodiscard]] std::string    valueString() const override { return mValues[static_cast<std::size_t>(mIndex)].name; }
    bool                         setValueFromString(std::string const& s) override;

private:
    std::vector<OptionEntry> mValues;
    int                      mIndex;
    int                      mDefault;
};

class Vec2dConfig : public ConfigOption {
public:
    Vec2dConfig(std::string name, double x, double y, double min, double max)
    : ConfigOption(std::move(name)), mX(x), mY(y), mDefX(x), mDefY(y), mMin(min), mMax(max) {}
    [[nodiscard]] Kind kind() const override { return Kind::Vec2; }

    [[nodiscard]] double x() const { return mX; }
    [[nodiscard]] double y() const { return mY; }
    void                 setValue(double x, double y);

    [[nodiscard]] nlohmann::json toJson() const override { return {{"x", mX}, {"y", mY}}; }
    void                         fromJson(nlohmann::json const& j) override;
    [[nodiscard]] bool           isModified() const override { return mX != mDefX || mY != mDefY; }
    void                         resetToDefault() override { setValue(mDefX, mDefY); }
    [[nodiscard]] std::string    valueString() const override;
    bool                         setValueFromString(std::string const& s) override;

private:
    double mX, mY, mDefX, mDefY, mMin, mMax;
};

class HotkeyConfig : public ConfigOption {
public:
    HotkeyConfig(std::string name, std::string defaultKeys, KeyBindSettings settings = KeyBindSettings::INGAME_DEFAULT())
    : ConfigOption(std::move(name)), mKeyBind(std::move(defaultKeys), settings) {}
    [[nodiscard]] Kind kind() const override { return Kind::Hotkey; }

    [[nodiscard]] KeyBind&       getKeyBind() { return mKeyBind; }
    [[nodiscard]] KeyBind const& getKeyBind() const { return mKeyBind; }
    [[nodiscard]] bool           isHeld() const { return mKeyBind.isKeyBindHeld(); }

    [[nodiscard]] nlohmann::json toJson() const override { return mKeyBind.toJson(); }
    void                         fromJson(nlohmann::json const& j) override { mKeyBind.fromJson(j); }
    [[nodiscard]] bool           isModified() const override { return mKeyBind.isModified(); }
    void                         resetToDefault() override { mKeyBind.resetToDefault(); }
    [[nodiscard]] std::string    valueString() const override { return mKeyBind.keysString(); }
    bool setValueFromString(std::string const& s) override { return mKeyBind.setKeysFromString(s); }

private:
    KeyBind mKeyBind;
};

// A boolean with its own toggle hotkey (malilib HotkeyedBooleanConfig).
class HotkeyedBooleanConfig : public BooleanConfig {
public:
    HotkeyedBooleanConfig(
        std::string     name,
        bool            def,
        std::string     defaultKeys,
        KeyBindSettings settings = KeyBindSettings::INGAME_DEFAULT()
    );
    [[nodiscard]] Kind kind() const override { return Kind::HotkeyedBoolean; }

    [[nodiscard]] KeyBind&       getKeyBind() { return mKeyBind; }
    [[nodiscard]] KeyBind const& getKeyBind() const { return mKeyBind; }

    [[nodiscard]] nlohmann::json toJson() const override;
    void                         fromJson(nlohmann::json const& j) override;
    [[nodiscard]] bool           isModified() const override { return BooleanConfig::isModified() || mKeyBind.isModified(); }
    void                         resetToDefault() override {
        BooleanConfig::resetToDefault();
        mKeyBind.resetToDefault();
    }

private:
    KeyBind mKeyBind;
};

// Shows "<name> ON/OFF" as a HUD message and toggles the value
// (malilib ToggleBooleanWithMessageKeyCallback).
KeyBind::Callback toggleWithMessage(BooleanConfig& cfg);

} // namespace minihud::config
