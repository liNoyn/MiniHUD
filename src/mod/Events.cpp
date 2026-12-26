// SPDX-License-Identifier: LGPL-3.0-only
// Game event wiring: MiniHUD's malilib event handlers (ClientTickHandler,
// RenderHandler, WorldLoadListener) on LeviLamina events.
#include "mod/Events.h"

#include "gui/ItemPreviews.h"

#include <vector>

#include <Windows.h>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/event/client/ClientJoinLevelEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "ll/api/event/world/ClientLevelTickEvent.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/screens/ScreenView.h"

#include "config/ConfigStorage.h"
#include "config/Configs.h"
#include "data/ClientStats.h"
#include "data/DataStorage.h"
#include "net/ServerLink.h"
#include "data/ServerSampler.h"
#include "data/ServerTargetData.h"
#include "render/TextPlates.h"
#include "gui/Gui2d.h"
#include "gui/GuiManager.h"
#include "gui/MessageOverlay.h"
#include "hud/InfoLines.h"
#include "mod/HarnessLink.h"
#include "mod/MenuLink.h"
#include "gui/ConfigScreen.h"
#include "util/Lang.h"

namespace minihud::events {

namespace {

std::vector<ll::event::ListenerPtr> gListeners;
std::vector<TickCallback>           gTickCallbacks;
std::vector<FrameCallback>          gFrameCallbacks;
std::vector<WorldCallback>          gJoinCallbacks;
std::vector<WorldCallback>          gLeaveCallbacks;
int                                 gLangCheck = 0;
std::string                         gLastTopScreen;

// The vanilla screens that show an inventory (MiniHUD: AbstractContainerScreen).
bool isContainerScreen(std::string const& name) {
    static constexpr char const* kParts[] = {
        "inventory", "chest", "container", "furnace", "smoker", "hopper", "dispenser", "dropper", "barrel", "shulker",
        "crafting", "crafter", "anvil", "grindstone", "loom", "cartography", "smithing", "stonecutter", "brewing",
        "enchanting", "beacon", "trade", "horse"};
    for (auto const* p : kParts) {
        if (name.find(p) != std::string::npos) return true;
    }
    return false;
}

bool windowInFront() {
    DWORD pid = 0;
    HWND  wnd = GetForegroundWindow();
    return wnd && GetWindowThreadProcessId(wnd, &pid) && pid == GetCurrentProcessId();
}

} // namespace

void onClientTick(TickCallback cb) { gTickCallbacks.push_back(std::move(cb)); }
void onHudFrame(FrameCallback cb) { gFrameCallbacks.push_back(std::move(cb)); }
void onWorldJoin(WorldCallback cb) { gJoinCallbacks.push_back(std::move(cb)); }
void onWorldLeave(WorldCallback cb) { gLeaveCallbacks.push_back(std::move(cb)); }

bool install() {
    auto& bus = ll::event::EventBus::getInstance();

    gListeners.push_back(bus.emplaceListener<ll::event::AfterUIRenderEvent>([](ll::event::AfterUIRenderEvent& e) {
        auto ci = ll::service::getClientInstance();
        if (static int frames = 0; frames++ % 60 == 0) { // on the title screen too, for what other mods show
            Lang::get().refresh(config::Generic::LANGUAGE.getValue());
            harness_link::followLanguage();
        }
        harness_link::onFrame();
        if (menu_link::onFrame() && !gui::GuiManager::get().isOpen()) gui::openConfigScreen();
        if (!ci) return;
        std::string const name = e.screenView().getScreenName();
        std::string const top  = ci->getTopScreenName();
        if (top != gLastTopScreen) {
            // a new screen: forget the hovered slot of the previous one
            previews::clearHover();
            gLastTopScreen = top;
        }
        if (!ci->getLocalPlayer() && gui::GuiManager::get().isOpen()) { // opened on the title screen
            if (top != "start_screen") {
                gui::GuiManager::get().closeAll(); // the game went on to another screen
            } else if (name == top) {
                gui::Gui2d g(e.uiRenderContext(), *ci);
                gui::GuiManager::get().render(g);
            }
            return;
        }
        if (name != "hud_screen") {
            // the top most vanilla screen: item previews and, with
            // hudDisplayInventory, the info lines over a container screen
            if (name != top || !ci->getLocalPlayer()) return;
            gui::Gui2d g(e.uiRenderContext(), *ci);
            if (config::Generic::HUD_DISPLAY_INVENTORY.getBooleanValue() && isContainerScreen(top) && !gui::GuiManager::get().isOpen())
                hud::InfoLines::get().render(g);
            auto const mouse = e.screenView().mPointerLocationPrevious.get();
            previews::renderScreen(g, mouse.x, mouse.y);
            return;
        }
        gui::Gui2d g(e.uiRenderContext(), *ci);
        data::ClientStats::onFrame();
        if (ci->getLocalPlayer()) render::drawTextPlates(g); // world text plates under the HUD text
        for (auto& cb : gFrameCallbacks) cb(g);
        // The info lines are hidden while a MiniHUD screen is open, so they
        // don't show through the screen's widgets; MiniHUD 1.21 also hides
        // them under the chat (hudDisplayChat) and other vanilla screens.
        bool const hudTop  = top == "hud_screen" || top.empty();
        bool const chatTop = top.find("chat") != std::string::npos;
        // Another mod's screen (Item Scroller, WorldAtlas, ...) frees the mouse
        // without a vanilla screen on top; a game in the background keeps the lines.
        bool const otherScreen = hudTop && !ci->getMouseGrabbed() && windowInFront();
        if (ci->getLocalPlayer() && !gui::GuiManager::get().isOpen() && !otherScreen
            && (hudTop || (chatTop && config::Generic::HUD_DISPLAY_CHAT.getBooleanValue()))) {
            hud::InfoLines::get().render(g);
        }
        if (ci->getLocalPlayer() && hudTop && !gui::GuiManager::get().isOpen()) previews::renderHud(g);
        gui::GuiManager::get().render(g);
        gui::MessageOverlay::get().render(g); // above the screens, like malilib's messages
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::ClientLevelTickEvent>([](ll::event::ClientLevelTickEvent&) {
        auto& ds = data::DataStorage::get();
        if (!ds.isWorldLoaded()) return;
        ds.onClientTick();
        net::ServerLink::tick();
        hud::InfoLines::get().onClientTick();
        // "auto": follow the game's language when it is changed
        if (++gLangCheck % 40 == 0) Lang::get().refresh(config::Generic::LANGUAGE.getValue());
        for (auto& cb : gTickCallbacks) cb();
        harness_link::onClientTick();
        if (ds.clientTick() % 200 == 0) ds.saveWorldDataIfDirty();
        if (!gui::GuiManager::get().isOpen()) config::saveIfDirty();
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::ClientJoinLevelEvent>([](ll::event::ClientJoinLevelEvent&) {
        net::ServerLink::reset();
        data::ServerSampler::clear();
        data::ServerTargetData::clear();
        data::ClientStats::clear();
        data::DataStorage::get().onWorldJoin();
        for (auto& cb : gJoinCallbacks) cb();
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::ClientExitLevelEvent>([](ll::event::ClientExitLevelEvent&) {
        for (auto& cb : gLeaveCallbacks) cb();
        data::DataStorage::get().onWorldLeave();
        hud::InfoLines::get().clear();
        net::ServerLink::reset();
        data::ServerSampler::clear();
        data::ServerTargetData::clear();
        data::ClientStats::clear();
        gui::MessageOverlay::get().clear();
        config::saveIfDirty();
    }));
    return true;
}

void uninstall() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& l : gListeners) bus.removeListener(l);
    gListeners.clear();
}

} // namespace minihud::events
