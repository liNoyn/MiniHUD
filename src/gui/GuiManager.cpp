// SPDX-License-Identifier: LGPL-3.0-only
#include "gui/GuiManager.h"

#include <algorithm>
#include <cmath>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/deps/application/AppPlatform.h"
#include "mc/deps/input/PointerType.h"

#include "config/ConfigStorage.h"
#include "config/Configs.h"
#include "gui/Gui2d.h"
#include "gui/Theme.h"
#include "input/InputHandler.h"
#include "input/KeyCodes.h"

namespace minihud::gui {

namespace {

bool gAllowGrab = true;
bool gHooked    = false;

} // namespace

// While a MiniHUD screen is open the game must not take the mouse back.
LL_TYPE_INSTANCE_HOOK(MiniHudGrabMouseHook, ll::memory::HookPriority::Normal, ClientInstance, &ClientInstance::$grabMouse, void) {
    if (!gAllowGrab) return;
    origin();
}

namespace {
// Grabbing the mouse in game play also hides the pointer, and releasing it
// does not show it again: show it (the arrow) while a MiniHUD screen is open.
void showPointer() {
    auto app = ll::service::getAppPlatform();
    if (!app) return;
    app->setMousePointerType(Bedrock::Input::PointerType::Arrow);
    app->showMousePointer();
}
} // namespace

GuiManager& GuiManager::get() {
    static GuiManager instance;
    return instance;
}

bool GuiManager::install() {
    if (!gHooked) gHooked = MiniHudGrabMouseHook::hook() == 0;
    return gHooked;
}

void GuiManager::uninstall() {
    closeAll();
    mGraveyard.clear();
    if (gHooked) MiniHudGrabMouseHook::unhook();
    gHooked = false;
}

void GuiManager::open(std::unique_ptr<Screen> s) {
    bool const first = mStack.empty();
    s->needsInit     = true;
    mStack.push_back(std::move(s));
    if (first) {
        gAllowGrab = false;
        if (auto ci = ll::service::getClientInstance(); ci && ci->getLocalPlayer()) ci->releaseMouse();
        showPointer();
    }
}

void GuiManager::replace(std::unique_ptr<Screen> s) {
    if (mStack.empty()) {
        open(std::move(s));
        return;
    }
    mStack.back()->onClose();
    mGraveyard.push_back(std::move(mStack.back()));
    s->needsInit  = true;
    mStack.back() = std::move(s);
}

void GuiManager::back() {
    if (mStack.empty()) return;
    mStack.back()->onClose();
    mGraveyard.push_back(std::move(mStack.back()));
    mStack.pop_back();
    if (mStack.empty()) closeAll();
    else mStack.back()->needsInit = true;
}

void GuiManager::closeAll() {
    while (!mStack.empty()) {
        mStack.back()->onClose();
        mGraveyard.push_back(std::move(mStack.back()));
        mStack.pop_back();
    }
    if (!gAllowGrab) {
        gAllowGrab = true;
        // the title screen keeps the pointer
        if (auto ci = ll::service::getClientInstance(); ci && ci->getLocalPlayer()) ci->grabMouse();
    }
    config::markDirty();
    config::saveIfDirty(); // nothing else saves outside a world
}

void GuiManager::render(Gui2d& g) {
    mGraveyard.clear();
    Screen* s = top();
    if (!s) return;
    // One layout unit is one GUI pixel of Java: by default as large as Java's
    // automatic GUI scale, the largest that leaves 320 x 240 units.
    float const px     = g.pixelsPerGuiUnit();
    double      wanted = config::Generic::CONFIG_SCREEN_SCALE.getDoubleValue();
    if (wanted <= 0.0) wanted = std::max(1.f, std::floor(std::min(g.width() * px / 320.f, g.height() * px / 240.f)));
    mScale = std::clamp(static_cast<float>(wanted) / px, 0.1f, 4.f);
    g.setScale(mScale);
    setLayoutGui(&g);
    if (s->needsInit || g.width() != mLastW || g.height() != mLastH) {
        mLastW       = g.width();
        mLastH       = g.height();
        s->width     = mLastW;
        s->height    = mLastH;
        s->needsInit = false;
        s->clearWidgets();
        s->init();
    }
    // Dimmed background (GuiBase.drawBackground()), in strips: one
    // screen-sized rectangle isn't drawn by the UI render context.
    theme::fillLarge(g, 0.f, 0.f, g.width(), g.height(), input::isOnTitle() ? 0xFF000000 : theme::kBackdrop); // black without a world, as malilib
    s->render(g, mMouseX / mScale, mMouseY / mScale);
    setLayoutGui(nullptr);
    g.setScale(1.f);
}

bool GuiManager::onKey(int vk, bool down) {
    Screen* s = top();
    if (!s) return false;
    if (down) {
        if (!s->keyPressed(vk)) {
            auto text = keys::toChar(vk, input::isShiftDown());
            if (!text.empty()) s->charTyped(text);
        }
    } else {
        s->keyReleased(vk);
    }
    return true;
}

bool GuiManager::onMouseButton(MouseButton b, bool down) {
    Screen* s = top();
    if (!s) return false;
    if (down) s->mouseClicked(mMouseX / mScale, mMouseY / mScale, b);
    else s->mouseReleased(mMouseX / mScale, mMouseY / mScale, b);
    return true;
}

void GuiManager::onMouseMove(float x, float y) {
    mMouseX = x;
    mMouseY = y;
}

void GuiManager::onScroll(float delta) {
    if (Screen* s = top()) s->mouseScrolled(mMouseX / mScale, mMouseY / mScale, delta);
}

} // namespace minihud::gui
