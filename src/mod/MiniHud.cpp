// SPDX-License-Identifier: LGPL-3.0-only
#include "mod/MiniHud.h"

#include "gui/ItemPreviews.h"
#include "hud/Tooltips.h"

#include "ll/api/mod/RegisterHelper.h"

#include "config/ConfigStorage.h"
#include "config/Configs.h"
#include "data/ClientStats.h"
#include "data/DataStorage.h"
#include "data/PositionData.h"
#include "gui/GuiManager.h"
#include "input/InputHandler.h"
#include "mod/Command.h"
#include "mod/Events.h"
#include "mod/HarnessLink.h"
#include "mod/MenuLink.h"
#include "mod/Hotkeys.h"
#include "render/Overlays.h"
#include "render/WorldRenderer.h"
#include "shape/ShapeManager.h"
#include "util/Lang.h"
#include "util/Log.h"

namespace minihud {

MiniHud& MiniHud::getInstance() {
    static MiniHud instance;
    return instance;
}

bool MiniHud::load() {
    config::init();
    config::setConfigDir(getSelf().getConfigDir());
    config::load();
    Lang::get().load(getSelf().getModDir() / "assets" / "lang", config::Generic::LANGUAGE.getValue());
    return true;
}

bool MiniHud::enable() {
    bool ok = true;
    ok &= data::DataStorage::get().install();
    ok &= data::ClientStats::install();
    ok &= data::PositionData::get().install();
    ok &= render::WorldRenderer::get().install();
    render::overlays::registerAll();
    shape::ShapeManager::get().init();
    hotkeys::install();
    ok &= command::install();
    ok &= gui::GuiManager::get().install();
    ok &= input::install();
    ok &= events::install();
    ok &= tooltips::install();
    ok &= previews::install();
    if (!ok) log::warn("Some MiniHUD hooks could not be installed; parts of the mod may not work");
    harness_link::connect();
    log::info("MiniHUD {} enabled", MINIHUD_VERSION);
    return true;
}

bool MiniHud::disable() {
    harness_link::disconnect();
    menu_link::disconnect();
    command::uninstall();
    tooltips::uninstall();
    previews::uninstall();
    events::uninstall();
    input::uninstall();
    gui::GuiManager::get().uninstall();
    render::overlays::unregisterAll();
    render::WorldRenderer::get().uninstall();
    data::PositionData::get().uninstall();
    data::ClientStats::uninstall();
    data::DataStorage::get().saveWorldData();
    data::DataStorage::get().uninstall();
    config::save();
    return true;
}

} // namespace minihud

LL_REGISTER_MOD(minihud::MiniHud, minihud::MiniHud::getInstance());
