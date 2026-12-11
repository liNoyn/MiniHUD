// SPDX-License-Identifier: LGPL-3.0-only
// Game-independent position types so the renderer/shape logic stays testable
// without the Bedrock SDK.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>

#include "util/Direction.h"

namespace minihud {

struct DVec3 {
    double x = 0, y = 0, z = 0;

    constexpr DVec3 operator+(DVec3 const& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr DVec3 operator-(DVec3 const& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr DVec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    constexpr bool  operator==(DVec3 const&) const = default;
    [[nodiscard]] constexpr double distSq(double ox, double oy, double oz) const {
        double dx = x - ox, dy = y - oy, dz = z - oz;
        return dx * dx + dy * dy + dz * dz;
    }
    [[nodiscard]] constexpr double distSq(DVec3 const& o) const { return distSq(o.x, o.y, o.z); }
};

struct BPos {
    int x = 0, y = 0, z = 0;

    constexpr bool operator==(BPos const&) const = default;
    constexpr auto operator<=>(BPos const&) const = default;
    [[nodiscard]] constexpr BPos offset(Direction d, int n = 1) const {
        return {x + xOffset(d) * n, y + yOffset(d) * n, z + zOffset(d) * n};
    }
    [[nodiscard]] constexpr BPos add(int dx, int dy, int dz) const { return {x + dx, y + dy, z + dz}; }
    static BPos ofFloored(double x, double y, double z) {
        return {static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), static_cast<int>(std::floor(z))};
    }
    static BPos ofFloored(DVec3 const& v) { return ofFloored(v.x, v.y, v.z); }
};

struct BPosHash {
    std::size_t operator()(BPos const& p) const noexcept {
        std::uint64_t h = static_cast<std::uint32_t>(p.x);
        h               = h * 0x9E3779B97F4A7C15ull ^ static_cast<std::uint32_t>(p.y);
        h               = h * 0x9E3779B97F4A7C15ull ^ static_cast<std::uint32_t>(p.z);
        return static_cast<std::size_t>(h ^ (h >> 29));
    }
};

struct ChunkPos {
    int  x = 0, z = 0;
    constexpr bool operator==(ChunkPos const&) const = default;
    constexpr auto operator<=>(ChunkPos const&) const = default;
    [[nodiscard]] constexpr std::int64_t asLong() const {
        return (static_cast<std::int64_t>(x) & 0xFFFFFFFFll) | ((static_cast<std::int64_t>(z) & 0xFFFFFFFFll) << 32);
    }
    static constexpr ChunkPos fromLong(std::int64_t v) {
        return {static_cast<int>(static_cast<std::int32_t>(v & 0xFFFFFFFFll)), static_cast<int>(static_cast<std::int32_t>(v >> 32))};
    }
};

struct ChunkPosHash {
    std::size_t operator()(ChunkPos const& p) const noexcept { return std::hash<std::int64_t>{}(p.asLong()); }
};

inline int floorDiv16(int v) { return v >> 4; } // arithmetic shift == floor division for two's complement

inline double wrapDegrees(double v) {
    v = std::fmod(v, 360.0);
    if (v >= 180.0) v -= 360.0;
    if (v < -180.0) v += 360.0;
    return v;
}

} // namespace minihud
