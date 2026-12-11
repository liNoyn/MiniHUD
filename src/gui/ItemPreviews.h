// SPDX-License-Identifier: LGPL-3.0-only
// Shulker box / ender chest / map previews and the inventory preview
// (MiniHUD 1.21: shulkerBoxPreview, mapPreview, inventoryPreview).
#pragma once

namespace minihud::gui {
class Gui2d;
}

namespace minihud::previews {

bool install();
void uninstall();

// Item previews for the hovered slot of a container screen.
void renderScreen(gui::Gui2d& g, float mouseX, float mouseY);
// The inventory preview of the looked at block / entity (on the HUD).
void renderHud(gui::Gui2d& g);
// Forget the hovered slot (the screen changed).
void clearHover();

} // namespace minihud::previews
