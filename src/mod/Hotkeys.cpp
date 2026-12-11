// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.event.KeyCallbacks (maruohon/minihud, LGPL-3.0).
#include "mod/Hotkeys.h"

#include "config/Configs.h"
#include "data/DataStorage.h"
#include "gui/ConfigScreen.h"
#include "gui/GuiManager.h"
#include "gui/ShapeScreens.h"
#include "shape/ShapeManager.h"

#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"

namespace minihud::hotkeys {

void install() {
    using namespace config::Hotkeys;
    OPEN_CONFIG_GUI.getKeyBind().setCallback([](KeyAction) {
        if (gui::GuiManager::get().isOpen()) return false;
        gui::openConfigScreen();
        return true;
    });
    OPEN_SHAPE_EDITOR.getKeyBind().setCallback([](KeyAction) {
        if (gui::GuiManager::get().isOpen()) return false;
        gui::openShapeEditor();
        return true;
    });
    OPEN_SHAPE_MANAGER.getKeyBind().setCallback([](KeyAction) {
        if (gui::GuiManager::get().isOpen()) return false;
        gui::openShapeManager();
        return true;
    });
    SET_DISTANCE_REFERENCE_POINT.getKeyBind().setCallback([](KeyAction) {
        return data::DataStorage::get().setDistanceReferencePoint();
    });
    // MiniHUD 1.21: move the selected shape to the player's position
    MOVE_SHAPE_TO_PLAYER.getKeyBind().setCallback([](KeyAction) {
        auto ci = ll::service::getClientInstance();
        if (!ci || !ci->getLocalPlayer()) return false;
        auto* shape = shape::ShapeManager::get().getSelectedShape();
        if (!shape) return false;
        Vec3 const p = ci->getLocalPlayer()->getFeetPos();
        shape->moveTo({p.x, p.y, p.z});
        data::DataStorage::get().markWorldDataDirty();
        return true;
    });
}

} // namespace minihud::hotkeys
