// SPDX-License-Identifier: LGPL-3.0-only
// Screen stack drawn over the HUD. The approach (drawing on the hud_screen
// after the UI render, releasing the mouse and swallowing input while a
// screen is open) follows ch1-k-mc/BetterF3-Bedrock's GuiManager (MIT).
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "gui/Widgets.h"

namespace minihud::gui {

class GuiManager {
public:
    static GuiManager& get();

    bool install();
    void uninstall();

    void open(std::unique_ptr<Screen> s);
    // Shows `s` instead of the top screen.
    void replace(std::unique_ptr<Screen> s);
    void back();
    void closeAll();
    [[nodiscard]] bool    isOpen() const { return !mStack.empty(); }
    [[nodiscard]] Screen* top() const { return mStack.empty() ? nullptr : mStack.back().get(); }

    void render(Gui2d& g);

    // Input routed from the InputHandler; return true when consumed.
    bool onKey(int vk, bool down);
    bool onMouseButton(MouseButton b, bool down);
    void onMouseMove(float x, float y);
    void onScroll(float delta);

private:
    std::vector<std::unique_ptr<Screen>> mStack;
    std::vector<std::unique_ptr<Screen>> mGraveyard; // destroyed next frame (an action may run inside them)
    float                                mMouseX = 0, mMouseY = 0; // game GUI units
    float                                mScale = 1;               // game GUI units per layout unit
    float                                mLastW = 0, mLastH = 0;
};

} // namespace minihud::gui
