// SPDX-License-Identifier: LGPL-3.0-only
// Port of the item previews of sakura-ryoko/minihud 1.21 (RenderHandler.
// onRenderTooltipLast, InventoryOverlay / InventoryPreview, LGPL-3.0):
//
//  - shulkerBoxPreview: the contents of a hovered shulker box item, read from
//    its "Items" user data, tinted with the box's dye color.
//  - shulkerDisplayEnderChest: the player's ender chest for a hovered ender
//    chest item (single player: the client does not know the contents).
//  - mapPreview: the hovered filled map, drawn from the client's map pixels.
//  - inventoryPreview: while the hotkey is held, the contents of the looked at
//    container block or entity (single player only; on a dedicated server the
//    client does not have the contents).
//
// Not ported: bundlePreview (Bedrock's bundle tooltip already shows the
// contents) and the inventory preview screen with tooltips.
//
// The panels look like malilib's InventoryOverlay: the vanilla container
// background (light gray panel with a beveled edge, sunken slots), multiplied
// by the shulker box's dye color (malilib setShulkerboxBackgroundTintColor),
// no title, above and right of the cursor. Bedrock has no Java GUI textures,
// so the texture is drawn with its colors. The vanilla tooltip is hidden while
// a preview is shown.
#include "gui/ItemPreviews.h"

#include <algorithm>
#include <atomic>
#include <memory>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/thread/ServerThreadExecutor.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/screens/controllers/ContainerScreenController.h"
#include "mc/client/gui/ViewRequest.h"
#include "mc/client/gui/controls/renderers/HoverTextRenderer.h"
#include "mc/locale/I18n.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/world/item/SaveContextFactory.h"
#include "mc/world/level/block/actor/ChestBlockActor.h"
#include "mc/world/inventory/FillingContainer.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/entity/components_json_legacy/ContainerComponent.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/Container.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/actor/player/PlayerInventory.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/level/block/actor/VanillaBlockActor.h"
#include "mc/world/level/saveddata/maps/MapItemSavedData.h"
#include "mc/world/phys/HitResult.h"
#include "mc/world/phys/HitResultType.h"

#include "config/Configs.h"
#include "gui/Gui2d.h"
#include "input/InputHandler.h"
#include "util/Nbt.h"

