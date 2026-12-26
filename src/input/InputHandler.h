// SPDX-License-Identifier: LGPL-3.0-only
// Feeds LeviLamina's key/mouse events to the keybinds (malilib's
// KeyBindManager/InputDispatcher) and to an open MiniHUD screen.
#pragma once

#include <functional>
#include <vector>

namespace minihud::input {

bool install();
void uninstall();

[[nodiscard]] bool isKeyDown(int vk);
[[nodiscard]] bool isShiftDown();
[[nodiscard]] bool isCtrlDown();
[[nodiscard]] bool isAltDown();
[[nodiscard]] std::vector<int> const& pressedKeys();

// True when the game's own HUD is the top screen (malilib "in game").
[[nodiscard]] bool isInGame();
[[nodiscard]] bool isOnTitle(); // the title screen, outside a world

// Key capture for editing a hotkey in the config screen: while active,
// every key goes to the callback (down/up) and nothing else sees it.
void startCapture(std::function<void(int vk, bool down)> cb);
void stopCapture();
[[nodiscard]] bool isCapturing();

// Forget the held keys (world exit, focus loss).
void reset();

} // namespace minihud::input
