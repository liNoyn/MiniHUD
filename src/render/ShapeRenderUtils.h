// SPDX-License-Identifier: LGPL-3.0-only
// Port of the parts of malilib.render.ShapeRenderUtils (maruohon/malilib,
// LGPL-3.0) and minihud.renderer.RenderUtils (maruohon/minihud, LGPL-3.0)
// that MiniHUD uses.
#pragma once

#include "render/VertexBuilder.h"
#include "util/Color.h"
#include "util/Direction.h"
#include "util/Geometry.h"

namespace minihud::render {

struct IntBoundingBox {
    int minX, minY, minZ, maxX, maxY, maxZ;
};

void renderBoxHorizontalSideQuads(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Color4f const& color, VertexBuilder& b);
void renderBoxTopQuad(double minX, double minZ, double maxX, double maxY, double maxZ, Color4f const& color, VertexBuilder& b);
void renderBoxBottomQuad(double minX, double minY, double minZ, double maxX, double maxZ, Color4f const& color, VertexBuilder& b);
void renderBoxSideQuads(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Color4f const& color, VertexBuilder& b);
void renderBoxEdgeLines(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Color4f const& color, VertexBuilder& b);

void renderBlockPosSideQuads(BPos const& pos, double expand, Color4f const& color, DVec3 const& cameraPos, VertexBuilder& b);
void renderBlockPosEdgeLines(BPos const& pos, double expand, Color4f const& color, DVec3 const& cameraPos, VertexBuilder& b);
void renderBlockPosSideQuad(BPos const& pos, Direction side, double expand, Color4f const& color, DVec3 const& cameraPos, VertexBuilder& b);
void renderBlockPosSideQuadLines(BPos const& pos, Direction side, double expand, Color4f const& color, DVec3 const& cameraPos, VertexBuilder& b);
// One side of a box (camera relative coordinates).
void renderBoxSideQuad(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Direction side, Color4f const& color, VertexBuilder& b);
void renderBoxSideQuadLines(double minX, double minY, double minZ, double maxX, double maxY, double maxZ, Direction side, Color4f const& color, VertexBuilder& b);

void renderBoxSidesAndEdges(BPos const& posMin, BPos const& posMax, Color4f const& colorLines, Color4f const& colorSides, DVec3 const& cameraPos, VertexBuilder& quads, VertexBuilder& lines);
void renderBoxSidesAndEdges(IntBoundingBox const& bb, Color4f const& color, DVec3 const& cameraPos, VertexBuilder& quads, VertexBuilder& lines);

// minihud.renderer.RenderUtils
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
);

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
    DVec3 const&   cameraPos,
    Color4f const& color,
    VertexBuilder& quads,
    VertexBuilder& lines
);

// malilib MathUtils.roundUp(double, double)
double roundUp(double value, double interval);

} // namespace minihud::render
