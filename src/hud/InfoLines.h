// SPDX-License-Identifier: LGPL-3.0-only
// Port of the info line half of minihud.event.RenderHandler
// (maruohon/minihud, LGPL-3.0), drawn the way malilib's
// StringListRendererWidget draws it.
#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "config/Toggles.h"

namespace minihud::gui {
class Gui2d;
}

namespace minihud::hud {

class InfoLines {
public:
    static InfoLines& get();

    // RenderHandler.onClientTick()
    void onClientTick();
    // RenderHandler.onPostGameOverlayRender() + the widget's render
    void render(gui::Gui2d& g);

    void clear();

    [[nodiscard]] bool                            isEnabled() const { return mEnabled; }
    [[nodiscard]] std::vector<std::string> const& lines() const { return mLines; }

private:
    void updateFps();
    void updateLines();
    void addLine(std::string text) { mLines.push_back(std::move(text)); }
    void addLine(InfoLine type);
    void addBlockProperties();

    std::set<InfoLine>       mAddedTypes;
    std::vector<std::string> mLines;
    std::vector<std::uint32_t> mColors; // of each line, 0 = hudTextColor
    int                      mFps        = 0;
    int                      mFpsCounter = 0;
    std::int64_t             mFpsUpdateTime  = 0;
    std::int64_t             mInfoUpdateTime = 0;
    bool                     mEnabled        = false;
};

} // namespace minihud::hud
