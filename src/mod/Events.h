// SPDX-License-Identifier: LGPL-3.0-only
#pragma once

#include <functional>

namespace minihud::gui {
class Gui2d;
}

namespace minihud::events {

using TickCallback  = std::function<void()>;
using FrameCallback = std::function<void(gui::Gui2d&)>;
using WorldCallback = std::function<void()>;

bool install();
void uninstall();

// Extra listeners for the other subsystems (overlays, shapes).
void onClientTick(TickCallback cb);
void onHudFrame(FrameCallback cb);
void onWorldJoin(WorldCallback cb);
void onWorldLeave(WorldCallback cb);

} // namespace minihud::events
