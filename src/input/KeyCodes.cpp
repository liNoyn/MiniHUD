// SPDX-License-Identifier: LGPL-3.0-only
#include "input/KeyCodes.h"

#include <array>
#include <utility>

#include "util/StringUtils.h"

namespace minihud::keys {

namespace {

struct Named {
    std::string_view name;
    int              vk;
};

// First entry for a code is the canonical name used when saving.
constexpr std::array<Named, 74> kNames{{
    {"SHIFT", SHIFT},
    {"LEFT_SHIFT", SHIFT},
    {"RIGHT_SHIFT", SHIFT},
    {"CONTROL", CONTROL},
    {"LEFT_CONTROL", CONTROL},
    {"RIGHT_CONTROL", CONTROL},
    {"CTRL", CONTROL},
    {"ALT", ALT},
    {"LEFT_ALT", ALT},
    {"RIGHT_ALT", ALT},
    {"BACKSPACE", BACKSPACE},
    {"TAB", TAB},
    {"ENTER", ENTER},
    {"RETURN", ENTER},
    {"ESCAPE", ESCAPE},
    {"SPACE", SPACE},
    {"PAGE_UP", PAGE_UP},
    {"PAGE_DOWN", PAGE_DOWN},
    {"END", END},
    {"HOME", HOME},
    {"LEFT", LEFT},
    {"UP", UP},
    {"RIGHT", RIGHT},
    {"DOWN", DOWN},
    {"INSERT", INSERT},
    {"DELETE", DELETE_},
    {"PAUSE", 0x13},
    {"CAPS_LOCK", 0x14},
    {"PRINT_SCREEN", 0x2C},
    {"LEFT_SUPER", 0x5B},
    {"RIGHT_SUPER", 0x5C},
    {"MENU", 0x5D},
    {"KP_0", 0x60},
    {"KP_1", 0x61},
    {"KP_2", 0x62},
    {"KP_3", 0x63},
    {"KP_4", 0x64},
    {"KP_5", 0x65},
    {"KP_6", 0x66},
    {"KP_7", 0x67},
    {"KP_8", 0x68},
    {"KP_9", 0x69},
    {"KP_MULTIPLY", 0x6A},
    {"KP_ADD", 0x6B},
    {"KP_SUBTRACT", 0x6D},
    {"KP_DECIMAL", 0x6E},
    {"KP_DIVIDE", 0x6F},
    {"NUM_LOCK", 0x90},
    {"SCROLL_LOCK", 0x91},
    {"SEMICOLON", 0xBA},
    {"EQUAL", 0xBB},
    {"COMMA", 0xBC},
    {"MINUS", 0xBD},
    {"PERIOD", 0xBE},
    {"SLASH", 0xBF},
    {"GRAVE_ACCENT", 0xC0},
    {"LEFT_BRACKET", 0xDB},
    {"BACKSLASH", 0xDC},
    {"RIGHT_BRACKET", 0xDD},
    {"APOSTROPHE", 0xDE},
    {"BUTTON_4", 0x05},
    {"BUTTON_5", 0x06},
    {"BUTTON_3", 0x04},
    {"F13", 0x7C},
    {"F14", 0x7D},
    {"F15", 0x7E},
    {"F16", 0x7F},
    {"F17", 0x80},
    {"F18", 0x81},
    {"F19", 0x82},
    {"F20", 0x83},
    {"F21", 0x84},
    {"F22", 0x85},
    {"F23", 0x86},
}};

} // namespace

int normalize(int vk) {
    switch (vk) {
    case 0xA0:
    case 0xA1: return SHIFT;
    case 0xA2:
    case 0xA3: return CONTROL;
    case 0xA4:
    case 0xA5: return ALT;
    default: return vk;
    }
}

std::optional<int> fromName(std::string_view raw) {
    std::string name = str::trim(raw);
    for (auto& c : name) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    if (name.empty()) return std::nullopt;
    if (name.size() == 1) {
        char c = name[0];
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return static_cast<int>(c);
    }
    if (name[0] == 'F' && name.size() <= 3) {
        int n = 0;
        for (std::size_t i = 1; i < name.size(); ++i) {
            if (name[i] < '0' || name[i] > '9') {
                n = -1;
                break;
            }
            n = n * 10 + (name[i] - '0');
        }
        if (n >= 1 && n <= 12) return F1 + n - 1;
    }
    for (auto const& n : kNames) {
        if (n.name == name) return n.vk;
    }
    // Raw code, e.g. "VK_0x5A" or "#90"
    if (name.size() > 1 && name[0] == '#') {
        int v = 0;
        for (std::size_t i = 1; i < name.size(); ++i) {
            if (name[i] < '0' || name[i] > '9') return std::nullopt;
            v = v * 10 + (name[i] - '0');
            if (v > 255) return std::nullopt;
        }
        return v;
    }
    return std::nullopt;
}

std::string toName(int vk) {
    vk = normalize(vk);
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, static_cast<char>(vk));
    if (vk >= F1 && vk < F1 + 12) return "F" + std::to_string(vk - F1 + 1);
    for (auto const& n : kNames) {
        if (n.vk == vk) return std::string(n.name);
    }
    return "#" + std::to_string(vk);
}

std::string toChar(int vk, bool shift) {
    if (vk >= 'A' && vk <= 'Z') return std::string(1, static_cast<char>(shift ? vk : vk - 'A' + 'a'));
    if (vk >= '0' && vk <= '9') {
        if (!shift) return std::string(1, static_cast<char>(vk));
        constexpr char const* shifted = ")!@#$%^&*(";
        return std::string(1, shifted[vk - '0']);
    }
    if (vk >= 0x60 && vk <= 0x69) return std::string(1, static_cast<char>('0' + vk - 0x60));
    switch (vk) {
    case SPACE: return " ";
    case 0xBA: return shift ? ":" : ";";
    case 0xBB: return shift ? "+" : "=";
    case 0xBC: return shift ? "<" : ",";
    case 0xBD: return shift ? "_" : "-";
    case 0xBE: return shift ? ">" : ".";
    case 0xBF: return shift ? "?" : "/";
    case 0xC0: return shift ? "~" : "`";
    case 0xDB: return shift ? "{" : "[";
    case 0xDC: return shift ? "|" : "\\";
    case 0xDD: return shift ? "}" : "]";
    case 0xDE: return shift ? "\"" : "'";
    case 0x6A: return "*";
    case 0x6B: return "+";
    case 0x6D: return "-";
    case 0x6E: return ".";
    case 0x6F: return "/";
    default: return {};
    }
}

} // namespace minihud::keys
