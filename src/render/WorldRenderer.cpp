// SPDX-License-Identifier: LGPL-3.0-only
// malilib's OverlayRendererContainer on Bedrock. Drawing technique adapted
// from amatouhake/Lamium (Copyright (C) 2026 amatouhake, LGPL-3.0-only):
// the LevelRendererPlayer::renderEntityEffects hook, the selection_box line
// material colored through the shader color, the hologram / lightning face
// materials per graphics mode, and the matrix "pull toward the eye" that
// replaces malilib's glPolygonOffset.
#include "render/WorldRenderer.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <map>
#include <optional>
#include <unordered_map>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/RenderMaterialGroup.h"
#include "mc/client/renderer/SupplementaryFieldAutoGenerationMode.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/client/renderer/game/LevelRendererPlayer.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/deps/core_graphics/enums/PrimitiveMode.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialPtr.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"
#include "mc/deps/renderer/ShaderColor.h"
#include "mc/options/GraphicsMode.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"

#include "config/Configs.h"
#include "render/TextPlates.h"
#include "util/Log.h"

namespace minihud::render {

namespace {

// Depth separation (Lamium Depth.h): faces a little, lines more, so lines
// stay over faces and over the vanilla block outline without floating far
// in front of distant terrain.
constexpr float kFacePull = .9992f;
constexpr float kLinePull = .9984f;

struct FaceMaterial {
    mce::MaterialPtr material;
    bool             twoSided; // the material culls: add the reverse winding
    int              variant;
};

FaceMaterial faceMaterial(ClientInstance& client) {
    auto const mode = client.getOptions().getGraphicsMode();
    if (mode == GraphicsMode::Fancy) {
        mce::MaterialPtr hologram(mce::RenderMaterialGroup::switchable(), HashedString{"holo_hand_pointer"});
        if (hologram.mRenderMaterialInfoPtr) return {std::move(hologram), true, 0};
    }
    mce::MaterialPtr lightning(mce::RenderMaterialGroup::common(), HashedString{"lightning"});
    return {std::move(lightning), false, mode == GraphicsMode::Simple ? 1 : 2};
}

// The name tag material: no depth test, colored by the shader color. Used
// for the "render through" overlays.
mce::MaterialPtr throughMaterial() { return mce::MaterialPtr(mce::RenderMaterialGroup::common(), HashedString{"name_tag"}); }

mce::MaterialPtr lineMaterial() {
    mce::MaterialPtr material(mce::RenderMaterialGroup::common(), HashedString{"selection_box"});
    if (!material.mRenderMaterialInfoPtr) material = mce::MaterialPtr(mce::RenderMaterialGroup::common(), HashedString{"debug"});
    return material;
}

// Runs `draw` with the current shader color set to (r, g, b), then restores it.
template <class Draw>
void colored(ScreenContext& screen, float r, float g, float b, Draw&& draw, float a = 1.f) {
    auto& shaderColor = static_cast<ShaderColor&>(screen.currentShaderColor);
    struct Restore {
        ShaderColor& color;
        mce::Color   was;
        ~Restore() {
            color.color = was;
            color.dirty = true;
        }
    } restore{shaderColor, shaderColor.color};
    shaderColor.color = mce::Color{r, g, b, a};
    shaderColor.dirty = true;
    draw();
}

// Draws with the world matrix translated by `offset` and scaled toward the
// eye by `pull`.
template <class Draw>
void drawPulled(ScreenContext& screen, glm::vec3 offset, float pull, Draw&& draw) {
    auto ref           = screen.camera.worldMatrixStack->push(false);
    ref.stack->_isDirty = true;
    ref.mat->_m         = glm::scale(glm::translate(ref.mat->_m.get(), offset * pull), glm::vec3{pull});
    auto pop            = [&] {
        ref.stack->_isDirty = true;
        if (ref.stack->sortOrigin->has_value() && (ref.stack->stack->size() - 1) <= ref.stack->sortOrigin->value())
            ref.stack->sortOrigin->reset();
        ref.stack->stack->pop_back();
        ref.mat   = nullptr;
        ref.stack = nullptr;
    };
    try {
        draw();
    } catch (...) {
        pop();
        throw;
    }
    pop();
}

float channel(std::uint32_t argb, int shift) { return static_cast<float>((argb >> shift) & 0xFF) / 255.f; }

struct LineGroup {
    std::uint32_t            rgb;
    std::optional<mce::Mesh> mesh;
    std::uint32_t            count = 0;
};

struct MeshSet {
    std::uint64_t            revision = ~0ull;
    int                      variant  = -1;
    bool                     twoSided = false;
    bool                     through  = false;
    // Render through: the quads by color (the material takes the shader color)
    std::vector<LineGroup>   quadGroups;
    std::optional<mce::Mesh> quads;
    std::uint32_t            quadCount = 0;
    std::vector<LineGroup>   lines;
};

void buildMeshes(ScreenContext& screen, MeshSet& set, VertexBuilder const& quads, VertexBuilder const& lines, bool twoSided, bool through) {
    set.quads.reset();
    set.quadCount = 0;
    set.lines.clear();
    set.quadGroups.clear();
    set.through = through;

    auto const& qv = quads.vertices();
    std::size_t const quadVerts = (qv.size() / 4) * 4;
    if (quadVerts > 0 && through) {
        // Both windings: the material may cull, and the faces are seen from
        // both sides through the blocks. The color includes the alpha.
        std::map<std::uint32_t, std::vector<std::size_t>> byColor;
        for (std::size_t i = 0; i < quadVerts; i += 4) byColor[qv[i].argb].push_back(i);
        for (auto const& [argb, starts] : byColor) {
            Tessellator batch(screen.tessellator.mBufferResourceService);
            batch.begin({}, mce::PrimitiveMode::QuadList, static_cast<int>(starts.size() * 8), false);
            for (std::size_t s : starts) {
                for (std::size_t k = 0; k < 4; ++k) batch.vertex(qv[s + k].x, qv[s + k].y, qv[s + k].z);
                for (std::size_t k = 4; k-- > 0;) batch.vertex(qv[s + k].x, qv[s + k].y, qv[s + k].z);
            }
            LineGroup g{argb, std::nullopt, static_cast<std::uint32_t>(starts.size() * 8)};
            g.mesh.emplace(batch.end(Tessellator::UploadMode::Buffered, "MiniHUD overlay quads (through)", SupplementaryFieldAutoGenerationMode{}));
            set.quadGroups.push_back(std::move(g));
        }
    } else if (quadVerts > 0) {
        std::size_t const sides = twoSided ? 2 : 1;
        Tessellator       batch(screen.tessellator.mBufferResourceService);
        batch.begin({}, mce::PrimitiveMode::QuadList, static_cast<int>(quadVerts * sides), false);
        auto emit = [&](PosColor const& p) {
            batch.color(channel(p.argb, 16), channel(p.argb, 8), channel(p.argb, 0), channel(p.argb, 24));
            batch.vertex(p.x, p.y, p.z);
        };
        for (std::size_t i = 0; i < quadVerts; i += 4) {
            for (std::size_t k = 0; k < 4; ++k) emit(qv[i + k]);
            if (sides == 2) {
                for (std::size_t k = 4; k-- > 0;) emit(qv[i + k]);
            }
        }
        set.quads.emplace(batch.end(Tessellator::UploadMode::Buffered, "MiniHUD overlay quads", SupplementaryFieldAutoGenerationMode{}));
        set.quadCount = static_cast<std::uint32_t>(quadVerts * sides);
    }

    // One mesh per line color: the selection box material takes the color
    // from the shader color (vertex colors are kept for the debug fallback).
    auto const& lv = lines.vertices();
    std::map<std::uint32_t, std::vector<std::size_t>> byColor;
    for (std::size_t i = 0; i + 1 < lv.size(); i += 2) byColor[lv[i].argb & 0xFFFFFF].push_back(i);
    for (auto const& [rgb, starts] : byColor) {
        Tessellator batch(screen.tessellator.mBufferResourceService);
        batch.begin({}, mce::PrimitiveMode::LineList, static_cast<int>(starts.size() * 2), false);
        batch.color(channel(rgb, 16), channel(rgb, 8), channel(rgb, 0), 1.f);
        for (std::size_t s : starts) {
            batch.vertex(lv[s].x, lv[s].y, lv[s].z);
            batch.vertex(lv[s + 1].x, lv[s + 1].y, lv[s + 1].z);
        }
        LineGroup g{rgb, std::nullopt, static_cast<std::uint32_t>(starts.size() * 2)};
        g.mesh.emplace(batch.end(Tessellator::UploadMode::Buffered, "MiniHUD overlay lines", SupplementaryFieldAutoGenerationMode{}));
        set.lines.push_back(std::move(g));
    }
}

void drawMeshes(ScreenContext& screen, MeshSet const& set, glm::vec3 offset, FaceMaterial const& faces, mce::MaterialPtr const& lineMat, mce::MaterialPtr const& throughMat) {
    if (set.through && throughMat.mRenderMaterialInfoPtr) {
        drawPulled(screen, offset, 1.f, [&] {
            for (auto const& g : set.quadGroups) {
                if (!g.mesh || g.count == 0) continue;
                colored(
                    screen,
                    channel(g.rgb, 16),
                    channel(g.rgb, 8),
                    channel(g.rgb, 0),
                    [&] { g.mesh->renderMesh(screen, throughMat, gsl::span<mce::ClientTexture const*>{}, 0, g.count, OffscreenCaptureDescription{}, nullptr); },
                    channel(g.rgb, 24)
                );
            }
            for (auto const& g : set.lines) {
                if (!g.mesh || g.count == 0) continue;
                colored(screen, channel(g.rgb, 16), channel(g.rgb, 8), channel(g.rgb, 0), [&] {
                    g.mesh->renderMesh(screen, throughMat, gsl::span<mce::ClientTexture const*>{}, 0, g.count, OffscreenCaptureDescription{}, nullptr);
                });
            }
        });
        return;
    }
    if (set.quads && set.quadCount > 0 && faces.material.mRenderMaterialInfoPtr) {
        drawPulled(screen, offset, kFacePull, [&] {
            set.quads->renderMesh(screen, faces.material, gsl::span<mce::ClientTexture const*>{}, 0, set.quadCount, OffscreenCaptureDescription{}, nullptr);
        });
    }
    if (!set.lines.empty() && lineMat.mRenderMaterialInfoPtr) {
        drawPulled(screen, offset, kLinePull, [&] {
            for (auto const& g : set.lines) {
                if (!g.mesh || g.count == 0) continue;
                colored(screen, channel(g.rgb, 16), channel(g.rgb, 8), channel(g.rgb, 0), [&] {
                    g.mesh->renderMesh(screen, lineMat, gsl::span<mce::ClientTexture const*>{}, 0, g.count, OffscreenCaptureDescription{}, nullptr);
                });
            }
        });
    }
}

std::unordered_map<BaseOverlayRenderer*, MeshSet> gMeshes;
std::atomic<bool>                                 gRelease{false};
bool                                              gHooked = false;
bool                                              gCanRender = false;
std::chrono::steady_clock::time_point             gLoginTime;
VertexBuilder                                     gImmediateQuads{VertexBuilder::Mode::Quads};
VertexBuilder                                     gImmediateLines{VertexBuilder::Mode::Lines};

} // namespace

LL_TYPE_INSTANCE_HOOK(
    MiniHudWorldRenderHook,
    ll::memory::HookPriority::Normal,
    LevelRendererPlayer,
    &LevelRendererPlayer::$renderEntityEffects,
    void,
    ::BaseActorRenderContext& context
) {
    origin(context);
    try {
        WorldRenderer::get().renderFrame(&context);
    } catch (std::exception const& e) {
        log::error("Overlay rendering failed: {}", e.what());
    }
}

WorldRenderer& WorldRenderer::get() {
    static WorldRenderer instance;
    return instance;
}

bool WorldRenderer::install() {
    if (!gHooked) gHooked = MiniHudWorldRenderHook::hook() == 0;
    return gHooked;
}

void WorldRenderer::uninstall() {
    if (gHooked) MiniHudWorldRenderHook::unhook();
    gHooked = false;
    gMeshes.clear();
}

void WorldRenderer::addRenderer(BaseOverlayRenderer* renderer) { mRenderers.push_back(renderer); }

void WorldRenderer::addRendererProvider(RendererProvider provider) { mProviders.push_back(std::move(provider)); }

void WorldRenderer::forgetRenderer(BaseOverlayRenderer* renderer) { gMeshes.erase(renderer); }

void WorldRenderer::addImmediateDrawer(ImmediateDrawer drawer) { mImmediate.push_back(std::move(drawer)); }

void WorldRenderer::releaseMeshes() { gRelease = true; }

void WorldRenderer::resetRenderTimeout() {
    gCanRender = false;
    gLoginTime = std::chrono::steady_clock::now();
}

OverlayContext currentOverlayContext() {
    OverlayContext ctx;
    auto           ci = ll::service::getClientInstance();
    if (!ci) return ctx;
    LocalPlayer* player = ci->getLocalPlayer();
    if (!player) return ctx;
    ctx.player         = player;
    ctx.region         = &player->getDimensionBlockSource();
    ctx.level          = &player->getLevel();
    ctx.dimension      = static_cast<int>(player->getDimensionId());
    Vec3 const feet    = player->getFeetPos();
    ctx.entityPos      = {feet.x, feet.y, feet.z};
    ctx.entityBlockPos = BPos::ofFloored(ctx.entityPos);
    Vec2 const rot     = player->getRotation();
    ctx.pitch          = rot.x;
    ctx.yaw            = rot.y;
    ctx.sneaking       = player->isSneaking();
    ctx.renderDistanceChunks = std::max(2, ci->getOptions().getViewDistanceChunks());
    Dimension& dim     = player->getDimension();
    ctx.minY           = dim.mHeightRange->mMin;
    ctx.maxY           = dim.mHeightRange->mMax;
    return ctx;
}

void WorldRenderer::renderFrame(void* rawContext) {
    auto& context = *static_cast<BaseActorRenderContext*>(rawContext);
    if (gRelease.exchange(false)) gMeshes.clear();
    if (!context.mImpl) return;
    if (!config::Generic::OVERLAYS_RENDERING_TOGGLE.getBooleanValue()) return;

    auto ci = ll::service::getClientInstance();
    if (!ci) return;
    OverlayContext const ctx = currentOverlayContext();
    if (!ctx.player) return;

    if (!gCanRender) {
        // Don't render before the player has been placed in the actual proper
        // position, otherwise some renderers mess up (malilib).
        if (std::chrono::steady_clock::now() - gLoginTime < std::chrono::milliseconds(500)) return;
        gCanRender = true;
    }

    Vec3 const  cam = context.mImpl->mCameraPosition;
    DVec3 const cameraPos{cam.x, cam.y, cam.z};

    ScreenContext&         screen  = context.mScreenContext;
    {
        // The camera for the text plates drawn on the HUD.
        glm::mat4 const proj      = screen.camera.projectionMatrixStack->top()._m.get();
        glm::mat4 const viewWorld = screen.camera.viewMatrixStack->top()._m.get() * screen.camera.worldMatrixStack->top()._m.get();
        setPlateCamera(cameraPos, glm::value_ptr(proj), glm::value_ptr(viewWorld), screen.a);
    }
    FaceMaterial const     faces   = faceMaterial(*ci);
    mce::MaterialPtr const lineMat = lineMaterial();
    mce::MaterialPtr const throughMat = throughMaterial();

    std::vector<BaseOverlayRenderer*> renderers = mRenderers;
    for (auto& provider : mProviders) provider(renderers);

    // Everything is rebuilt for the new dimension.
    static int lastDimension = -1;
    if (ctx.dimension != lastDimension) {
        lastDimension = ctx.dimension;
        for (auto* renderer : renderers) renderer->setNeedsUpdate();
    }

    // update
    for (auto* renderer : renderers) {
        if (!renderer->isEnabled() || !renderer->shouldRender()) continue;
        if (renderer->needsUpdate(ctx)) {
            renderer->setLastUpdatePos(ctx.entityBlockPos);
            renderer->setUpdatePosition(cameraPos);
            renderer->update(cameraPos, ctx);
        }
    }

    // draw
    for (auto* renderer : renderers) {
        if (!renderer->isEnabled() || !renderer->shouldRender()) {
            gMeshes.erase(renderer);
            continue;
        }
        auto&      set      = gMeshes[renderer];
        bool const through  = renderer->renderThrough();
        bool const twoSided = faces.twoSided && !renderer->useCulling();
        if (set.revision != renderer->revision() || set.variant != faces.variant || set.twoSided != twoSided || set.through != through) {
            buildMeshes(screen, set, renderer->quads(), renderer->lines(), twoSided, through);
            set.revision = renderer->revision();
            set.variant  = faces.variant;
            set.twoSided = twoSided;
        }
        DVec3 const     up = renderer->getUpdatePosition();
        glm::vec3 const offset{static_cast<float>(up.x - cameraPos.x), static_cast<float>(up.y - cameraPos.y), static_cast<float>(up.z - cameraPos.z)};
        drawMeshes(screen, set, offset, faces, lineMat, throughMat);
    }

    // per frame geometry
    gImmediateQuads.start();
    gImmediateLines.start();
    for (auto& drawer : mImmediate) drawer(cameraPos, ctx, gImmediateQuads, gImmediateLines);
    if (!gImmediateQuads.empty() || !gImmediateLines.empty()) {
        MeshSet set;
        buildMeshes(screen, set, gImmediateQuads, gImmediateLines, faces.twoSided, false);
        drawMeshes(screen, set, glm::vec3{0.f}, faces, lineMat, throughMat);
    }
}

} // namespace minihud::render
