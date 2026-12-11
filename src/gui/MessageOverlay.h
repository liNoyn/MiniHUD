// SPDX-License-Identifier: LGPL-3.0-only
// Short on-screen messages (malilib's MessageDispatcher / toast area): the
// "Toggled X ON" feedback of hotkeys and other notices.
#pragma once

#include <chrono>
#include <deque>
#include <mutex>
#include <string>

namespace minihud::gui {

class Gui2d;

class MessageOverlay {
public:
    static MessageOverlay& get();

    void add(std::string text, int durationMs);
    void render(Gui2d& g);
    void clear();

private:
    struct Message {
        std::string                           text;
        std::chrono::steady_clock::time_point expires;
    };
    std::mutex          mMutex;
    std::deque<Message> mMessages;
};

} // namespace minihud::gui
