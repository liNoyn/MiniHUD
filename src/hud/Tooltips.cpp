// SPDX-License-Identifier: LGPL-3.0-only
// Port of the item tooltip additions of sakura-ryoko/minihud 1.21
// (MiscUtils.addAxolotlTooltip / addSalmonTooltip / addBeeTooltip /
// addHoneyTooltip / addItemModelTooltip / addFoodTooltip / addLodestoneTooltip,
// LGPL-3.0). Java adds them in ItemStack.getTooltipLines(); Bedrock builds the
// hover text in ItemStackBase::getFormattedHovertext(), which is hooked here.
//
// Not ported: bundleTooltips (Bedrock's bundle tooltip already shows the fill
// level and contents) and customModelTooltips (no custom_model_data on Bedrock).
// itemModelTooltips shows the item identifier (and the aux value), the closest
// Bedrock equivalent of the Java item model id.
#include "hud/Tooltips.h"

#include <cmath>
#include <string>
#include <vector>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/Bedrock.h"
#include "mc/safety/RedactableString.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemStackBase.h"
#include "mc/world/item/components/IFoodItemComponent.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/VanillaStates.h"
#include "mc/world/level/position_trackingdb/CacheManager.h"
#include "mc/world/level/position_trackingdb/PositionTrackingDBClient.h"
#include "mc/world/level/position_trackingdb/PositionTrackingDBServer.h"
#include "mc/world/level/position_trackingdb/TrackingRecord.h"

#include "config/Configs.h"
#include "util/Lang.h"
#include "util/Nbt.h"
#include "util/StringUtils.h"

