// SPDX-License-Identifier: LGPL-3.0-only
// Stand-in for malilib's VertexBuilder (POSITION_COLOR, GL_LINES or
// GL_QUADS). Positions are relative to the camera position of the overlay's
// last update (malilib's convention), kept on the CPU until the world
// renderer uploads them as a mesh.
#pragma once

#include <cstdint>
#include <vector>

#include "util/Color.h"

namespace minihud::render {

struct PosColor {
    float         x, y, z;
    std::uint32_t argb;
};

class VertexBuilder {
public:
    enum class Mode { Lines, Quads };

    explicit VertexBuilder(Mode mode) : mMode(mode) {}

    void start() { mVertices.clear(); }

    void posColor(double x, double y, double z, Color4f const& c) {
        mVertices.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), c.intValue});
    }
    void posColor(double x, double y, double z, int r, int g, int b, int a) {
        auto const argb = (static_cast<std::uint32_t>(a & 0xFF) << 24) | (static_cast<std::uint32_t>(r & 0xFF) << 16)
                        | (static_cast<std::uint32_t>(g & 0xFF) << 8) | static_cast<std::uint32_t>(b & 0xFF);
        mVertices.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), argb});
    }

    void append(VertexBuilder const& other) { mVertices.insert(mVertices.end(), other.mVertices.begin(), other.mVertices.end()); }

    [[nodiscard]] Mode                         mode() const { return mMode; }
    [[nodiscard]] std::vector<PosColor> const& vertices() const { return mVertices; }
    [[nodiscard]] bool                         empty() const { return mVertices.empty(); }

private:
    Mode                  mMode;
    std::vector<PosColor> mVertices;
};

} // namespace minihud::render
