// SPDX-License-Identifier: LGPL-3.0-only
#include "gui/MessageOverlay.h"

#include <algorithm>

#include "gui/Gui2d.h"
#include "gui/Theme.h"
#include "gui/Widgets.h"

namespace minihud::gui {

MessageOverlay& MessageOverlay::get() {
    static MessageOverlay instance;
    return instance;
}

void MessageOverlay::add(std::string text, int durationMs) {
    std::lock_guard lock(mMutex);
    mMessages.push_back({std::move(text), std::chrono::steady_clock::now() + std::chrono::milliseconds(durationMs)});
    while (mMessages.size() > 5) mMessages.pop_front();
}

void MessageOverlay::clear() {
    std::lock_guard lock(mMutex);
    mMessages.clear();
}

void MessageOverlay::render(Gui2d& g) {
    std::lock_guard lock(mMutex);
    auto const      now = std::chrono::steady_clock::now();
    std::erase_if(mMessages, [&](Message const& m) { return m.expires <= now; });
    if (mMessages.empty()) return;
    // Centered, a bit below the middle of the screen (malilib's default message area).
    float y = g.height() * 0.5f + 30.f;
    for (auto const& m : mMessages) {
        float const w = g.textWidth(m.text);
        float const x = (g.width() - w) * 0.5f;
        // Item Scroller's tooltip box
        Rect const r{x - 4.f, y - 3.f, w + 8.f, Gui2d::fontHeight() + 5.f};
        theme::fill(g, r, theme::kEdge);
        theme::fill(g, theme::inset(r, 0.5f), theme::kTipLine);
        theme::fill(g, theme::inset(r, 1.f), theme::kTipBg);
        g.text(m.text, x, y, 0xFFFFFFFF, false);
        y += Gui2d::fontHeight() + 4.f;
    }
}

} // namespace minihud::gui
