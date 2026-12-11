// SPDX-License-Identifier: LGPL-3.0-only
// Translation lookup for the strings ported from MiniHUD's en_us.lang
// (assets/lang/<code>.json). Falls back to en_US and then to the key.
#pragma once

#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace minihud {

class Lang {
public:
    static Lang& get();

    // code: "auto" (the game's language), "en_US", "ja_JP", ...
    void load(std::filesystem::path const& dir, std::string const& code);
    void setCode(std::string const& code);
    // Follows a change of the setting or, with "auto", of the game language.
    void refresh(std::string const& setting);
    [[nodiscard]] std::string code() const;

    [[nodiscard]] bool        has(std::string_view key) const;
    [[nodiscard]] std::string translate(std::string_view key) const;
    [[nodiscard]] std::string translate(std::string_view key, std::vector<std::string> const& args) const;

private:
    using Map = std::unordered_map<std::string, std::string>;
    struct Tables {
        std::string code = "en_US";
        Map         current;
    };

    [[nodiscard]] std::shared_ptr<Tables const> tables() const;
    [[nodiscard]] std::string                   resolve(std::string const& setting) const;

    std::filesystem::path         mDir;
    std::string                   mSetting   = "auto";
    bool                          mGameReady = false;
    Map                           mFallback;
    mutable std::mutex            mMutex;
    std::shared_ptr<Tables const> mTables = std::make_shared<Tables>();
};

inline std::string tr(std::string_view key) { return Lang::get().translate(key); }
inline std::string tr(std::string_view key, std::vector<std::string> const& args) { return Lang::get().translate(key, args); }

} // namespace minihud
