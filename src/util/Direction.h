// SPDX-License-Identifier: LGPL-3.0-only
// Java-style block facing used by the MiniHUD renderers and shapes.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace minihud {

// Same order as Minecraft Java's EnumFacing: DOWN, UP, NORTH, SOUTH, WEST, EAST.
enum class Direction : std::uint8_t { DOWN, UP, NORTH, SOUTH, WEST, EAST };
enum class Axis : std::uint8_t { X, Y, Z };

struct DirInfo {
    int              dx, dy, dz;
    Axis             axis;
    std::string_view name;
};

inline constexpr std::array<DirInfo, 6> kDirInfo{{
    {0, -1, 0, Axis::Y, "DOWN"},
    {0, 1, 0, Axis::Y, "UP"},
    {0, 0, -1, Axis::Z, "NORTH"},
    {0, 0, 1, Axis::Z, "SOUTH"},
    {-1, 0, 0, Axis::X, "WEST"},
    {1, 0, 0, Axis::X, "EAST"},
}};

inline constexpr std::array<Direction, 6> kAllDirections{
    Direction::DOWN, Direction::UP, Direction::NORTH, Direction::SOUTH, Direction::WEST, Direction::EAST};
inline constexpr std::array<Direction, 4> kHorizontalDirections{
    Direction::NORTH, Direction::SOUTH, Direction::WEST, Direction::EAST};
inline constexpr std::array<Direction, 2> kVerticalDirections{Direction::DOWN, Direction::UP};

constexpr DirInfo const& info(Direction d) { return kDirInfo[static_cast<std::size_t>(d)]; }
constexpr int            xOffset(Direction d) { return info(d).dx; }
constexpr int            yOffset(Direction d) { return info(d).dy; }
constexpr int            zOffset(Direction d) { return info(d).dz; }
constexpr Axis           axisOf(Direction d) { return info(d).axis; }
inline std::string       directionName(Direction d) { return std::string(info(d).name); }
inline std::string       directionNameLower(Direction d) {
    std::string s(info(d).name);
    for (auto& c : s) c = static_cast<char>(c - 'A' + 'a');
    return s;
}

inline std::optional<Direction> directionFromName(std::string_view name) {
    for (auto d : kAllDirections) {
        auto const& n = info(d).name;
        if (n.size() != name.size()) continue;
        bool eq = true;
        for (std::size_t i = 0; i < n.size(); ++i) {
            char a = n[i], b = name[i];
            if (b >= 'a' && b <= 'z') b = static_cast<char>(b - 'a' + 'A');
            if (a != b) {
                eq = false;
                break;
            }
        }
        if (eq) return d;
    }
    return std::nullopt;
}

// Bedrock yaw: 0 = south (+Z), 90 = west (-X), 180 = north (-Z), -90 = east (+X); same as Java.
inline Direction horizontalFromYaw(float yaw) {
    int const i = static_cast<int>(std::floor(static_cast<double>(yaw) / 90.0 + 0.5)) & 3;
    switch (i) {
    case 0: return Direction::SOUTH;
    case 1: return Direction::WEST;
    case 2: return Direction::NORTH;
    default: return Direction::EAST;
    }
}

} // namespace minihud
