// SPDX-License-Identifier: LGPL-3.0-only
// Port of malilib.render.overlay.BaseOverlayRenderer /
// BaseColoredQuadOverlayRenderer and minihud.renderer.MiniHudOverlayRenderer
// (maruohon, LGPL-3.0).
#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

#include "render/VertexBuilder.h"
#include "util/Geometry.h"

class LocalPlayer;
class BlockSource;
class Level;

namespace minihud::render {

// What malilib reads from the camera entity and the client world.
struct OverlayContext {
    LocalPlayer* player = nullptr;
    BlockSource* region = nullptr;
    Level*       level  = nullptr;
    int          dimension = 0;
    DVec3        entityPos{};      // feet position of the camera entity
    BPos         entityBlockPos{};
    float        yaw = 0, pitch = 0;
    bool         sneaking = false;
    int          renderDistanceChunks = 8;
    int          minY = -64, maxY = 320; // dimension height range [minY, maxY)
};

class BaseOverlayRenderer {
public:
    virtual ~BaseOverlayRenderer() = default;

    // Key in the per-world renderer data.
    [[nodiscard]] virtual std::string saveId() const = 0;

    // MiniHudOverlayRenderer: the main overlay toggle.
    [[nodiscard]] virtual bool isEnabled() const;
    // Should this renderer draw anything at the moment, i.e. is it enabled for example
    [[nodiscard]] virtual bool shouldRender() const = 0;
    // true, if this renderer should get re-drawn/updated
    [[nodiscard]] virtual bool needsUpdate(OverlayContext const& ctx) = 0;
    // Update the renderer (draw again to the buffers). Vertex positions are
    // relative to cameraPos.
    virtual void update(DVec3 const& cameraPos, OverlayContext const& ctx) = 0;

    // MiniHudOverlayRenderer.onEnabled()
    virtual void onEnabled() {
        if (shouldRender()) setNeedsUpdate();
    }
    // Called on world change (data of the old world must go).
    virtual void clear() { setNeedsUpdate(); }

    [[nodiscard]] virtual nlohmann::json toJson() const;
    virtual void                         fromJson(nlohmann::json const& obj);

    void setNeedsUpdate() { mNeedsUpdate = true; }
    void setLastUpdatePos(BPos const& p) { mLastUpdatePos = p; }
    void setUpdatePosition(DVec3 const& p) { mUpdateCameraPos = p; }
    [[nodiscard]] DVec3 const& getUpdatePosition() const { return mUpdateCameraPos; }

    // Drawn without the depth test (malilib's renderThrough), so the
    // overlay shows through blocks.
    [[nodiscard]] virtual bool renderThrough() const { return mRenderThrough; }
    void                       setRenderThrough(bool v) {
        if (mRenderThrough != v) {
            mRenderThrough = v;
            setNeedsUpdate();
        }
    }
    // Back-face culling for overlays whose quads already face one way
    // (malilib's useCulling, e.g. OverlayRendererBiomeBorders).
    [[nodiscard]] virtual bool useCulling() const { return false; }

    [[nodiscard]] VertexBuilder const& quads() const { return mQuadBuilder; }
    [[nodiscard]] VertexBuilder const& lines() const { return mLineBuilder; }
    [[nodiscard]] std::uint64_t        revision() const { return mRevision; }

protected:
    void startBuffers() {
        mQuadBuilder.start();
        mLineBuilder.start();
    }
    void uploadBuffers() {
        ++mRevision;
        mNeedsUpdate = false;
    }

    BPos          mLastUpdatePos{};
    DVec3         mUpdateCameraPos{};
    bool          mNeedsUpdate = true;
    float         mLineWidth   = 1.f; // stored like malilib; Bedrock draws 1 px lines
    bool          mRenderThrough = false;
    VertexBuilder mQuadBuilder{VertexBuilder::Mode::Quads};
    VertexBuilder mLineBuilder{VertexBuilder::Mode::Lines};
    std::uint64_t mRevision = 0;
};

} // namespace minihud::render
