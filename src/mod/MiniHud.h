// SPDX-License-Identifier: LGPL-3.0-only
#pragma once

#include "ll/api/mod/NativeMod.h"

namespace minihud {

class MiniHud {
public:
    static MiniHud& getInstance();

    MiniHud() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();

private:
    ll::mod::NativeMod& mSelf;
};

} // namespace minihud
