// SPDX-License-Identifier: LGPL-3.0-only
// The world render pass of the overlays: malilib's OverlayRendererContainer
// on Bedrock. The Bedrock drawing technique (hook point, materials, shader
// colored lines, pulling geometry toward the eye instead of a polygon offset)
// is adapted from amatouhake/Lamium (Copyright (C) 2026 amatouhake,
// LGPL-3.0-only), src/overlay/WorldOverlay.cpp, CellMesh.cpp, LineColor.h,
// Depth.h and FaceMaterial.h.
#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "render/OverlayRenderer.h"

namespace minihud::render {

class WorldRenderer {
public:
    static WorldRenderer& get();

    bool install();
    void uninstall();

    void addRenderer(BaseOverlayRenderer* renderer);
    // Renderers that come and go (the shapes): listed each frame.
    using RendererProvider = std::function<void(std::vector<BaseOverlayRenderer*>& out)>;
    void addRendererProvider(RendererProvider provider);
    // Drops the cached meshes of a renderer that is about to be destroyed.
    void forgetRenderer(BaseOverlayRenderer* renderer);
    [[nodiscard]] std::vector<BaseOverlayRenderer*> const& renderers() const { return mRenderers; }

    // Geometry rebuilt every frame (things that follow the camera, like the
    // beacon range preview of a held beacon or text plates). Relative to the
    // current camera position.
    using ImmediateDrawer = std::function<void(DVec3 const& cameraPos, OverlayContext const& ctx, VertexBuilder& quads, VertexBuilder& lines)>;
    void addImmediateDrawer(ImmediateDrawer drawer);

    // Drop all uploaded meshes (world change); done on the next frame.
    void releaseMeshes();
    void resetRenderTimeout();

    // Called from the render hook.
    void renderFrame(void* baseActorRenderContext);

private:
    std::vector<BaseOverlayRenderer*> mRenderers;
    std::vector<ImmediateDrawer>      mImmediate;
    std::vector<RendererProvider>     mProviders;
};

// Fills the context from the local player (nullopt-like: player == nullptr).
OverlayContext currentOverlayContext();

} // namespace minihud::render
