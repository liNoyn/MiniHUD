// SPDX-License-Identifier: LGPL-3.0-only
#include "gui/GuiManager.h"

#include <algorithm>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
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
        if (auto ci = ll::service::getClientInstance()) ci->releaseMouse();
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
        if (auto ci = ll::service::getClientInstance()) ci->grabMouse();
    }
    config::markDirty();
}

void GuiManager::render(Gui2d& g) {
    mGraveyard.clear();
    Screen* s = top();
    if (!s) return;
    // The screens are laid out in screen pixels like Item Scroller's (one
    // layout unit is two pixels by default), not in the game's GUI units, and
    // their text uses the Ore UI font.
    float const px     = g.pixelsPerGuiUnit();
    double      wanted = config::Generic::CONFIG_SCREEN_SCALE.getDoubleValue();
    if (wanted <= 0.0) wanted = 2.0;
    mScale = std::clamp(static_cast<float>(wanted) / px, 0.1f, 4.f);
    auto const style = config::Generic::CONFIG_SCREEN_STYLE.getValue<UiStyle>();
    if ((style == UiStyle::JAVA) != theme::isJava()) {
        theme::useStyle(style);
        s->needsInit = true;
    }
    g.setScale(mScale);
    g.setUiFont(!theme::isJava()); // Java: the game font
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
    theme::fillLarge(g, 0.f, 0.f, g.width(), g.height(), theme::kBackdrop);
    s->render(g, mMouseX / mScale, mMouseY / mScale);
    g.setUiFont(false);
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