namespace minihud::tooltips {
namespace {

bool gHooked = false;

std::string prettyId(std::string s) {
    if (auto p = s.find(':'); p != std::string::npos) s = s.substr(p + 1);
    return s;
}

bool isItem(ItemStackBase const& stack, std::string_view name) { return stack.getTypeName() == name; }

void addAxolotl(ItemStackBase const& stack, std::vector<std::string>& out) {
    // Bedrock's axolotl "Variant": 0 lucy, 1 cyan, 2 gold, 3 wild, 4 blue
    static constexpr char const* kNames[] = {"lucy", "cyan", "gold", "wild", "blue"};
    if (!isItem(stack, "minecraft:axolotl_bucket")) return;
    int variant = 0;
    if (stack.mUserData) variant = static_cast<int>(nbt::num(*stack.mUserData, "Variant").value_or(0));
    std::string const name = (variant >= 0 && variant < 5) ? kNames[variant] : "?";
    out.push_back(tr("minihud.label.axolotl_tooltip.label") + "§r" + tr("minihud.label.axolotl_tooltip.value", {name, std::to_string(variant)}));
}

void addSalmon(ItemStackBase const& stack, std::vector<std::string>& out) {
    // The bucket keeps the entity's component groups: "+scale_small" / "+scale_normal" / "+scale_large"
    if (!isItem(stack, "minecraft:salmon_bucket") || !stack.mUserData) return;
    auto const* defs = nbt::findList(*stack.mUserData, "definitions");
    if (!defs) return;
    for (auto const& d : *defs) {
        if (!d || d->getId() != Tag::String) continue;
        std::string const& s = static_cast<StringTag const&>(*d);
        if (s == "+scale_small") out.push_back(tr("minihud.label.salmon_tooltip.label_small"));
        else if (s == "+scale_normal") out.push_back(tr("minihud.label.salmon_tooltip.label_medium"));
        else if (s == "+scale_large") out.push_back(tr("minihud.label.salmon_tooltip.label_large"));
    }
}

bool isBeehive(ItemStackBase const& stack) { return isItem(stack, "minecraft:beehive") || isItem(stack, "minecraft:bee_nest"); }

void addBees(ItemStackBase const& stack, std::vector<std::string>& out) {
    if (!isBeehive(stack)) return;
    ListTag const* occupants = stack.mUserData ? nbt::findList(*stack.mUserData, "Occupants") : nullptr;
    int            count = 0, babies = 0;
    std::vector<std::string> names;
    if (occupants) {
        for (auto const& o : *occupants) {
            if (!o || o->getId() != Tag::Compound) continue;
            ++count;
            auto const& bee = static_cast<CompoundTag const&>(*o);
            if (auto const* save = nbt::compound(bee, "SaveData")) {
                if (nbt::num(*save, "IsBaby").value_or(0) != 0) ++babies;
                if (auto name = nbt::str(*save, "CustomName"); name && !name->empty()) names.push_back(*name);
            }
        }
    }
    out.push_back(
        babies > 0 ? tr("minihud.label.bee_tooltip.count_babies", {std::to_string(count), std::to_string(babies)})
                   : tr("minihud.label.bee_tooltip.count", {std::to_string(count)})
    );
    for (auto const& n : names) out.push_back(tr("minihud.label.bee_tooltip.name", {n}));
}

void addHoney(ItemStackBase const& stack, std::vector<std::string>& out) {
    if (!isBeehive(stack)) return;
    std::string level = "0";
    if (stack.mBlock) {
        if (auto v = stack.mBlock->getState<int>(VanillaStates::BeehiveHoneyLevel()); v && *v >= 0 && *v <= 5) level = std::to_string(*v);
    }
    out.push_back(tr("minihud.label.honey_info.level", {level}));
}

void addItemModel(ItemStackBase const& stack, std::vector<std::string>& out) {
    std::string const id = stack.getTypeName();
    if (id.empty()) return;
    if (id.starts_with("minecraft:") && !config::Generic::ITEM_MODEL_TOOLTIPS_SHOW_VANILLA.getBooleanValue()) return;
    std::string s = id;
    if (short const aux = stack.getAuxValue(); aux != 0) s += " / " + std::to_string(aux);
    out.push_back(tr("minihud.label.item_model_tooltip", {s}));
}

void addFood(ItemStackBase const& stack, std::vector<std::string>& out) {
    Item const* item = stack.mItem.get();
    if (!item) return;
    IFoodItemComponent* food = item->getFood();
    if (!food) return;
    // Java shows nutrition / 2 and the saturation points; Bedrock's saturation
    // is nutrition * modifier * 2.
    int const   nutrition  = food->getNutrition();
    float const saturation = static_cast<float>(nutrition) * food->getSaturationModifier() * 2.0f;
    out.push_back(tr("minihud.label.food_tooltip", {str::sprintf("%.1f", nutrition / 2.0), str::sprintf("%.1f", saturation)}));
}

PositionTrackingDB::TrackingRecord const* findRecord(PositionTrackingDB::CacheManager const* cache, unsigned id) {
    if (!cache) return nullptr;
    for (auto const& [key, record] : *cache->mLocalCache) {
        if (record && static_cast<unsigned>(key.mRawId) == id) return record.get();
    }
    return nullptr;
}

void addLodestone(ItemStackBase const& stack, Level& level, std::vector<std::string>& out) {
    if (!isItem(stack, "minecraft:lodestone_compass") || !stack.mUserData) return;
    auto const handle = nbt::num(*stack.mUserData, "trackingHandle");
    if (!handle) return;
    unsigned const id = static_cast<unsigned>(*handle);
    // The client cache is filled once the compass asked the server; in single
    // player the server's database knows every lodestone.
    PositionTrackingDB::TrackingRecord const* record = nullptr;
    if (auto* client = level.getPositionTrackerDBClient()) record = findRecord(client->mLocalCache.get(), id);
    if (!record) {
        if (auto server = ll::service::getLevel()) {
            if (auto* db = server->getPositionTrackerDBServer()) record = findRecord(db->mLocalCache.get(), id);
        }
    }
    if (!record) return;
    static constexpr char const* kDims[] = {"overworld", "the_nether", "the_end"};
    int const   dim  = static_cast<int>(record->mDimensionType->mValue);
    BlockPos const& p = *record->mPosition;
    out.push_back(tr(
        "minihud.label.lodestone_tooltip",
        {(dim >= 0 && dim < 3) ? kDims[dim] : std::to_string(dim), str::sprintf("%d, %d, %d", p.x, p.y, p.z)}
    ));
}

// maruohon's itemNbtEnabled: the identifier and the tag count, and the whole
// user data while one of the "Show Item NBT" keys is held.
void addNbt(ItemStackBase const& stack, std::vector<std::string>& out) {
    out.push_back(tr("minihud.tooltip.item.registry_name", {stack.getTypeName()}));
    if (!stack.mUserData || stack.mUserData->empty()) return;
    bool const pretty = config::Hotkeys::ITEM_NBT_KEY_PRETTY.getKeyBind().isKeyBindHeld();
    bool const plain  = !pretty && config::Hotkeys::ITEM_NBT_KEY_STRING.getKeyBind().isKeyBindHeld();
    if (!pretty && !plain) {
        out.push_back(tr("minihud.tooltip.item.nbt", {std::to_string(stack.mUserData->size())}));
        return;
    }
    std::string const snbt = pretty ? stack.mUserData->toSnbt(SnbtFormat::PrettyChatPrint, 2) : stack.mUserData->toSnbt(SnbtFormat::Minimize, 0);
    std::string const base = tr("minihud.tooltip.item.stringified_nbt_base_color");
    constexpr std::size_t kMaxLines = 40;
    std::size_t           lines     = 0;
    auto push = [&](std::string line) {
        if (lines++ < kMaxLines) out.push_back(pretty ? line : base + line);
        else if (lines == kMaxLines + 1) out.push_back("§8...");
    };
    if (pretty) {
        std::size_t start = 0;
        while (start <= snbt.size()) {
            std::size_t const end = snbt.find('\n', start);
            push(snbt.substr(start, end == std::string::npos ? std::string::npos : end - start));
            if (end == std::string::npos) break;
            start = end + 1;
        }
    } else {
        // wrap the one line form (byte based; never splits a UTF-8 character)
        constexpr std::size_t kWidth = 60;
        std::size_t           start  = 0;
        while (start < snbt.size()) {
            std::size_t end = std::min(snbt.size(), start + kWidth);
            while (end < snbt.size() && (static_cast<unsigned char>(snbt[end]) & 0xC0) == 0x80) ++end;
            push(snbt.substr(start, end - start));
            start = end;
        }
    }
}

std::vector<std::string> extraLines(ItemStackBase const& stack, Level& level) {
    using namespace config::Generic;
    std::vector<std::string> out;
    if (stack.isNull()) return out;
    if (AXOLOTL_TOOLTIPS.getBooleanValue()) addAxolotl(stack, out);
    if (SALMON_TOOLTIPS.getBooleanValue()) addSalmon(stack, out);
    if (BEE_TOOLTIPS.getBooleanValue()) addBees(stack, out);
    if (HONEY_TOOLTIPS.getBooleanValue()) addHoney(stack, out);
    if (FOOD_TOOLTIPS.getBooleanValue()) addFood(stack, out);
    if (LODESTONE_TOOLTIPS.getBooleanValue()) addLodestone(stack, level, out);
    if (ITEM_MODEL_TOOLTIPS.getBooleanValue()) addItemModel(stack, out);
    if (ITEM_NBT_ENABLED.getBooleanValue()) addNbt(stack, out);
    return out;
}

} // namespace

LL_TYPE_INSTANCE_HOOK(
    MiniHudHoverTextHook,
    ll::memory::HookPriority::Normal,
    ItemStackBase,
    &ItemStackBase::getFormattedHovertext,
    ::Bedrock::Safety::RedactableString,
    ::Level& level,
    bool     showCategory
) {
    auto text = origin(level, showCategory);
    try {
        for (auto const& line : extraLines(*this, level)) {
            text.mUnredactedString += "\n" + line;
            if (text.mRedactedString) *text.mRedactedString += "\n" + line;
        }
    } catch (...) {}
    return text;
}

bool install() {
    if (!gHooked) gHooked = MiniHudHoverTextHook::hook() == 0;
    return gHooked;
}

void uninstall() {
    if (gHooked) MiniHudHoverTextHook::unhook();
    gHooked = false;
}

} // namespace minihud::tooltips
