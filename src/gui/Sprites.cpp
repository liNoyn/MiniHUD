// SPDX-License-Identifier: LGPL-3.0-only
// (The runtime texture upload follows gui/UiFont.cpp.)
#include "gui/Sprites.h"

#include <chrono>
#include <iterator>
#include <memory>
#include <optional>
#include <string>

#include "mc/client/game/ClientInstance.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/IsMissingTexture.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"

namespace minihud::gui::sprites {

namespace {

#include "gui/MalilibIcons.inc"

constexpr std::span<PixelRun const> kPixels[]{
    kSearch,    kSlider,     kSliderHover, kTextField, kTextFieldHover, kArrowDown,  kActivate0, kActivate1, kActivate2,
    kExtraKeys0, kExtraKeys1, kOrder0,      kOrder1,    kExclusive0,     kExclusive1, kCancel0,   kCancel1,
};
static_assert(std::size(kPixels) == static_cast<std::size_t>(Icon::COUNT));

constexpr int kSheetSize = 128;
constexpr int kCell      = 20; // with a gap around each icon
constexpr int kPerRow    = kSheetSize / kCell;

ResourceLocation* gIcons   = nullptr; // old locations are leaked on purpose (game destructors at exit)
int               gVersion = 0;
// since when the icons can't be drawn (reset by an upload)
std::optional<std::chrono::steady_clock::time_point> gMissingSince;

void uploadIcons(MinecraftUIRenderContext& ui) {
    auto group = ui.mClient.getTextureGroup();
    if (!group) return;
    std::vector<std::uint32_t> px(static_cast<std::size_t>(kSheetSize * kSheetSize), 0u);
    for (int i = 0; i < static_cast<int>(Icon::COUNT); ++i) {
        float u = 0, v = 0;
        cell(static_cast<Icon>(i), u, v);
        for (auto const& r : kPixels[i]) {
            std::uint32_t const c    = r.color;
            std::uint32_t const rgba = (c & 0xFF00FF00) | ((c >> 16) & 0xFF) | ((c & 0xFF) << 16);
            for (int x = 0; x < r.length; ++x) px[static_cast<std::size_t>((static_cast<int>(v) + r.y) * kSheetSize + static_cast<int>(u) + r.x + x)] = rgba;
        }
    }
    auto*      loc = new ResourceLocation(Core::PathView("minihud/java_icons_" + std::to_string(gVersion++)), ResourceFileSystem::Raw);
    mce::Image img(kSheetSize, kSheetSize, mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
    img.mAlphaUsage = mce::AlphaUsage::Transparent;
    img.setRawImage(mce::Blob(reinterpret_cast<std::uint8_t const*>(px.data()), px.size() * sizeof(std::uint32_t)));
    group->uploadTexture(*loc, cg::ImageBuffer(std::move(img)));
    if (gIcons) {
        try {
            group->unloadTexture(*gIcons, false);
        } catch (...) {}
    }
    gIcons = loc;
    gMissingSince.reset();
}

} // namespace

std::span<PixelRun const> pixels(Icon i) { return kPixels[static_cast<std::size_t>(i)]; }

void cell(Icon i, float& u, float& v) {
    u = static_cast<float>(static_cast<int>(i) % kPerRow * kCell + 1);
    v = static_cast<float>(static_cast<int>(i) / kPerRow * kCell + 1);
}

bool draw(MinecraftUIRenderContext& ui, Sheet sheet, std::span<Quad const> quads) {
    if (quads.empty()) return true;
    bool const icons = sheet == Sheet::Icons;
    // The game drops runtime textures when it leaves a world or reloads its
    // resources: upload the icons again then.
    auto const now = std::chrono::steady_clock::now();
    if (icons && (!gIcons || (gMissingSince && now - *gMissingSince > std::chrono::seconds(1)))) uploadIcons(ui);
    if (icons && !gIcons) return false;
    static auto* const gui = new ResourceLocation(Core::PathView("textures/gui/gui"));

    auto                                      tex  = ui.getTexture(icons ? *gIcons : *gui, false);
    std::shared_ptr<BedrockTextureData const> data = tex.mClientTexture;
    if (!data || data->mIsMissingTexture == IsMissingTexture::Yes) {
        if (icons && !gMissingSince) gMissingSince = now;
        return false;
    }
    if (icons) gMissingSince.reset();

    static HashedString const flushMaterial{"ui_flush"};
    static HashedString const material{"ui_textured_and_glcolor"};
    mce::Color const          white{1.f, 1.f, 1.f, 1.f};
    ui.flushImages(white, 1.0f, flushMaterial); // pending rectangles first (they share the image batch)
    float const size = icons ? static_cast<float>(kSheetSize) : 256.f;
    for (auto const& q : quads) {
        ui.drawImage(
            *data->mClientTexture,
            glm::vec2{q.x, q.y},
            glm::vec2{q.w, q.h},
            glm::vec2{q.u / size, q.v / size},
            glm::vec2{q.uw / size, q.vh / size},
            false
        );
    }
    ui.flushImages(white, 1.0f, material);
    return true;
}

} // namespace minihud::gui::sprites
