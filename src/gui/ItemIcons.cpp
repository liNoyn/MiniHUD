// SPDX-License-Identifier: LGPL-3.0-only
// Item icons in the 2D UI, adapted from Item Scroller for LeviLamina
// (src/Overlay.cpp, Painter::items / SharedMeshBatch; same author, LGPL-3.0)
// with the render type split of LHolo's shulker preview.
#include "gui/Gui2d.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <memory>
#include <new>
#include <optional>

#include "mc/client/game/ClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/gui/controls/UIMaterialType.h"
#include "mc/client/gui/controls/renderers/InventoryItemRenderer.h"
#include "mc/client/gui/screens/BatchClippingState.h"
#include "mc/client/gui/screens/BatchKey.h"
#include "mc/client/gui/screens/ComponentRenderBatch.h"
#include "mc/client/gui/screens/UIBatchType.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/actor/ItemRenderChunkType.h"
#include "mc/client/renderer/actor/ItemRenderer.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/input/RectangleArea.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemStack.h"

namespace minihud::gui {

namespace {

constexpr int kItemZ = 17;

// A ComponentRenderBatch configured like the one a vanilla inventory slot uses.
// The game exposes no usable constructor, so it is built in zeroed storage.
class SharedMeshBatch {
public:
    explicit SharedMeshBatch(char const* atlas) {
        std::memset(mStorage, 0, sizeof(mStorage));
        auto& batch = get();
        alignas(BatchClippingState) std::byte clip[sizeof(BatchClippingState)]{};
        auto* key = ::new (std::addressof(batch.mBatchKey.get()))
            BatchKey(kItemZ, 1.0f, *std::launder(reinterpret_cast<BatchClippingState*>(clip)));
        key->mBatchType      = UIBatchType::SharedMesh;
        key->mUIMaterialType = UIMaterialType::Item;
        auto& location       = key->mResourceLocations.get()[0];
        std::destroy_at(&location);
        ::new (&location) ResourceLocation(Core::PathView(atlas));
        batch.mIsDirty                = true;
        batch.mRequiresPreRenderSetup = false;
        batch.mRenderPass             = 0;
        ::new (std::addressof(batch.mCustomRenderInstances.get())) std::vector<CustomRenderComponent*>();
        ::new (std::addressof(batch.mSpriteInstances.get())) std::vector<SpriteComponent*>();
        ::new (std::addressof(batch.mTextInstances.get())) std::vector<TextComponent*>();
    }
    ~SharedMeshBatch() { std::destroy_at(&get()); }
    SharedMeshBatch(SharedMeshBatch const&)            = delete;
    SharedMeshBatch& operator=(SharedMeshBatch const&) = delete;
    ComponentRenderBatch& get() { return *std::launder(reinterpret_cast<ComponentRenderBatch*>(mStorage)); }

private:
    alignas(ComponentRenderBatch) std::byte mStorage[sizeof(ComponentRenderBatch)];
};

} // namespace

void Gui2d::items(std::vector<ItemIcon> const& list) {
    if (list.empty()) return;
    auto* renderer = mClient.getItemRenderer();
    if (!renderer) return;
    flush();
    // flush the pending rectangles before the item renderer emits meshes
    mCtx.fillRectangle(::RectangleArea{-10000.f, -9999.f, -10000.f, -9999.f}, ::mce::Color(1.f, 1.f, 1.f, 1.f), 1.f);
    static HashedString const material{"ui_flush"};
    mCtx.flushImages(::mce::Color(1.f, 1.f, 1.f, 1.f), 1.0f, material);
    BaseActorRenderContext rc(mCtx.mScreenContext, mCtx.mClient, mCtx.mClient.getMinecraftGame_DEPRECATED());
    // Render types (InventoryItemRenderer::getRenderTypeFromItem): 0 block
    // models, 1 sprites from the terrain atlas (torches ...), 2 item sprites.
    // Block models and terrain sprites are drawn inside a shared-mesh batch bound
    // to the terrain atlas like a vanilla slot (drawn directly, block cubes lose
    // faces and terrain sprites come out too small). Item sprites drawn in the
    // batch come out too large outside the vanilla slot layout (bread, cookies,
    // ingots; checked in game), so they use the direct path like LHolo's
    // previews, and so do glint items, banners, heads ...
    constexpr int    kBlock = 0, kTerrainSprite = 1;
    std::vector<int> chunks(list.size(), -1);
    for (std::size_t i = 0; i < list.size(); ++i) {
        auto const* stack = list[i].stack;
        if (!stack || stack->isNull() || !stack->mItem) continue;
        try {
            bool const glint = stack->mItem->isGlint(*stack);
            chunks[i]        = glint ? -2 : static_cast<int>(InventoryItemRenderer::getRenderTypeFromItem(*stack));
        } catch (...) {
            chunks[i] = -2;
        }
    }
    auto direct = [&](std::size_t i, bool foil) {
        auto const& e = list[i];
        try {
            renderer->renderGuiItemNew(rc, *e.stack, 0, snap(e.x), snap(e.y), foil, 1.0f, 1.0f, e.scale * mScale, kItemZ);
        } catch (...) {}
    };
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (chunks[i] != -2) continue;
        direct(i, false);
        direct(i, true);
    }
    for (int chunk : {kBlock, kTerrainSprite}) {
        if (std::find(chunks.begin(), chunks.end(), chunk) == chunks.end()) continue;
        try {
            SharedMeshBatch batch("atlas.terrain");
            mCtx.beginSharedMeshBatch(batch.get());
            for (std::size_t i = 0; i < list.size(); ++i) {
                if (chunks[i] != chunk) continue;
                auto const& e = list[i];
                renderer->renderGuiItemInChunk(
                    rc,
                    static_cast<ItemRenderChunkType>(chunk),
                    *e.stack,
                    snap(e.x),
                    snap(e.y),
                    1.0f,
                    chunk == kBlock ? 0.0f : 1.0f,
                    e.scale * mScale,
                    0,
                    false,
                    kItemZ,
                    std::nullopt
                );
            }
            mCtx.endSharedMeshBatch(batch.get());
        } catch (...) {}
    }
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (chunks[i] >= 0 && chunks[i] != kBlock && chunks[i] != kTerrainSprite) direct(i, false);
    }
}

} // namespace minihud::gui