namespace minihud::previews {
namespace {

std::int64_t millis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool shiftDown() { return input::isShiftDown(); }

std::string stripNamespace(std::string s) {
    if (auto p = s.find(':'); p != std::string::npos) s = s.substr(p + 1);
    return s;
}

// ---------------------------------------------------------------------------
// Contents and drawing

struct Contents {
    std::string            title;
    std::vector<ItemStack> items;
    // Server samples are copied as NBT and rebuilt on the client: an item stack
    // of the integrated server draws its block models wrongly on the client.
    std::vector<std::shared_ptr<CompoundTag>> tags;
    int                                       columns = 9;
    std::uint32_t                             accent  = 0; // the background tint (shulker dye); 0 = none
    bool                                      valid   = false;
};

bool sameTags(Contents const& a, Contents const& b) {
    if (a.title != b.title || a.columns != b.columns || a.accent != b.accent || a.tags.size() != b.tags.size()) return false;
    for (std::size_t i = 0; i < a.tags.size(); ++i) {
        auto const& x = a.tags[i];
        auto const& y = b.tags[i];
        if (!x != !y) return false;
        if (x && !x->equals(*y)) return false;
    }
    return true;
}

void materialize(Contents& c) {
    if (c.tags.empty() || !c.items.empty()) return;
    c.items.reserve(c.tags.size());
    for (auto const& t : c.tags) {
        try {
            c.items.push_back(t ? ItemStack::fromTag(*t) : ItemStack{});
        } catch (...) {
            c.items.emplace_back();
        }
    }
}

// Java's DyeColor texture diffuse colors (the shulker preview color).
std::uint32_t dyeColor(std::string const& dye) {
    static constexpr std::pair<char const*, std::uint32_t> kColors[] = {
        {"white", 0xF9FFFE},
        {"orange", 0xF9801D},
        {"magenta", 0xC74EBD},
        {"light_blue", 0x3AB3DA},
        {"yellow", 0xFED83D},
        {"lime", 0x80C71F},
        {"pink", 0xF38BAA},
        {"gray", 0x474F52},
        {"light_gray", 0x9D9D97},
        {"silver", 0x9D9D97},
        {"cyan", 0x169C9C},
        {"purple", 0x8932B8},
        {"blue", 0x3C44AA},
        {"brown", 0x835432},
        {"green", 0x5E7C16},
        {"red", 0xB02E26},
        {"black", 0x1D1D21},
    };
    for (auto const& [name, c] : kColors) {
        if (dye == name) return 0xFF000000 | c;
    }
    return 0xFF875F87; // undyed (malilib)
}

// A color multiplied by a tint (the shader color of malilib's textured quads).
std::uint32_t tinted(std::uint32_t color, std::uint32_t tint) {
    if (!tint) return color;
    auto ch = [&](int shift) {
        std::uint32_t const x = (color >> shift) & 0xFF;
        std::uint32_t const y = (tint >> shift) & 0xFF;
        return ((x * y + 127) / 255) << shift;
    };
    return (color & 0xFF000000) | ch(16) | ch(8) | ch(0);
}

// The colors of the vanilla container textures (generic_54 / shulker_box).
constexpr std::uint32_t kBgOutline   = 0xFF000000;
constexpr std::uint32_t kBgLight     = 0xFFFFFFFF;
constexpr std::uint32_t kBgFace      = 0xFFC6C6C6;
constexpr std::uint32_t kBgShadow    = 0xFF555555;
constexpr std::uint32_t kSlotDark    = 0xFF373737;
constexpr std::uint32_t kSlotFace    = 0xFF8B8B8B;
constexpr std::uint32_t kSlotLight   = 0xFFFFFFFF;
constexpr float         kSlot        = 18.f;
constexpr float         kBorder      = 7.f; // the texture's edge around the slots

struct PanelSize {
    float w = 0, h = 0;
};

PanelSize panelSize(gui::Gui2d&, Contents const& c) {
    int const cols = std::max(1, std::min(c.columns, static_cast<int>(c.items.size())));
    int const rows = static_cast<int>((c.items.size() + c.columns - 1) / std::max(1, c.columns));
    return {cols * kSlot + kBorder * 2, rows * kSlot + kBorder * 2};
}

// The vanilla GUI panel: a black outline with cut corners, a white highlight
// at the top and left, a dark shadow at the bottom and right.
void drawVanillaPanel(gui::Gui2d& g, float x, float y, float w, float h, std::uint32_t tint) {
    float const x2 = x + w, y2 = y + h;
    std::uint32_t const outline = tinted(kBgOutline, tint), light = tinted(kBgLight, tint), face = tinted(kBgFace, tint),
                        shadow = tinted(kBgShadow, tint);
    g.fill(x + 3, y, x2 - 4, y + 1, outline);          // top
    g.fill(x + 4, y2 - 1, x2 - 3, y2, outline);        // bottom
    g.fill(x, y + 3, x + 1, y2 - 4, outline);          // left
    g.fill(x2 - 1, y + 4, x2, y2 - 3, outline);        // right
    g.fill(x + 1, y + 2, x + 2, y + 3, outline);       // corners
    g.fill(x + 2, y + 1, x + 3, y + 2, outline);
    g.fill(x2 - 2, y2 - 3, x2 - 1, y2 - 2, outline);
    g.fill(x2 - 3, y2 - 2, x2 - 2, y2 - 1, outline);
    g.fill(x2 - 4, y + 1, x2 - 3, y + 2, outline);
    g.fill(x2 - 3, y + 2, x2 - 2, y + 3, outline);
    g.fill(x2 - 2, y + 3, x2 - 1, y + 4, outline);
    g.fill(x + 1, y2 - 4, x + 2, y2 - 3, outline);
    g.fill(x + 2, y2 - 3, x + 3, y2 - 2, outline);
    g.fill(x + 3, y2 - 2, x + 4, y2 - 1, outline);
    g.fill(x + 3, y + 1, x2 - 4, y2 - 1, face);        // face
    g.fill(x + 1, y + 3, x2 - 1, y2 - 4, face);
    g.fill(x + 2, y + 2, x2 - 2, y2 - 2, face);
    g.fill(x + 3, y + 1, x2 - 4, y + 3, light);        // highlight
    g.fill(x + 1, y + 3, x + 3, y2 - 4, light);
    g.fill(x + 3, y + 3, x + 4, y + 4, light);
    g.fill(x + 4, y2 - 3, x2 - 3, y2 - 1, shadow);     // shadow
    g.fill(x2 - 3, y + 4, x2 - 1, y2 - 3, shadow);
    g.fill(x2 - 4, y2 - 4, x2 - 3, y2 - 3, shadow);
}

void drawContents(gui::Gui2d& g, Contents const& c, float x, float y) {
    if (!c.valid || c.items.empty()) return;
    int const       cols = std::max(1, c.columns);
    PanelSize const size = panelSize(g, c);
    x                    = std::clamp(x, 0.f, std::max(0.f, g.width() - size.w));
    y                    = std::clamp(y, 0.f, std::max(0.f, g.height() - size.h));
    drawVanillaPanel(g, x, y, size.w, size.h, c.accent);

    std::uint32_t const dark = tinted(kSlotDark, c.accent), face = tinted(kSlotFace, c.accent), light = tinted(kSlotLight, c.accent);
    std::vector<gui::ItemIcon>                                    icons;
    std::vector<std::pair<std::size_t, std::pair<float, float>>> counts;
    for (std::size_t i = 0; i < c.items.size(); ++i) {
        float const sx = x + kBorder + static_cast<float>(i % cols) * kSlot;
        float const sy = y + kBorder + static_cast<float>(i / cols) * kSlot;
        // a sunken slot: dark top and left, light bottom and right
        g.fill(sx, sy, sx + kSlot - 1, sy + 1, dark);
        g.fill(sx, sy + 1, sx + 1, sy + kSlot - 1, dark);
        g.fill(sx + 1, sy + kSlot - 1, sx + kSlot, sy + kSlot, light);
        g.fill(sx + kSlot - 1, sy + 1, sx + kSlot, sy + kSlot - 1, light);
        g.fill(sx + 1, sy + 1, sx + kSlot - 1, sy + kSlot - 1, face);
        ItemStack const& s = c.items[i];
        if (s.isNull()) continue;
        icons.push_back({&s, sx + 1, sy + 1, 1.f});
        if (s.mCount > 1) counts.push_back({i, {sx + 1, sy + 1}});
    }
    g.items(icons);
    // the count at the bottom right of the item, as vanilla draws it
    for (auto const& [i, p] : counts) {
        std::string const n = std::to_string(static_cast<int>(c.items[i].mCount));
        g.text(n, p.first + 17.f - g.textWidth(n), p.second + 9.f, 0xFFFFFFFF, true);
    }
}

std::string i18n(std::string const& key, std::string const& fallback) {
    try {
        std::string s = getI18n().get(key, nullptr);
        if (!s.empty() && s != key) return s;
    } catch (...) {}
    return fallback;
}

// ---------------------------------------------------------------------------
// Server side samples (single player)

std::mutex             gSnapMu;
Contents               gEnderChest;
Contents               gInventory;
std::atomic<bool>      gPending{false};
std::atomic<int>       gGeneration{0};
std::int64_t           gLastRequest = 0;

void addItem(Contents& out, ItemStack const& stack) {
    static std::unique_ptr<SaveContext> const save = SaveContextFactory::createCloneSaveContext();
    std::shared_ptr<CompoundTag>              tag;
    if (!stack.isNull()) {
        try {
            tag = std::shared_ptr<CompoundTag>(stack.save(*save).release());
        } catch (...) {}
    }
    out.tags.push_back(std::move(tag));
}

Contents fromContainer(Container const& c, std::string title, int columns, std::vector<int> const& order = {}) {
    Contents out;
    out.title   = std::move(title);
    out.columns = columns;
    int const size = c.getContainerSize();
    if (order.empty()) {
        for (int i = 0; i < size; ++i) addItem(out, c.getItem(i));
    } else {
        for (int i : order) addItem(out, i < size ? c.getItem(i) : ItemStack::EMPTY_ITEM());
    }
    out.valid = !out.tags.empty();
    return out;
}

Contents enderChestOf(Player const& player) {
    auto ender = player.getEnderChestContainer();
    if (!ender) return {};
    Contents c = fromContainer(*ender, i18n("container.enderchest", "Ender Chest"), 9);
    return c; // malilib draws the ender chest untinted
}

int columnsFor(BlockActorType type, int size) {
    switch (type) {
    case BlockActorType::Hopper:
    case BlockActorType::BrewingStand: return 5;
    case BlockActorType::Dispenser:
    case BlockActorType::Dropper:
    case BlockActorType::Crafter:
    case BlockActorType::Furnace:
    case BlockActorType::BlastFurnace:
    case BlockActorType::Smoker:
    case BlockActorType::ChiseledBookshelf: return 3;
    default: return size < 9 ? std::max(1, size) : 9;
    }
}

Contents sampleBlock(Player& player, BlockPos const& pos) {
    BlockSource& bs = player.getDimensionBlockSource();
    BlockActor*  ba = bs.getBlockEntity(pos);
    if (!ba) return {};
    BlockActorType const type = ba->mType;
    switch (type) {
    case BlockActorType::EnderChest: return enderChestOf(player);
    case BlockActorType::Furnace:
    case BlockActorType::Chest:
    case BlockActorType::BrewingStand:
    case BlockActorType::Dispenser:
    case BlockActorType::Dropper:
    case BlockActorType::Hopper:
    case BlockActorType::ShulkerBox:
    case BlockActorType::BlastFurnace:
    case BlockActorType::Smoker:
    case BlockActorType::BarrelBlock:
    case BlockActorType::ChiseledBookshelf:
    case BlockActorType::DecoratedPot:
    case BlockActorType::Crafter: break;
    default: return {};
    }
    Block const&      block = bs.getBlock(pos);
    std::string const id    = stripNamespace(block.getTypeName());
    std::string       title = id;
    try {
        title = block.buildDescriptionName();
    } catch (...) {}
    if (type == BlockActorType::Chest) {
        // a large chest: the leading half first, like its screen
        auto& chest = static_cast<ChestBlockActor&>(*ba);
        if (ChestBlockActor* other = chest.mLargeChestPaired) {
            ChestBlockActor& lead   = chest.mPairLead ? chest : *other;
            ChestBlockActor& second = chest.mPairLead ? *other : chest;
            Contents         c;
            c.title   = i18n("container.chestDouble", "Large Chest");
            c.columns = 9;
            // each half's own 27 slots (getItem() of either half reads the pair)
            for (ChestBlockActor* half : {&lead, &second}) {
                auto const& own = static_cast<FillingContainer&>(*half).mItems.get();
                for (std::size_t i = 0; i < 27; ++i) addItem(c, i < own.size() ? own[i] : ItemStack::EMPTY_ITEM());
            }
            c.valid = true;
            return c;
        }
    }
    // Every vanilla container block actor derives from VanillaBlockActor.
    Container* container = static_cast<VanillaBlockActor*>(ba)->getContainer();
    if (!container) return {};
    Contents c = fromContainer(*container, title, columnsFor(type, container->getContainerSize()));
    if (type == BlockActorType::ShulkerBox && config::Generic::SHULKER_DISPLAY_BG_COLOR.getBooleanValue()) {
        std::string dye = id;
        if (auto p = dye.find("_shulker_box"); p != std::string::npos) dye = dye.substr(0, p);
        c.accent = dyeColor(dye);
    }
    return c;
}

Contents sampleEntity(Actor& actor) {
    if (actor.isPlayer()) {
        auto& player = static_cast<Player&>(actor);
        // the main inventory above the hotbar, like Java's inventory screen
        std::vector<int> order;
        for (int i = 9; i < 36; ++i) order.push_back(i);
        for (int i = 0; i < 9; ++i) order.push_back(i);
        return fromContainer(player.getInventory(), actor.getNameTag().empty() ? "Player" : actor.getNameTag(), 9, order);
    }
    std::string const id    = stripNamespace(actor.getTypeName());
    std::string const title = !actor.getNameTag().empty() ? actor.getNameTag() : i18n("entity." + id + ".name", id);
    if (auto comp = actor.getEntityContext().tryGetComponent<ContainerComponent>()) {
        Container const& c = *comp->mContainer;
        if (c.getContainerSize() > 0) return fromContainer(c, title, std::min(9, std::max(1, c.getContainerSize())));
    }
    // no inventory: the equipment (hand, off hand, armor)
    Contents c;
    c.title   = title;
    c.columns = 6;
    addItem(c, actor.getCarriedItem());
    addItem(c, actor.getOffhandSlot());
    for (int i = 0; i < 4; ++i) addItem(c, actor.getArmor(static_cast<SharedTypes::Legacy::ArmorSlot>(i)));
    c.valid = std::any_of(c.tags.begin(), c.tags.end(), [](auto const& t) { return t != nullptr; });
    return c;
}

// kind 0: the ender chest, 1: the looked at block / entity
void request(int kind, std::int64_t playerId, std::optional<BlockPos> block, std::int64_t entityId) {
    if (!ll::service::getServerInstance()) return; // dedicated server
    std::int64_t const now = millis();
    if (gPending.load() || now - gLastRequest < 200) return;
    gLastRequest  = now;
    gPending      = true;
    int const gen = gGeneration.load();
    ll::thread::ServerThreadExecutor::getDefault().execute([=] {
        Contents c;
        try {
            if (auto level = ll::service::getLevel()) {
                if (Player* player = level->getPlayer(ActorUniqueID{playerId})) {
                    if (kind == 0) c = enderChestOf(*player);
                    else if (block) c = sampleBlock(*player, *block);
                    else if (Actor* target = level->fetchEntity(ActorUniqueID{entityId}, false)) c = sampleEntity(*target);
                }
            }
        } catch (...) {}
        if (gen == gGeneration.load()) {
            // Keep the drawn item stacks while the contents stay the same: the
            // item renderer builds a block's icon mesh over a few frames, and a
            // new stack every sample would start it again (block icons then
            // come out as slivers).
            std::lock_guard lk(gSnapMu);
            Contents&       dst = kind == 0 ? gEnderChest : gInventory;
            if (!sameTags(dst, c)) dst = std::move(c);
        }
        gPending = false;
    });
}

// ---------------------------------------------------------------------------
// The hovered slot

enum class HoverKind { None, Shulker, EnderChest, Map };

struct Hover {
    HoverKind    kind = HoverKind::None;
    Contents     contents; // shulker box
    std::int64_t mapId = 0;
};

std::mutex        gHoverMu;
Hover             gHover;
bool              gHooked = false;
std::atomic<bool> gPreviewShown{false}; // a preview was drawn last frame: hide the vanilla tooltip

Hover classify(ItemStack const& stack) {
    Hover h;
    if (stack.isNull()) return h;
    std::string const id = stack.getTypeName();
    if (id.ends_with("shulker_box")) {
        h.kind              = HoverKind::Shulker;
        Contents& c         = h.contents;
        c.items             = std::vector<ItemStack>(27);
        c.title             = stack.getHoverName();
        if (config::Generic::SHULKER_DISPLAY_BG_COLOR.getBooleanValue()) {
            std::string dye = stripNamespace(id);
            if (auto p = dye.find("_shulker_box"); p != std::string::npos) dye = dye.substr(0, p);
            c.accent = dyeColor(dye);
        }
        if (stack.mUserData) {
            if (auto const* items = nbt::findList(*stack.mUserData, "Items")) {
                for (auto const& e : *items) {
                    if (!e || e->getId() != Tag::Compound) continue;
                    auto const& entry = static_cast<CompoundTag const&>(*e);
                    int const   slot  = static_cast<int>(nbt::num(entry, "Slot").value_or(-1));
                    if (slot < 0 || slot >= 27) continue;
                    c.items[static_cast<std::size_t>(slot)] = ItemStack::fromTag(entry);
                }
            }
        }
        // Java shows nothing for an empty box
        c.valid = std::any_of(c.items.begin(), c.items.end(), [](ItemStack const& s) { return !s.isNull(); });
    } else if (id == "minecraft:ender_chest") {
        h.kind = HoverKind::EnderChest;
    } else if (id == "minecraft:filled_map" && stack.mUserData) {
        if (auto uuid = nbt::num(*stack.mUserData, "map_uuid")) {
            h.kind  = HoverKind::Map;
            h.mapId = *uuid;
        }
    }
    return h;
}

void drawMap(gui::Gui2d& g, std::int64_t mapId, float x, float y) {
    auto ci = ll::service::getClientInstance();
    if (!ci || !ci->getLocalPlayer()) return;
    MapItemSavedData* data = ci->getLocalPlayer()->getLevel().getMapSavedData(ActorUniqueID{mapId});
    if (!data) return;
    std::vector<unsigned> const& pixels = *data->mPixels;
    if (pixels.size() != 128 * 128) return;
    float const size = static_cast<float>(config::Generic::MAP_PREVIEW_SIZE.getIntegerValue());
    float const px   = size / 128.f;
    x                = std::clamp(x, 2.f, std::max(2.f, g.width() - size - 2.f));
    y                = std::clamp(y, 2.f, std::max(2.f, g.height() - size - 2.f));
    // the frame of Java's map_background texture: brown edge, paper
    g.fill(x - 7, y - 7, x + size + 7, y + size + 7, 0xFF4A3420);
    g.fill(x - 6, y - 6, x + size + 6, y + size + 6, 0xFF8E6C47);
    g.fill(x - 5, y - 5, x + size + 5, y + size + 5, 0xFFE0D2B0);
    g.fill(x, y, x + size, y + size, 0xFFD6C9A3);
    // the pixels are ABGR; equal neighbours are drawn as one rectangle
    auto argb = [](unsigned p) -> std::uint32_t {
        return (p & 0xFF000000u) | ((p & 0xFF) << 16) | (p & 0xFF00) | ((p >> 16) & 0xFF);
    };
    for (int row = 0; row < 128; ++row) {
        int col = 0;
        while (col < 128) {
            unsigned const p   = pixels[static_cast<std::size_t>(row * 128 + col)];
            int            end = col + 1;
            while (end < 128 && pixels[static_cast<std::size_t>(row * 128 + end)] == p) ++end;
            if ((p >> 24) != 0) g.fill(x + col * px, y + row * px, x + end * px, y + (row + 1) * px, argb(p) | 0xFF000000);
            col = end;
        }
    }
}

} // namespace

LL_TYPE_INSTANCE_HOOK(
    MiniHudSlotHoveredHook,
    ll::memory::HookPriority::Normal,
    ContainerScreenController,
    &ContainerScreenController::$_onContainerSlotHovered,
    ::ui::ViewRequest,
    ::std::string const& collectionName,
    int                  index
) {
    auto result = origin(collectionName, index);
    try {
        using namespace config::Generic;
        if (SHULKER_BOX_PREVIEW.getBooleanValue() || MAP_PREVIEW.getBooleanValue()) {
            Hover h = classify(_getItemStack(collectionName, index));
            if (h.kind == HoverKind::EnderChest) {
                if (auto ci = ll::service::getClientInstance(); ci && ci->getLocalPlayer())
                    request(0, ci->getLocalPlayer()->getOrCreateUniqueID().rawID, std::nullopt, 0);
            }
            std::lock_guard lk(gHoverMu);
            gHover = std::move(h);
        }
    } catch (...) {}
    return result;
}

LL_TYPE_INSTANCE_HOOK(
    MiniHudSlotUnhoveredHook,
    ll::memory::HookPriority::Normal,
    ContainerScreenController,
    &ContainerScreenController::$_onContainerSlotUnhovered,
    ::ui::ViewRequest,
    ::std::string const& collectionName,
    int                  index
) {
    clearHover();
    return origin(collectionName, index);
}

LL_TYPE_INSTANCE_HOOK(
    MiniHudPreviewTooltipHook,
    ll::memory::HookPriority::Normal,
    HoverTextRenderer,
    &HoverTextRenderer::$render,
    void,
    MinecraftUIRenderContext& renderContext,
    IClientInstance&          client,
    UIControl&                owner,
    int                       pass
) {
    if (gPreviewShown.load()) return;
    origin(renderContext, client, owner, pass);
}

void clearHover() {
    std::lock_guard lk(gHoverMu);
    gHover        = Hover{};
    gPreviewShown = false;
}

void renderScreen(gui::Gui2d& g, float mouseX, float mouseY) {
    using namespace config::Generic;
    std::lock_guard lk(gHoverMu);
    // malilib: 8 right of the cursor, the panel's bottom 18 above it
    float const x     = mouseX + 8.f;
    auto        above = [&](Contents const& c) { return mouseY - panelSize(g, c).h - 18.f; };
    bool        shown = false;
    switch (gHover.kind) {
    case HoverKind::Shulker:
        if (!SHULKER_BOX_PREVIEW.getBooleanValue()) break;
        if (SHULKER_DISPLAY_REQUIRE_SHIFT.getBooleanValue() && !shiftDown()) break;
        drawContents(g, gHover.contents, x, above(gHover.contents));
        shown = gHover.contents.valid;
        break;
    case HoverKind::EnderChest: {
        if (!SHULKER_BOX_PREVIEW.getBooleanValue() || !SHULKER_DISPLAY_ENDER_CHEST.getBooleanValue()) break;
        if (SHULKER_DISPLAY_REQUIRE_SHIFT.getBooleanValue() && !shiftDown()) break;
        if (auto ci = ll::service::getClientInstance(); ci && ci->getLocalPlayer())
            request(0, ci->getLocalPlayer()->getOrCreateUniqueID().rawID, std::nullopt, 0);
        std::lock_guard sl(gSnapMu);
        materialize(gEnderChest);
        drawContents(g, gEnderChest, x, above(gEnderChest));
        shown = gEnderChest.valid;
        break;
    }
    case HoverKind::Map:
        if (!MAP_PREVIEW.getBooleanValue()) break;
        if (MAP_PREVIEW_REQUIRE_SHIFT.getBooleanValue() && !shiftDown()) break;
        drawMap(g, gHover.mapId, x + 4.f, mouseY + 12.f);
        shown = true;
        break;
    default: break;
    }
    gPreviewShown = shown;
}

void renderHud(gui::Gui2d& g) {
    if (!config::Generic::INVENTORY_PREVIEW_ENABLED.getBooleanValue()) return;
    if (!config::Hotkeys::INVENTORY_PREVIEW.getKeyBind().isKeyBindHeld()) {
        std::lock_guard lk(gSnapMu);
        gInventory = Contents{};
        return;
    }
    auto ci = ll::service::getClientInstance();
    if (!ci || !ci->getLocalPlayer()) return;
    HitResult const&        hit = ci->getLatestHitResult();
    std::optional<BlockPos> block;
    std::int64_t            entity = 0;
    if (hit.mType == HitResultType::Tile) block = hit.mBlock;
    else if (hit.mType == HitResultType::Entity) {
        if (Actor* target = hit.getEntity()) entity = target->getOrCreateUniqueID().rawID;
    }
    if (!block && entity == 0) {
        std::lock_guard lk(gSnapMu);
        gInventory = Contents{};
        return;
    }
    request(1, ci->getLocalPlayer()->getOrCreateUniqueID().rawID, block, entity);
    std::lock_guard lk(gSnapMu);
    materialize(gInventory);
    if (!gInventory.valid) return;
    PanelSize const size = panelSize(g, gInventory);
    drawContents(g, gInventory, g.width() / 2.f - size.w / 2.f, g.height() / 2.f + 12.f);
}

bool install() {
    if (!gHooked)
        gHooked = MiniHudSlotHoveredHook::hook() == 0 && MiniHudSlotUnhoveredHook::hook() == 0
               && MiniHudPreviewTooltipHook::hook() == 0;
    return gHooked;
}

void uninstall() {
    if (!gHooked) return;
    MiniHudSlotHoveredHook::unhook();
    MiniHudSlotUnhoveredHook::unhook();
    MiniHudPreviewTooltipHook::unhook();
    gHooked       = false;
    gPreviewShown = false;
    ++gGeneration;
}

} // namespace minihud::previews
