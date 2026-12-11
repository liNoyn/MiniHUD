// SPDX-License-Identifier: LGPL-3.0-only
// Port of malilib's Color4f (maruohon/malilib, LGPL-3.0) to C++.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace minihud {

struct Color4f {
    float         r = 1.f, g = 1.f, b = 1.f, a = 1.f;
    std::uint32_t intValue = 0xFFFFFFFFu;

    static Color4f fromColor(std::uint32_t argb) {
        Color4f c;
        c.a        = static_cast<float>((argb >> 24) & 0xFF) / 255.f;
        c.r        = static_cast<float>((argb >> 16) & 0xFF) / 255.f;
        c.g        = static_cast<float>((argb >> 8) & 0xFF) / 255.f;
        c.b        = static_cast<float>(argb & 0xFF) / 255.f;
        c.intValue = argb;
        return c;
    }

    static Color4f fromFloats(float r, float g, float b, float a) {
        auto clamp = [](float v) { return std::clamp(v, 0.f, 1.f); };
        auto byte  = [&](float v) { return static_cast<std::uint32_t>(clamp(v) * 255.f + 0.5f); };
        return fromColor((byte(a) << 24) | (byte(r) << 16) | (byte(g) << 8) | byte(b));
    }

    [[nodiscard]] Color4f withAlpha(float alpha) const { return fromFloats(r, g, b, alpha); }

    // Parses "#AARRGGBB", "#RRGGBB", "0xAARRGGBB" or a plain (hex) number.
    static std::optional<std::uint32_t> parse(std::string_view s) {
        while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
        while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
        bool hex = false;
        if (!s.empty() && s.front() == '#') {
            s.remove_prefix(1);
            hex = true;
        } else if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            s.remove_prefix(2);
            hex = true;
        }
        if (s.empty() || s.size() > 10) return std::nullopt;
        std::uint64_t value = 0;
        for (char ch : s) {
            int digit;
            if (ch >= '0' && ch <= '9') digit = ch - '0';
            else if (hex && ch >= 'a' && ch <= 'f') digit = ch - 'a' + 10;
            else if (hex && ch >= 'A' && ch <= 'F') digit = ch - 'A' + 10;
            else return std::nullopt;
            value = value * (hex ? 16 : 10) + static_cast<std::uint64_t>(digit);
        }
        if (hex && s.size() <= 6) value |= 0xFF000000ull; // #RRGGBB is opaque
        if (value > 0xFFFFFFFFull) return std::nullopt;
        return static_cast<std::uint32_t>(value);
    }

    static Color4f getColorFromString(std::string_view s, std::uint32_t fallback) {
        return fromColor(parse(s).value_or(fallback));
    }

    static std::string toHexString(std::uint32_t argb) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "#%08X", argb);
        return buf;
    }

    static Color4f const WHITE;
};

inline Color4f const Color4f::WHITE = Color4f::fromColor(0xFFFFFFFFu);

} // namespace minihud
