// SPDX-License-Identifier: LGPL-3.0-only
// Port of malilib.render.ShapeRenderUtils and minihud.renderer.RenderUtils
// (maruohon, LGPL-3.0).
#include "render/ShapeRenderUtils.h"

#include <algorithm>
#include <cmath>

namespace minihud::render {

double roundUp(double value, double interval) {
    if (interval == 0.0) return 0.0;
    if (value == 0.0) return interval;
    if (value < 0.0) interval *= -1.0;
    double const remainder = std::fmod(value, interval);
    return remainder == 0.0 ? value : value + interval - remainder;
}

void renderBoxHorizontalSideQuads(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Color4f const& c, VertexBuilder& b) {
    // West side
    b.posColor(minX, minY, minZ, c);
    b.posColor(minX, minY, maxZ, c);
    b.posColor(minX, maxY, maxZ, c);
    b.posColor(minX, maxY, minZ, c);
    // East side
    b.posColor(maxX, minY, maxZ, c);
    b.posColor(maxX, minY, minZ, c);
    b.posColor(maxX, maxY, minZ, c);
    b.posColor(maxX, maxY, maxZ, c);
    // North side
    b.posColor(maxX, minY, minZ, c);
    b.posColor(minX, minY, minZ, c);
    b.posColor(minX, maxY, minZ, c);
    b.posColor(maxX, maxY, minZ, c);
    // South side
    b.posColor(minX, minY, maxZ, c);
    b.posColor(maxX, minY, maxZ, c);
    b.posColor(maxX, maxY, maxZ, c);
    b.posColor(minX, maxY, maxZ, c);
}

void renderBoxTopQuad(double minX, double minZ, double maxX, double maxY, double maxZ, Color4f const& c, VertexBuilder& b) {
    b.posColor(minX, maxY, maxZ, c);
    b.posColor(maxX, maxY, maxZ, c);
    b.posColor(maxX, maxY, minZ, c);
    b.posColor(minX, maxY, minZ, c);
}

void renderBoxBottomQuad(double minX, double minY, double minZ, double maxX, double maxZ, Color4f const& c, VertexBuilder& b) {
    b.posColor(maxX, minY, maxZ, c);
    b.posColor(minX, minY, maxZ, c);
    b.posColor(minX, minY, minZ, c);
    b.posColor(maxX, minY, minZ, c);
}

void renderBoxSideQuads(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Color4f const& c, VertexBuilder& b) {
    renderBoxHorizontalSideQuads(minX, minY, minZ, maxX, maxY, maxZ, c, b);
    renderBoxTopQuad(minX, minZ, maxX, maxY, maxZ, c, b);
    renderBoxBottomQuad(minX, minY, minZ, maxX, maxZ, c, b);
}

void renderBoxEdgeLines(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Color4f const& c, VertexBuilder& b) {
    // West side
    b.posColor(minX, minY, minZ, c);
    b.posColor(minX, minY, maxZ, c);
    b.posColor(minX, minY, maxZ, c);
    b.posColor(minX, maxY, maxZ, c);
    b.posColor(minX, maxY, maxZ, c);
    b.posColor(minX, maxY, minZ, c);
    b.posColor(minX, maxY, minZ, c);
    b.posColor(minX, minY, minZ, c);
    // East side
    b.posColor(maxX, minY, maxZ, c);
    b.posColor(maxX, minY, minZ, c);
    b.posColor(maxX, minY, minZ, c);
    b.posColor(maxX, maxY, minZ, c);
    b.posColor(maxX, maxY, minZ, c);
    b.posColor(maxX, maxY, maxZ, c);
    b.posColor(maxX, maxY, maxZ, c);
    b.posColor(maxX, minY, maxZ, c);
    // North side (don't repeat the vertical lines that are done by the east/west sides)
    b.posColor(maxX, minY, minZ, c);
    b.posColor(minX, minY, minZ, c);
    b.posColor(minX, maxY, minZ, c);
    b.posColor(maxX, maxY, minZ, c);
    // South side (don't repeat the vertical lines that are done by the east/west sides)
    b.posColor(minX, minY, maxZ, c);
    b.posColor(maxX, minY, maxZ, c);
    b.posColor(maxX, maxY, maxZ, c);
    b.posColor(minX, maxY, maxZ, c);
}

void renderBlockPosSideQuads(BPos const& pos, double expand, Color4f const& color, DVec3 const& cam, VertexBuilder& b) {
    renderBoxSideQuads(
        pos.x - expand - cam.x,
        pos.y - expand - cam.y,
        pos.z - expand - cam.z,
        pos.x + expand - cam.x + 1,
        pos.y + expand - cam.y + 1,
        pos.z + expand - cam.z + 1,
        color,
        b
    );
}

void renderBlockPosEdgeLines(BPos const& pos, double expand, Color4f const& color, DVec3 const& cam, VertexBuilder& b) {
    renderBoxEdgeLines(
        pos.x - expand - cam.x,
        pos.y - expand - cam.y,
        pos.z - expand - cam.z,
        pos.x + expand - cam.x + 1,
        pos.y + expand - cam.y + 1,
        pos.z + expand - cam.z + 1,
        color,
        b
    );
}

void renderBlockPosSideQuad(BPos const& pos, Direction side, double expand, Color4f const& c, DVec3 const& cam, VertexBuilder& b) {
    renderBoxSideQuad(
        pos.x - expand - cam.x,
        pos.y - expand - cam.y,
        pos.z - expand - cam.z,
        pos.x + expand - cam.x + 1,
        pos.y + expand - cam.y + 1,
        pos.z + expand - cam.z + 1,
        side,
        c,
        b
    );
}

void renderBoxSideQuad(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Direction side, Color4f const& c, VertexBuilder& b) {
    switch (side) {
    case Direction::DOWN:
        b.posColor(maxX, minY, maxZ, c);
        b.posColor(minX, minY, maxZ, c);
        b.posColor(minX, minY, minZ, c);
        b.posColor(maxX, minY, minZ, c);
        break;
    case Direction::UP:
        b.posColor(minX, maxY, maxZ, c);
        b.posColor(maxX, maxY, maxZ, c);
        b.posColor(maxX, maxY, minZ, c);
        b.posColor(minX, maxY, minZ, c);
        break;
    case Direction::NORTH:
        b.posColor(maxX, minY, minZ, c);
        b.posColor(minX, minY, minZ, c);
        b.posColor(minX, maxY, minZ, c);
        b.posColor(maxX, maxY, minZ, c);
        break;
    case Direction::SOUTH:
        b.posColor(minX, minY, maxZ, c);
        b.posColor(maxX, minY, maxZ, c);
        b.posColor(maxX, maxY, maxZ, c);
        b.posColor(minX, maxY, maxZ, c);
        break;
    case Direction::WEST:
        b.posColor(minX, minY, minZ, c);
        b.posColor(minX, minY, maxZ, c);
        b.posColor(minX, maxY, maxZ, c);
        b.posColor(minX, maxY, minZ, c);
        break;
    case Direction::EAST:
        b.posColor(maxX, minY, maxZ, c);
        b.posColor(maxX, minY, minZ, c);
        b.posColor(maxX, maxY, minZ, c);
        b.posColor(maxX, maxY, maxZ, c);
        break;
    }
}

void renderBlockPosSideQuadLines(BPos const& pos, Direction side, double expand, Color4f const& c, DVec3 const& cam, VertexBuilder& b) {
    renderBoxSideQuadLines(
        pos.x - expand - cam.x,
        pos.y - expand - cam.y,
        pos.z - expand - cam.z,
        pos.x + expand - cam.x + 1,
        pos.y + expand - cam.y + 1,
        pos.z + expand - cam.z + 1,
        side,
        c,
        b
    );
}

void renderBoxSideQuadLines(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Direction side, Color4f const& c, VertexBuilder& b) {
    auto quadLoop = [&](DVec3 const& p0, DVec3 const& p1, DVec3 const& p2, DVec3 const& p3) {
        b.posColor(p0.x, p0.y, p0.z, c);
        b.posColor(p1.x, p1.y, p1.z, c);
        b.posColor(p1.x, p1.y, p1.z, c);
        b.posColor(p2.x, p2.y, p2.z, c);
        b.posColor(p2.x, p2.y, p2.z, c);
        b.posColor(p3.x, p3.y, p3.z, c);
        b.posColor(p3.x, p3.y, p3.z, c);
        b.posColor(p0.x, p0.y, p0.z, c);
    };
    switch (side) {
    case Direction::DOWN: quadLoop({maxX, minY, maxZ}, {minX, minY, maxZ}, {minX, minY, minZ}, {maxX, minY, minZ}); break;
    case Direction::UP: quadLoop({minX, maxY, maxZ}, {maxX, maxY, maxZ}, {maxX, maxY, minZ}, {minX, maxY, minZ}); break;
    case Direction::NORTH: quadLoop({maxX, minY, minZ}, {minX, minY, minZ}, {minX, maxY, minZ}, {maxX, maxY, minZ}); break;
    case Direction::SOUTH: quadLoop({minX, minY, maxZ}, {maxX, minY, maxZ}, {maxX, maxY, maxZ}, {minX, maxY, maxZ}); break;
    case Direction::WEST: quadLoop({minX, minY, minZ}, {minX, minY, maxZ}, {minX, maxY, maxZ}, {minX, maxY, minZ}); break;
    case Direction::EAST: quadLoop({maxX, minY, maxZ}, {maxX, minY, minZ}, {maxX, maxY, minZ}, {maxX, maxY, maxZ}); break;
    }
}

void renderBoxSidesAndEdges(BPos const& posMin, BPos const& posMax, Color4f const& colorLines, Color4f const& colorSides, DVec3 const& cam, VertexBuilder& quads, VertexBuilder& lines) {
    double const x1 = posMin.x - cam.x;
    double const y1 = posMin.y - cam.y;
    double const z1 = posMin.z - cam.z;
    double const x2 = posMax.x + 1 - cam.x;
    double const y2 = posMax.y + 1 - cam.y;
    double const z2 = posMax.z + 1 - cam.z;
    renderBoxSideQuads(x1, y1, z1, x2, y2, z2, colorSides, quads);
    renderBoxEdgeLines(x1, y1, z1, x2, y2, z2, colorLines, lines);
}

void renderBoxSidesAndEdges(IntBoundingBox const& bb, Color4f const& color, DVec3 const& cam, VertexBuilder& quads, VertexBuilder& lines) {
    double const minX = bb.minX - cam.x;
    double const minY = bb.minY - cam.y;
    double const minZ = bb.minZ - cam.z;
    double const maxX = bb.maxX - cam.x + 1;
    double const maxY = bb.maxY - cam.y + 1;
    double const maxZ = bb.maxZ - cam.z + 1;
    renderBoxSideQuads(minX, minY, minZ, maxX, maxY, maxZ, color, quads);
    renderBoxEdgeLines(minX, minY, minZ, maxX, maxY, maxZ, color, lines);
}

void renderWallsWithLines(
    BPos const&    posStart,
    BPos const&    posEnd,
    DVec3 const&   cameraPos,
    DVec3 const&   playerPos,
    int            renderDistanceChunks,
    double         lineIntervalH,
    double         lineIntervalV,
    bool           alignLinesToModulo,
    Color4f const& color,
    VertexBuilder& quads,
    VertexBuilder& lines
) {
    int const boxMinX = std::min(posStart.x, posEnd.x);
    int const boxMinZ = std::min(posStart.z, posEnd.z);
    int const boxMaxX = std::max(posStart.x, posEnd.x);
    int const boxMaxZ = std::max(posStart.z, posEnd.z);

    int const centerX   = static_cast<int>(std::floor(playerPos.x));
    int const centerZ   = static_cast<int>(std::floor(playerPos.z));
    int const maxDist   = renderDistanceChunks * 16 * 2; // double the view distance in blocks
    int const rangeMinX = centerX - maxDist;
    int const rangeMinZ = centerZ - maxDist;
    int const rangeMaxX = centerX + maxDist;
    int const rangeMaxZ = centerZ + maxDist;
    double const minY   = std::min(posStart.y, posEnd.y);
    double const maxY   = std::max(posStart.y, posEnd.y) + 1;
    double minX, minZ, maxX, maxZ;

    // The sides of the box along the x-axis can be at least partially inside the range
    if (rangeMinX <= boxMaxX && rangeMaxX >= boxMinX) {
        minX = std::max(boxMinX, rangeMinX);
        maxX = std::min(boxMaxX, rangeMaxX) + 1;

        if (rangeMinZ <= boxMinZ && rangeMaxZ >= boxMinZ) {
            minZ = maxZ = boxMinZ;
            renderWallWithLines(minX, minY, minZ, maxX, maxY, maxZ, lineIntervalH, lineIntervalV, alignLinesToModulo, cameraPos, color, quads, lines);
        }
        if (rangeMinZ <= boxMaxZ && rangeMaxZ >= boxMaxZ) {
            minZ = maxZ = boxMaxZ + 1;
            renderWallWithLines(minX, minY, minZ, maxX, maxY, maxZ, lineIntervalH, lineIntervalV, alignLinesToModulo, cameraPos, color, quads, lines);
        }
    }

    // The sides of the box along the z-axis can be at least partially inside the range
    if (rangeMinZ <= boxMaxZ && rangeMaxZ >= boxMinZ) {
        minZ = std::max(boxMinZ, rangeMinZ);
        maxZ = std::min(boxMaxZ, rangeMaxZ) + 1;

        if (rangeMinX <= boxMinX && rangeMaxX >= boxMinX) {
            minX = maxX = boxMinX;
            renderWallWithLines(minX, minY, minZ, maxX, maxY, maxZ, lineIntervalH, lineIntervalV, alignLinesToModulo, cameraPos, color, quads, lines);
        }
        if (rangeMinX <= boxMaxX && rangeMaxX >= boxMaxX) {
            minX = maxX = boxMaxX + 1;
            renderWallWithLines(minX, minY, minZ, maxX, maxY, maxZ, lineIntervalH, lineIntervalV, alignLinesToModulo, cameraPos, color, quads, lines);
        }
    }
}

void renderWallWithLines(
    double         minX,
    double         minY,
    double         minZ,
    double         maxX,
    double         maxY,
    double         maxZ,
    double         lineIntervalH,
    double         lineIntervalV,
    bool           alignLinesToModulo,
    DVec3 const&   cam,
    Color4f const& color,
    VertexBuilder& quads,
    VertexBuilder& lines
) {
    double const cx = cam.x, cy = cam.y, cz = cam.z;
    int const    ri = static_cast<int>(color.r * 255.f), gi = static_cast<int>(color.g * 255.f), bi = static_cast<int>(color.b * 255.f);

    quads.posColor(minX - cx, maxY - cy, minZ - cz, color);
    quads.posColor(minX - cx, minY - cy, minZ - cz, color);
    quads.posColor(maxX - cx, minY - cy, maxZ - cz, color);
    quads.posColor(maxX - cx, maxY - cy, maxZ - cz, color);

    if (lineIntervalV > 0.0) {
        double lineY = alignLinesToModulo ? roundUp(minY, lineIntervalV) : minY;
        while (lineY <= maxY) {
            lines.posColor(minX - cx, lineY - cy, minZ - cz, ri, gi, bi, 255);
            lines.posColor(maxX - cx, lineY - cy, maxZ - cz, ri, gi, bi, 255);
            lineY += lineIntervalV;
        }
    }

    if (lineIntervalH > 0.0) {
        if (minX == maxX) {
            double lineZ = alignLinesToModulo ? roundUp(minZ, lineIntervalH) : minZ;
            while (lineZ <= maxZ) {
                lines.posColor(minX - cx, minY - cy, lineZ - cz, ri, gi, bi, 255);
                lines.posColor(minX - cx, maxY - cy, lineZ - cz, ri, gi, bi, 255);
                lineZ += lineIntervalH;
            }
        } else if (minZ == maxZ) {
            double lineX = alignLinesToModulo ? roundUp(minX, lineIntervalH) : minX;
            while (lineX <= maxX) {
                lines.posColor(lineX - cx, minY - cy, minZ - cz, ri, gi, bi, 255);
                lines.posColor(lineX - cx, maxY - cy, minZ - cz, ri, gi, bi, 255);
                lineX += lineIntervalH;
            }
        }
    }
}

} // namespace minihud::render
