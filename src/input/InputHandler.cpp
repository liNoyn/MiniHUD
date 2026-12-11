// SPDX-License-Identifier: LGPL-3.0-only
#include "input/InputHandler.h"

#include <algorithm>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/GuiData.h"
#include "mc/deps/input/MouseAction.h"

#include "config/Configs.h"
#include "gui/GuiManager.h"
#include "input/KeyCodes.h"

namespace minihud::input {

namespace {

std::vector<ll::event::ListenerPtr>     gListeners;
std::vector<int>                        gPressed;
std::function<void(int vk, bool down)> gCapture;

float guiScale() {
    auto ci = ll::service::getClientInstance();
    if (!ci) return 1.f;
    float const s = ci->getGuiData()->mGuiScale;
    return s > 0 ? s : 1.f;
}

bool dispatchKeyBinds(int vk, bool down) {
    bool const ingame    = isInGame() && !gui::GuiManager::get().isOpen();
    bool const guiOpen   = gui::GuiManager::get().isOpen() || !isInGame();
    bool       cancel    = false;
    for (KeyBind* kb : config::allKeyBinds()) {
        bool contextOk = false;
        switch (kb->settings().context) {
        case KeyContext::INGAME: contextOk = ingame; break;
        case KeyContext::GUI: contextOk = guiOpen; break;
        case KeyContext::ANY: contextOk = true; break;
        }
        if (kb->update(gPressed, vk, down, contextOk)) cancel = true;
    }
    return cancel;
}

void onKey(ll::event::KeyInputEvent& e) {
    int const  vk   = keys::normalize(e.keyCode());
    bool const down = e.isDown();
    bool const held = std::find(gPressed.begin(), gPressed.end(), vk) != gPressed.end();
    bool const repeat = down && held;

    if (down && !held) gPressed.push_back(vk);
    if (!down) std::erase(gPressed, vk);

    if (gCapture) {
        if (!repeat) gCapture(vk, down);
        e.cancel();
        return;
    }

    auto& gm = gui::GuiManager::get();
    if (gm.isOpen()) {
        // Hotkeys with a GUI context (e.g. opening the config screen from
        // another screen) still get to see the key.
        if (!repeat) dispatchKeyBinds(vk, down);
        if (gm.isOpen()) {
            gm.onKey(vk, down);
            e.cancel();
        }
        return;
    }

    if (e.isCancelled() || repeat) return;
    if (dispatchKeyBinds(vk, down)) e.cancel();
}

void onMouse(ll::event::MouseInputEvent& e) {
    auto& gm = gui::GuiManager::get();
    if (!gm.isOpen()) return;
    int const   action = static_cast<int>(e.actionButtonId());
    float const s      = guiScale();
    switch (action) {
    case MouseAction::ActionMove: gm.onMouseMove(static_cast<float>(e.x()) / s, static_cast<float>(e.y()) / s); break;
    case MouseAction::ActionWheel: gm.onScroll(static_cast<float>(e.buttonData()) > 0 ? 1.f : -1.f); break;
    case MouseAction::ActionLeft:
    case MouseAction::ActionRight:
    case MouseAction::ActionMiddle: {
        auto const button = action == MouseAction::ActionLeft    ? gui::MouseButton::Left
                          : action == MouseAction::ActionRight ? gui::MouseButton::Right
                                                               : gui::MouseButton::Middle;
        gm.onMouseButton(button, e.buttonData() == MouseAction::DataDown);
        break;
    }
    default: break;
    }
    e.cancel();
}

} // namespace

bool install() {
    auto& bus = ll::event::EventBus::getInstance();
    gListeners.push_back(bus.emplaceListener<ll::event::KeyInputEvent>(onKey, ll::event::EventPriority::High));
    gListeners.push_back(bus.emplaceListener<ll::event::MouseInputEvent>(onMouse, ll::event::EventPriority::High));
    gListeners.push_back(bus.emplaceListener<ll::event::ClientExitLevelEvent>([](ll::event::ClientExitLevelEvent&) {
        gui::GuiManager::get().closeAll();
        reset();
    }));
    return true;
}

void uninstall() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& l : gListeners) bus.removeListener(l);
    gListeners.clear();
}

bool isKeyDown(int vk) { return std::find(gPressed.begin(), gPressed.end(), keys::normalize(vk)) != gPressed.end(); }
bool isShiftDown() { return isKeyDown(keys::SHIFT); }
bool isCtrlDown() { return isKeyDown(keys::CONTROL); }
bool isAltDown() { return isKeyDown(keys::ALT); }
std::vector<int> const& pressedKeys() { return gPressed; }

bool isInGame() {
    auto ci = ll::service::getClientInstance();
    return ci && ci->getLocalPlayer() != nullptr && ci->getTopScreenName() == "hud_screen";
}

void startCapture(std::function<void(int, bool)> cb) { gCapture = std::move(cb); }
void stopCapture() { gCapture = nullptr; }
bool isCapturing() { return static_cast<bool>(gCapture); }

void reset() {
    gPressed.clear();
    gCapture = nullptr;
    for (KeyBind* kb : config::allKeyBinds()) kb->reset();
}

} // namespace minihud::input
