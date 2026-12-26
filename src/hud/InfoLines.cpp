// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.event.RenderHandler (maruohon/minihud, LGPL-3.0).
// The line texts are MiniHUD's; where Bedrock has no direct equivalent the
// closest data is used (see docs/PORTING.md, "Info lines").
#include "hud/InfoLines.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <optional>
#include <string_view>

#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/particlesystem/particle/ParticleSystemEngine.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/game/LevelRenderer.h"
#include "mc/deps/application/AppPlatform.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/Tick.h"
#include "mc/world/level/biome/Biome.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BrightnessPair.h"
#include "mc/world/level/chunk/ChunkSource.h"
#include "mc/world/level/chunk/LevelChunk.h"
#include "mc/world/level/chunk/LevelChunkBlockActorStorage.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/phys/HitResult.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/attribute/Attribute.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/world/attribute/SharedAttributes.h"
#include "mc/world/effect/EffectDuration.h"
#include "mc/world/effect/MobEffect.h"
#include "mc/world/effect/MobEffectInstance.h"
#include "mc/world/level/Weather.h"

#include "config/Configs.h"
#include "config/Values.h"
#include "data/ClientStats.h"
#include "data/DataStorage.h"
#include "net/ServerLink.h"
#include "data/ServerSampler.h"
#include "data/ServerTargetData.h"
#include "gui/Gui2d.h"
#include "mod/HarnessLink.h"
#include "util/Direction.h"
#include "util/Lang.h"
#include "util/SlimeChunk.h"
#include "util/StringUtils.h"
#include "util/SystemMemory.h"

namespace minihud::hud {

namespace {

using config::Generic::REQUIRE_SNEAK;

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::int64_t nowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

long long bytesToMb(std::uint64_t b) { return static_cast<long long>(b / 1024 / 1024); }

// Java's String.length() for the sort-by-length option.
std::size_t javaLength(std::string const& s) {
    std::size_t n = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++n;
    }
    return n;
}

std::string withNamespace(std::string s) {
    if (s.find(':') == std::string::npos) s = "minecraft:" + s;
    return s;
}

// "minecraft:zombie_villager" -> "Zombie Villager"
std::string prettyName(std::string s) {
    if (auto p = s.find(':'); p != std::string::npos) s = s.substr(p + 1);
    bool upper = true;
    for (auto& c : s) {
        if (c == '_') {
            c     = ' ';
            upper = true;
        } else if (upper) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            upper = false;
        }
    }
    return s;
}

bool isInsideWorld(Dimension const& dim, BlockPos const& pos) {
    return pos.y >= dim.mHeightRange->mMin && pos.y < dim.mHeightRange->mMax;
}

bool anyEnabled(std::initializer_list<InfoLine> types) {
    return std::any_of(types.begin(), types.end(), [](InfoLine t) { return minihud::isEnabled(t); });
}

std::string formatDuration(long long ms);

// MiniHUD 1.21 SpeedUnits: {suffix, factor from m/s}
std::pair<std::string, double> speedUnit() {
    static constexpr double kFactors[] = {1.0, 3.6, 3.28084, 2.23694, 1.0 / 299792458.0, 1.0 / 343.0};
    static constexpr char const* kKeys[] = {"mps", "kmph", "fps", "mph", "c", "mach"};
    int const i = std::clamp(config::Generic::SPEED_UNITS.getIndex(), 0, 5);
    return {tr(std::string("minihud.label.speed_units.") + kKeys[i]), kFactors[i]};
}
std::string speedText(double mps) {
    auto const [unit, f] = speedUnit();
    double const v       = mps * f;
    // light speed fractions are tiny: show them in scientific notation
    return (f < 1e-6 && v != 0 ? str::sprintf("%.3e", v) : str::sprintf("%.3f", v)) + " " + unit;
}

// InfoLineCopperAging.formatCountdown(), per the copperAgingMode option.
std::string copperCountdown(std::int64_t remaining) {
    if (remaining <= 0) return {};
    long long const day      = remaining / 24000;
    int const       dayTicks = static_cast<int>(remaining % 24000);
    int const       hour     = (dayTicks / 1000 + 6) % 24;
    int const       min      = static_cast<int>(dayTicks / 16.666666) % 60;
    int const       sec      = static_cast<int>(dayTicks / 0.277777) % 60;
    std::string const game   = tr("minihud.info_line.entity_copper_aging.game_time",
                                  {std::to_string(day), str::sprintf("%02d", hour), str::sprintf("%02d", min), str::sprintf("%02d", sec)});
    // 50 ms per tick
    std::string const real  = tr("minihud.info_line.entity_copper_aging.real_time", {formatDuration(remaining * 50LL)});
    std::string const ticks = tr("minihud.info_line.entity_copper_aging.ticks", {std::to_string(remaining)});
    switch (config::Generic::COPPER_AGING_MODE.getIndex()) {
    case 1: return game;
    case 2: return real;
    case 3: return ticks;
    case 4: return game + " / " + real;
    case 5: return game + " [" + ticks + "]";
    case 6: return "[" + ticks + "] / " + real;
    case 7: return game + " [" + ticks + "] / " + real;
    default: return {};
    }
}

// MiscUtils.formatDuration(): maruohon's form, or sakura's durationFormatType.
std::string formatDuration(long long ms) {
    switch (config::Generic::DURATION_FORMAT_TYPE.getIndex()) {
    case 1: return str::formatJavaDuration("HH:mm:ss.SSS", ms).value_or("?");
    case 2: { // DurationFormatUtils.formatDurationWords(ms, true, true)
        long long const total = ms / 1000;
        long long const parts[4] = {total / 86400, (total / 3600) % 24, (total / 60) % 60, total % 60};
        char const*     names[4] = {"day", "hour", "minute", "second"};
        int first = 0, last = 3;
        while (first < 3 && parts[first] == 0) ++first;
        while (last > first && parts[last] == 0) --last;
        std::string out;
        for (int i = first; i <= last; ++i) {
            if (!out.empty()) out += ' ';
            out += std::to_string(parts[i]) + ' ' + names[i] + (parts[i] == 1 ? "" : "s");
        }
        return out;
    }
    case 3: return str::formatJavaDuration("'P'yyyy'Y'M'M'd'DT'H'H'm'M's.SSS'S'", ms).value_or("?");
    case 4: {
        auto s = str::formatJavaDuration(config::Generic::DURATION_FORMAT_STRING.getValue(), ms);
        return s ? *s : tr("minihud.label.duration_format.error.invalid");
    }
    default: break;
    }
    long long const total = ms / 1000;
    long long const h = total / 3600, m = (total / 60) % 60, sec = total % 60;
    if (h > 0) return str::sprintf("%lldh %02lldm %02llds", h, m, sec);
    if (m > 0) return str::sprintf("%lldm %02llds", m, sec);
    return str::sprintf("%llds", sec);
}

struct AttrValue {
    float current = 0, max = 0, base = 0;
};

std::optional<AttrValue> attribute(Actor const& actor, Attribute const& attr) {
    AttributeInstanceConstRef const ref = actor.getAttribute(attr);
    AttributeInstance const*        inst = ref.mPtr;
    if (!inst) return std::nullopt;
    return AttrValue{inst->mCurrentValue, inst->mCurrentMaxValue, inst->mDefaultValue};
}

// Player.getXpNeededForNextLevel() / the total of the previous levels.
int xpForLevel(int level) {
    if (level <= 15) return 2 * level + 7;
    if (level <= 30) return 5 * level - 38;
    return 9 * level - 158;
}
int totalXpAtLevel(int level) {
    double const l = level;
    if (level <= 16) return static_cast<int>(l * l + 6 * l);
    if (level <= 31) return static_cast<int>(2.5 * l * l - 40.5 * l + 360);
    return static_cast<int>(4.5 * l * l - 162.5 * l + 2220);
}

// World.getTime(): the total game time. The client level counts from the
// login; the integrated server's level keeps the saved total.
long long totalGameTime(Level const& clientLevel) {
    if (auto server = ll::service::getLevel()) return static_cast<long long>(server->getCurrentTick().tickID);
    auto const client = static_cast<long long>(clientLevel.getCurrentTick().tickID);
    // MiniHUD-Server: the server's total (the client counts from the login),
    // kept moving with the client ticks between the samples.
    static long long offset = 0, seenTick = -1;
    if (auto snap = data::ServerSampler::get(); snap.valid && snap.tick > 0) {
        if (snap.tick != seenTick) {
            seenTick = snap.tick;
            offset   = snap.tick - client;
        }
        return client + offset;
    }
    seenTick = -1;
    return client;
}

bool isHorseLike(std::string const& type) {
    static constexpr std::string_view kTypes[] = {
        "minecraft:horse", "minecraft:donkey", "minecraft:mule", "minecraft:skeleton_horse", "minecraft:zombie_horse",
        "minecraft:llama", "minecraft:trader_llama", "minecraft:camel",
    };
    return std::any_of(std::begin(kTypes), std::end(kTypes), [&](std::string_view t) { return type == t; });
}

// Bedrock panda genetics (panda.json "minecraft:genetics"): the allele
// ranges of each gene; weak and brown are recessive.
std::pair<char const*, bool> pandaGene(int allele) {
    if (allele == 0) return {"lazy", false};
    if (allele == 1) return {"worried", false};
    if (allele == 2) return {"playful", false};
    if (allele == 3) return {"aggressive", false};
    if (allele >= 4 && allele <= 7) return {"weak", true};
    if (allele >= 8 && allele <= 9) return {"brown", true};
    return {"normal", false};
}

std::optional<int> blockStateInt(Block const& block, std::string const& name) {
    auto const& root = *block.mSerializationId;
    if (!root.contains("states")) return std::nullopt;
    auto const& states = root.at("states");
    if (!states.is_object()) return std::nullopt;
    auto const& tag = states.get<CompoundTag>();
    if (!tag.contains(name)) return std::nullopt;
    auto const& v = tag.at(name);
    if (!v.is_number_integer()) return std::nullopt;
    return static_cast<int>(v.get<IntTag>().data);
}

bool anyServerTargetLine() {
    return anyEnabled(
        {InfoLine::SCULK_WARNING_LEVEL,
         InfoLine::WEATHER,
         InfoLine::BEE_COUNT,
         InfoLine::COMPARATOR_OUTPUT,
         InfoLine::FURNACE_XP,
         InfoLine::ZOMBIE_CONVERSION,
         InfoLine::ENTITY_HOME_POS,
         InfoLine::PANDA_GENE,
         InfoLine::LOOKING_AT_EFFECTS,
         InfoLine::LOOKING_AT_PLAYER_EXP,
         InfoLine::DOLPHIN_TREASURE,
         InfoLine::ENTITY_COPPER_AGING}
    );
}

} // namespace

InfoLines& InfoLines::get() {
    static InfoLines instance;
    return instance;
}

void InfoLines::clear() {
    mLines.clear();
    mEnabled = false;
}

void InfoLines::onClientTick() {
    auto        ci     = ll::service::getClientInstance();
    LocalPlayer* player = ci ? ci->getLocalPlayer() : nullptr;

    mEnabled = config::Generic::INFO_LINES_RENDERING_TOGGLE.getBooleanValue() && player != nullptr
            && (!REQUIRE_SNEAK.getBooleanValue() || player->isSneaking())
            && config::Hotkeys::REQUIRED_KEY.getKeyBind().isKeyBindHeld();

    if (mEnabled
        && (anyEnabled({InfoLine::SERVER_TPS, InfoLine::MOB_CAPS, InfoLine::ENTITIES_CLIENT_WORLD, InfoLine::LOADED_CHUNKS_COUNT, InfoLine::DIFFICULTY})
            || (net::ServerLink::available() && anyEnabled({InfoLine::TIME_WORLD, InfoLine::TIME_TOTAL_MODULO})))) {
        data::ServerSampler::request();
    }
    if (mEnabled && anyServerTargetLine()) {
        HitResult const&    hit = ci->getLatestHitResult();
        std::optional<BPos> block;
        std::int64_t        entity = 0;
        if (hit.mType == HitResultType::Tile) block = BPos{hit.mBlock.x, hit.mBlock.y, hit.mBlock.z};
        if (hit.mType == HitResultType::Entity) {
            if (Actor* target = hit.getEntity()) entity = target->getOrCreateUniqueID().rawID;
        }
        data::ServerTargetData::request(static_cast<int>(player->getDimensionId()), player->getOrCreateUniqueID().rawID, block, entity);
    }
}

void InfoLines::updateFps() {
    ++mFpsCounter;
    std::int64_t const t = nowMs();
    if (t >= mFpsUpdateTime + 1000) {
        mFpsUpdateTime = t;
        mFps           = mFpsCounter;
        mFpsCounter    = 0;
    }
}

void InfoLines::render(gui::Gui2d& g) {
    if (!mEnabled) return;
    if (minihud::isEnabled(InfoLine::FPS)) updateFps();

    // Only update the text once per game tick
    std::int64_t const t = nowNs();
    if (t - mInfoUpdateTime >= 50'000'000LL) {
        updateLines();
        mInfoUpdateTime = t;
    }
    if (mLines.empty()) return;

    // malilib StringListRendererWidget
    float const scale   = std::max(0.1f, config::Generic::HUD_SCALE.getFloatValue());
    float const lineH   = gui::Gui2d::fontHeight() + 1.f;
    float const screenW = g.width() / scale;
    float const screenH = g.height() / scale;
    float       maxW    = 0;
    std::vector<float> widths;
    widths.reserve(mLines.size());
    for (auto const& l : mLines) {
        widths.push_back(g.textWidth(l));
        maxW = std::max(maxW, widths.back());
    }
    float const w    = maxW + 4.f;
    float const h    = static_cast<float>(mLines.size()) * lineH + 2.f;
    float const offX = static_cast<float>(config::Generic::HUD_OFFSET_X.getIntegerValue());
    float const offY = static_cast<float>(config::Generic::HUD_OFFSET_Y.getIntegerValue());

    auto const loc = config::Internal::HUD_LOCATION.getValue<ScreenLocation>();
    int const  col = static_cast<int>(loc) % 3; // 0 left, 1 center, 2 right
    int const  row = static_cast<int>(loc) / 3; // 0 top, 1 center, 2 bottom
    float const x0 = col == 0 ? offX : col == 1 ? (screenW - w) / 2.f : screenW - w - offX;
    float const y0 = row == 0 ? offY : row == 1 ? (screenH - h) / 2.f : screenH - h - offY;

    bool const          bg      = config::Generic::HUD_BACKGROUND_ENABLED.getBooleanValue();
    std::uint32_t const bgColor = config::Generic::HUD_BACKGROUND_COLOR.getIntegerValue();
    std::uint32_t const color   = config::Generic::HUD_TEXT_COLOR.getIntegerValue();
    bool const          shadow  = config::Generic::HUD_TEXT_SHADOW.getBooleanValue();

    for (std::size_t i = 0; i < mLines.size(); ++i) {
        float const lw = widths[i];
        float const tx = col == 0 ? x0 + 2.f : col == 1 ? x0 + (w - lw) / 2.f : x0 + w - 2.f - lw;
        float const ty = y0 + 2.f + static_cast<float>(i) * lineH;
        if (bg) g.fill((tx - 2.f) * scale, (ty - 1.f) * scale, (tx + lw + 2.f) * scale, (ty + lineH - 1.f) * scale, bgColor);
        g.text(mLines[i], tx * scale, ty * scale, mColors[i] ? mColors[i] : color, shadow, scale);
    }
}

void InfoLines::updateLines() {
    mLines.clear();
    mAddedTypes.clear();

    auto ci = ll::service::getClientInstance();
    if (!ci || !ci->getLocalPlayer()) return;

    // Get the info line order based on the configs
    std::vector<std::pair<int, InfoLine>> positions;
    for (int i = 0; i < static_cast<int>(InfoLine::COUNT); ++i) {
        auto const type = static_cast<InfoLine>(i);
        if (minihud::isEnabled(type)) positions.emplace_back(infoLine(type).getLineOrder(), type);
    }
    std::stable_sort(positions.begin(), positions.end(), [](auto const& a, auto const& b) {
        if (a.first < 0) return false;
        if (b.first < 0) return true;
        return a.first < b.first;
    });

    for (auto const& [order, type] : positions) {
        try {
            addLine(type);
        } catch (std::exception const&) {
            addLine(infoLine(type).getName() + ": exception");
        }
    }

    if (config::Generic::SORT_LINES_BY_LENGTH.getBooleanValue()) {
        std::stable_sort(mLines.begin(), mLines.end(), [](std::string const& a, std::string const& b) {
            return javaLength(a) > javaLength(b);
        });
        if (config::Generic::SORT_LINES_REVERSED.getBooleanValue()) std::reverse(mLines.begin(), mLines.end());
    }

    // port: the lines other mods share through Harness, below MiniHUD's own
    mColors.assign(mLines.size(), 0);
    if (config::Generic::HARNESS_HUD_LINES.getBooleanValue()) {
        for (auto const& line : harness_link::hudLines()) {
            mLines.push_back(line.text);
            mColors.push_back(line.color);
        }
    }
}

void InfoLines::addLine(InfoLine type) {
    auto         ci     = ll::service::getClientInstance();
    LocalPlayer& player = *ci->getLocalPlayer();
    Level&       level  = player.getLevel();
    BlockSource& bs     = player.getDimensionBlockSource();
    Dimension&   dim    = player.getDimension();
    Vec3 const   feet   = player.getFeetPos();
    double const x = feet.x, y = feet.y, z = feet.z;
    BlockPos const pos{static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), static_cast<int>(std::floor(z))};
    auto&          data = data::DataStorage::get();
    HitResult const& hit = ci->getLatestHitResult();

    auto added = [&](std::initializer_list<InfoLine> types) {
        return std::any_of(types.begin(), types.end(), [&](InfoLine t) { return mAddedTypes.contains(t); });
    };
    auto markAdded = [&](std::initializer_list<InfoLine> types) {
        for (auto t : types) mAddedTypes.insert(t);
    };

    switch (type) {
    case InfoLine::FPS: addLine(str::sprintf("%d fps", mFps)); break;

    case InfoLine::MEMORY_USAGE: {
        std::uint64_t used = 0, max = 0;
        if (auto app = ll::service::getAppPlatform()) {
            used                    = app->getUsedMemory();
            std::uint64_t const phys = app->getTotalPhysicalMemory();
            max                     = app->getMemoryLimit();
            if (max == 0 || (phys > 0 && max > phys)) max = phys;
        }
        if (max == 0) max = 1;
        std::uint64_t const total = sys::processCommittedBytes();
        addLine(str::sprintf(
            "Mem: % 2lld%% %03lld/%03lldMB | Allocated: % 2lld%% %03lldMB",
            static_cast<long long>(used * 100 / max),
            bytesToMb(used),
            bytesToMb(max),
            static_cast<long long>(total * 100 / max),
            bytesToMb(total)
        ));
        break;
    }

    case InfoLine::TIME_REAL: {
        auto const  now = std::chrono::system_clock::now();
        std::time_t tt  = std::chrono::system_clock::to_time_t(now);
        std::tm     tm{};
        localtime_s(&tm, &tt);
        int const ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000);
        // malilib TimeFormat (dateFormatType); "formatted" uses realTimeFormat
        static constexpr char const* kPatterns[] = {
            "yyyy-MM-dd_HH.mm.ss",
            "yyyy-MM-dd'T'HH:mm:ss.SSS",
            "yyyy-MM-dd'T'HH:mm:ss.SSSXXX",
            nullptr,
            "EEE, d MMM yyyy HH:mm:ss Z",
            "HH:mm:ss",
            "hh:mm a",
            "EEE, hh:mm a",
            "EEE MMM dd, hh:mm a",
            "yyyy-MM-dd",
        };
        int const   type    = config::Generic::DATE_FORMAT_TYPE.getIndex();
        char const* pattern = (type >= 0 && type < 10) ? kPatterns[type] : nullptr;
        auto s = str::formatJavaDate(pattern ? std::string(pattern) : config::Generic::REAL_TIME_FORMAT.getValue(), tm, ms);
        addLine(s ? *s : std::string("Date formatting failed - Invalid date format string?"));
        break;
    }

    case InfoLine::TIME_WORLD: {
        long long const current = level.getTime();
        long long const total   = totalGameTime(level);
        addLine(str::sprintf("World time: %5lld - total: %lld", current, total));
        break;
    }

    case InfoLine::TIME_WORLD_FORMATTED: {
        long long const timeDay  = level.getTime();
        long long const day      = timeDay / 24000;
        // 1 tick = 3.6 seconds in MC (0.2777... seconds IRL)
        int const       dayTicks = static_cast<int>(timeDay % 24000);
        int const       hour     = ((dayTicks / 1000) + 6) % 24;
        int const       min      = static_cast<int>(dayTicks / 16.666666) % 60;
        int const       sec      = static_cast<int>(dayTicks / 0.277777) % 60;

        std::string s = config::Generic::MC_TIME_FORMAT.getValue();
        auto replace  = [&](std::string const& from, std::string const& to) {
            for (std::size_t p = s.find(from); p != std::string::npos; p = s.find(from, p + to.size())) s.replace(p, from.size(), to);
        };
        replace("{DAY}", std::to_string(day));
        replace("{DAY_1}", std::to_string(day + 1));
        replace("{HOUR}", str::sprintf("%02d", hour));
        replace("{MIN}", str::sprintf("%02d", min));
        replace("{SEC}", str::sprintf("%02d", sec));
        // MiniHUD 1.21 placeholders
        replace("{MINIRL}", str::sprintf("%02d", (dayTicks / 1200) % 20));
        replace("{SECIRL}", str::sprintf("%02d", (dayTicks / 20) % 60));
        replace("{MOON}", tr("minihud.info_line.time_world_formatted.moon_" + std::to_string(static_cast<int>(day % 8))));
        addLine(s);
        break;
    }

    case InfoLine::TIME_DAY_MODULO: {
        int const mod = std::max(1, config::Generic::TIME_DAY_DIVISOR.getIntegerValue());
        addLine(str::sprintf("Day time %% %d: %5lld", mod, static_cast<long long>(level.getTime() % mod)));
        break;
    }

    case InfoLine::TIME_TOTAL_MODULO: {
        int const mod = std::max(1, config::Generic::TIME_TOTAL_DIVISOR.getIntegerValue());
        addLine(str::sprintf("Total time %% %d: %5lld", mod, totalGameTime(level) % mod));
        break;
    }

    case InfoLine::SERVER_TPS: {
        double mspt = 0;
        bool   valid = false;
        if (auto snap = data::ServerSampler::get(); snap.valid) {
            valid = true;
            mspt  = snap.mspt;
        } else if (auto stats = data::ClientStats::get(); stats.remoteTickMs > 0) {
            valid = true;
            mspt  = stats.remoteTickMs;
        }
        if (valid) {
            double const tps     = mspt <= 50.0 ? 20.0 : 1000.0 / mspt;
            std::string  preTps  = tr(tps >= 20.0 ? "minihud.info_line.tps.color.tps20" : "minihud.info_line.tps.color.tps_not20");
            char const*  msptKey = mspt <= 40   ? "minihud.info_line.tps.color.mspt_below40"
                                 : mspt <= 45 ? "minihud.info_line.tps.color.mspt_below45"
                                 : mspt <= 50 ? "minihud.info_line.tps.color.mspt_below50"
                                              : "minihud.info_line.tps.color.mspt_over50";
            addLine(tr("minihud.info_line.tps.data_real", {preTps, str::sprintf("%.1f", tps), tr(msptKey), str::sprintf("%.1f", mspt)}));
        }
        break;
    }

    case InfoLine::MOB_CAPS: {
        auto snap = data::ServerSampler::get();
        if (!snap.valid) {
            if (ll::service::getServerInstance() || net::ServerLink::available()) addLine(tr("minihud.info_line.mobcap.no_data"));
            break;
        }
        // Bedrock has no global per-category mob caps like Java (it uses
        // density checks around each player), so only the counts are shown.
        auto cap = [&](char const* name, int category) {
            return tr(std::string("minihud.info_line.mobcap.cap.") + name + ".nonfull", {std::to_string(snap.mobCounts[category]), "-"});
        };
        addLine(tr(
            "minihud.info_line.mobcap.data",
            {cap("monster", data::ServerSampler::MONSTER),
             cap("creature", data::ServerSampler::CREATURE),
             cap("water", data::ServerSampler::WATER),
             cap("ambient", data::ServerSampler::AMBIENT)}
        ));
        break;
    }

    case InfoLine::PING: {
        // The ping is useless in single player
        if (!ll::service::getServerInstance()) {
            auto stats = data::ClientStats::get();
            if (stats.pingMs >= 0) addLine("Ping: " + std::to_string(std::lround(stats.pingMs)) + " ms");
        }
        break;
    }

    case InfoLine::COORDINATES:
    case InfoLine::COORDINATES_SCALED:
    case InfoLine::DIMENSION: {
        // Don't add the same line multiple times
        if (added({InfoLine::COORDINATES, InfoLine::COORDINATES_SCALED, InfoLine::DIMENSION})) return;
        std::string pre;
        std::string s;
        auto        coords = [&](double cx, double cy, double cz) {
            if (config::Generic::COORDINATE_FORMAT_CUSTOMIZED.getBooleanValue()) {
                auto f = str::formatDoubles(config::Generic::COORDINATE_FORMAT_STRING.getValue(), {cx, cy, cz});
                // Uh oh, someone done goofed their format string... :P
                return f ? *f : std::string("broken coordinate format string!");
            }
            return str::sprintf("x: %.1f y: %.1f z: %.1f", cx, cy, cz);
        };
        if (minihud::isEnabled(InfoLine::COORDINATES)) {
            s += coords(x, y, z);
            pre = " / ";
        }
        // MiniHUD 1.21: the matching Nether / Overworld position
        int const dimId = static_cast<int>(player.getDimensionId());
        if (minihud::isEnabled(InfoLine::COORDINATES_SCALED) && (dimId == 0 || dimId == 1)) {
            bool const   nether = dimId == 1;
            double const scale  = nether ? 8.0 : 1.0 / 8.0;
            s += pre + tr(nether ? "minihud.info_line.coordinates_scaled.overworld" : "minihud.info_line.coordinates_scaled.nether");
            s += coords(x * scale, y, z * scale);
            pre = " / ";
        }
        if (minihud::isEnabled(InfoLine::DIMENSION)) {
            s += pre + "DimType ID: " + std::to_string(static_cast<int>(player.getDimensionId()));
        }
        addLine(s);
        markAdded({InfoLine::COORDINATES, InfoLine::COORDINATES_SCALED, InfoLine::DIMENSION});
        break;
    }

    case InfoLine::BLOCK_POS:
    case InfoLine::CHUNK_POS:
    case InfoLine::REGION_FILE: {
        if (added({InfoLine::BLOCK_POS, InfoLine::CHUNK_POS, InfoLine::REGION_FILE})) return;
        std::string pre;
        std::string s;
        if (minihud::isEnabled(InfoLine::BLOCK_POS)) {
            auto f = str::formatInts(config::Generic::BLOCK_POS_FORMAT.getValue(), {pos.x, pos.y, pos.z});
            s += f ? *f : tr("minihud.info_line.block_pos.exception");
            pre = " / ";
        }
        if (minihud::isEnabled(InfoLine::CHUNK_POS)) {
            s += pre + str::sprintf("Sub-Chunk: %d, %d, %d", pos.x >> 4, pos.y >> 4, pos.z >> 4);
            pre = " / ";
        }
        if (minihud::isEnabled(InfoLine::REGION_FILE)) {
            s += pre + str::sprintf("Region: r.%d.%d", pos.x >> 9, pos.z >> 9);
        }
        addLine(s);
        markAdded({InfoLine::BLOCK_POS, InfoLine::CHUNK_POS, InfoLine::REGION_FILE});
        break;
    }

    case InfoLine::BLOCK_IN_CHUNK:
        addLine(str::sprintf(
            "Block: %d, %d, %d within Sub-Chunk: %d, %d, %d",
            pos.x & 0xF,
            pos.y & 0xF,
            pos.z & 0xF,
            pos.x >> 4,
            pos.y >> 4,
            pos.z >> 4
        ));
        break;

    case InfoLine::BLOCK_BREAK_SPEED: addLine(str::sprintf("BBS: %.2f", data.getBlockBreakingSpeed())); break;

    case InfoLine::DISTANCE: {
        DVec3 const  ref  = data.getDistanceReferencePoint();
        double const dist = std::sqrt(ref.distSq(x, y, z));
        addLine(str::sprintf(
            "Distance: %.2f (x: %.2f y: %.2f z: %.2f) [to x: %.2f y: %.2f z: %.2f]",
            dist,
            x - ref.x,
            y - ref.y,
            z - ref.z,
            ref.x,
            ref.y,
            ref.z
        ));
        break;
    }

    case InfoLine::PLAYER_FACING: {
        Direction const facing = horizontalFromYaw(player.getRotation().y);
        char const*     s      = "Invalid";
        switch (facing) {
        case Direction::NORTH: s = "Negative Z"; break;
        case Direction::SOUTH: s = "Positive Z"; break;
        case Direction::WEST: s = "Negative X"; break;
        case Direction::EAST: s = "Positive X"; break;
        default: break;
        }
        addLine("Facing: " + directionNameLower(facing) + " (" + s + ")");
        break;
    }

    case InfoLine::LIGHT_LEVEL: {
        // Prevent a crash when outside of world
        if (isInsideWorld(dim, pos) && bs.getChunkAt(pos)) {
            BrightnessPair const br    = bs.getBrightnessPair(pos);
            int const            sky   = br.sky->mValue;
            int const            block = br.block->mValue;
            addLine(str::sprintf("Light: %d (block: %d, sky: %d)", std::max(sky, block), block, sky));
        }
        break;
    }

    case InfoLine::PLAYER_YAW_ROTATION:
    case InfoLine::PLAYER_PITCH_ROTATION:
    case InfoLine::SPEED: {
        if (added({InfoLine::PLAYER_YAW_ROTATION, InfoLine::PLAYER_PITCH_ROTATION, InfoLine::SPEED})) return;
        std::string pre;
        std::string s;
        Vec2 const  rot = player.getRotation();
        if (minihud::isEnabled(InfoLine::PLAYER_YAW_ROTATION)) {
            s += str::sprintf("yaw: %.1f", wrapDegrees(rot.y));
            pre = " / ";
        }
        if (minihud::isEnabled(InfoLine::PLAYER_PITCH_ROTATION)) {
            s += pre + str::sprintf("pitch: %.1f", wrapDegrees(rot.x));
            pre = " / ";
        }
        if (minihud::isEnabled(InfoLine::SPEED)) {
            DVec3 const  d    = data.currentTickPos() - data.lastTickPos();
            double const dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            s += pre + "speed: " + speedText(dist * 20);
        }
        addLine(s);
        markAdded({InfoLine::PLAYER_YAW_ROTATION, InfoLine::PLAYER_PITCH_ROTATION, InfoLine::SPEED});
        break;
    }

    case InfoLine::SPEED_AXIS: {
        DVec3 const d = data.currentTickPos() - data.lastTickPos();
        auto const [unit, f] = speedUnit();
        addLine(str::sprintf("speed: x: %.3f y: %.3f z: %.3f ", d.x * 20 * f, d.y * 20 * f, d.z * 20 * f) + unit);
        break;
    }

    case InfoLine::CHUNK_SECTIONS: {
        addLine(str::sprintf("C: %llu", static_cast<unsigned long long>(data::ClientStats::get().renderedChunks)));
        break;
    }

    case InfoLine::CHUNK_SECTIONS_FULL: {
        auto const stats = data::ClientStats::get();
        addLine(str::sprintf(
            "C: %llu/%llu D: %d",
            static_cast<unsigned long long>(stats.renderedChunks),
            static_cast<unsigned long long>(stats.terrainQueued),
            static_cast<int>(stats.renderDistance / 16.f)
        ));
        break;
    }

    case InfoLine::CHUNK_UPDATES: addLine(str::sprintf("Chunk updates: %d", data::ClientStats::get().chunkUpdates)); break;

    case InfoLine::LOADED_CHUNKS_COUNT: {
        std::size_t total = 0, alive = 0;
        if (auto* cs = dim.mChunkSource.get()) {
            auto const& storage = cs->getStorage();
            total               = storage.size();
            for (auto const& [cp, weak] : storage) {
                if (!weak.expired()) ++alive;
            }
        }
        std::string const client = str::sprintf("MultiplayerChunkCache: %zu, %zu", total, alive);
        auto              snap   = data::ServerSampler::get();
        if (snap.valid) {
            addLine(str::sprintf("Server: ServerChunkCache: %zu - Client: %s", snap.loadedChunks, client.c_str()));
        } else {
            addLine(client);
        }
        break;
    }

    case InfoLine::PARTICLE_COUNT: {
        unsigned long long particles = 0;
        if (auto* lr = ci->getLevelRenderer()) {
            if (auto* pse = lr->mParticleSystemEngine->get()) particles = static_cast<unsigned long long>(pse->mTotalParticleCount);
        }
        addLine(str::sprintf("P: %llu", particles));
        break;
    }

    case InfoLine::DIFFICULTY: {
        // Bedrock exposes the clamped regional difficulty multiplier of the
        // server level; the client does not know it.
        auto snap = data::ServerSampler::get();
        if (snap.valid && bs.getChunkAt(pos)) {
            addLine(str::sprintf("Local Difficulty: %.2f (Day %lld)", snap.difficultyMultiplier, static_cast<long long>(level.getTime() / 24000)));
        }
        break;
    }

    case InfoLine::BIOME:
    case InfoLine::BIOME_REG_NAME: {
        // Prevent a crash when outside of world
        if (isInsideWorld(dim, pos) && bs.getChunkAt(pos)) {
            std::string const name = bs.getBiome(pos).mHash->getString();
            if (type == InfoLine::BIOME) addLine("Biome: " + prettyName(name));
            else addLine("Biome reg name: " + withNamespace(name));
        }
        break;
    }

    case InfoLine::ENTITIES: {
        auto const stats = data::ClientStats::get();
        addLine(str::sprintf("E: %llu/%zu", static_cast<unsigned long long>(stats.actorRenderQueue), level.getRuntimeActorList().size()));
        break;
    }

    case InfoLine::BLOCK_ENTITIES: {
        std::size_t loaded = 0, ticking = 0;
        if (auto* cs = dim.mChunkSource.get()) {
            for (auto const& [cp, weak] : cs->getStorage()) {
                auto chunk = weak.lock();
                if (!chunk) continue;
                loaded  += chunk->mBlockEntities->mMap->size();
                ticking += chunk->mBlockEntities->mVanillaTickBlockActorComponents->size();
            }
        }
        addLine(str::sprintf("Client world TE - L: %zu, T: %zu", loaded, ticking));
        break;
    }

    case InfoLine::ENTITIES_CLIENT_WORLD: {
        std::size_t const countClient = level.getRuntimeActorList().size();
        auto              snap        = data::ServerSampler::get();
        if (snap.valid) {
            addLine(str::sprintf("Entities - Client: %zu, Server: %zu", countClient, snap.entityCount));
        } else {
            addLine(str::sprintf("Entities - Client: %zu", countClient));
        }
        break;
    }

    case InfoLine::SLIME_CHUNK: {
        // Bedrock slime chunks do not depend on the world seed, so the
        // "seed not known" case of MiniHUD can't happen.
        if (player.getDimensionId() != 0) return;
        addLine(tr(canSlimeSpawnAt(pos.x, pos.z) ? "minihud.info_line.slime_chunk.yes" : "minihud.info_line.slime_chunk.no"));
        break;
    }

    case InfoLine::LOOKING_AT_ENTITY: {
        if (hit.mType == HitResultType::Entity) {
            if (Actor* target = hit.getEntity()) {
                std::string name = target->getNameTag();
                if (name.empty()) name = prettyName(target->getTypeName());
                int const maxHp = target->getMaxHealth();
                if (maxHp > 0) {
                    addLine(str::sprintf("Entity: %s - HP: %.1f / %.1f", name.c_str(), static_cast<double>(target->getHealth()), static_cast<double>(maxHp)));
                } else {
                    addLine("Entity: " + name);
                }
            }
        }
        break;
    }

    case InfoLine::ENTITY_REG_NAME: {
        if (hit.mType == HitResultType::Entity) {
            if (Actor* target = hit.getEntity()) addLine("Entity reg name: " + withNamespace(target->getTypeName()));
        }
        break;
    }

    case InfoLine::LOOKING_AT_BLOCK:
    case InfoLine::LOOKING_AT_BLOCK_CHUNK: {
        if (added({InfoLine::LOOKING_AT_BLOCK, InfoLine::LOOKING_AT_BLOCK_CHUNK})) return;
        if (hit.mType == HitResultType::Tile) {
            BlockPos const& lp = hit.mBlock;
            std::string     pre;
            std::string     s;
            if (minihud::isEnabled(InfoLine::LOOKING_AT_BLOCK)) {
                s += str::sprintf("Looking at block: %d, %d, %d", lp.x, lp.y, lp.z);
                pre = " // ";
            }
            if (minihud::isEnabled(InfoLine::LOOKING_AT_BLOCK_CHUNK)) {
                s += pre
                   + str::sprintf(
                         "Block: %d, %d, %d in Sub-Chunk: %d, %d, %d",
                         lp.x & 0xF,
                         lp.y & 0xF,
                         lp.z & 0xF,
                         lp.x >> 4,
                         lp.y >> 4,
                         lp.z >> 4
                   );
            }
            addLine(s);
            markAdded({InfoLine::LOOKING_AT_BLOCK, InfoLine::LOOKING_AT_BLOCK_CHUNK});
        }
        break;
    }

    case InfoLine::BLOCK_PROPS: addBlockProperties(); break;

    // ------------------------------------------------ MiniHUD 1.21 lines

    case InfoLine::PLAYER_EXPERIENCE: {
        auto const lvl  = attribute(player, Player::LEVEL());
        auto const prog = attribute(player, Player::EXPERIENCE());
        if (lvl && prog) {
            int const    level    = static_cast<int>(lvl->current);
            double const progress = prog->current;
            int const    total    = totalXpAtLevel(level) + static_cast<int>(progress * xpForLevel(level));
            addLine(tr("minihud.info_line.player_experience", {std::to_string(level), str::sprintf("%.2f", progress * 100), std::to_string(total)}));
        }
        break;
    }

    case InfoLine::SNEAKING:
    case InfoLine::SPRINTING: {
        if (added({InfoLine::SNEAKING, InfoLine::SPRINTING})) return;
        std::string str;
        std::string pre;
        if (minihud::isEnabled(InfoLine::SPRINTING) && player.isSprinting()) {
            str += tr("minihud.info_line.sprinting");
            pre = " / ";
        }
        if (minihud::isEnabled(InfoLine::SNEAKING) && player.isSneaking()) str += pre + tr("minihud.info_line.sneaking");
        addLine(str);
        markAdded({InfoLine::SNEAKING, InfoLine::SPRINTING});
        break;
    }

    case InfoLine::SPEED_HV: {
        DVec3 const d = data.currentTickPos() - data.lastTickPos();
        addLine(tr("minihud.info_line.speed_hv", {speedText(std::sqrt(d.x * d.x + d.z * d.z) * 20), speedText(d.y * 20)}));
        break;
    }

    case InfoLine::SCULK_WARNING_LEVEL: {
        auto const snap = data::ServerTargetData::get();
        if (!snap.valid || snap.sculkWarningLevel < 0) break;
        int const  w     = snap.sculkWarningLevel;
        char const color = w == 0 ? 'a' : w == 1 ? 'e' : w == 2 ? '6' : (w == 3 || w == 4) ? 'c' : 'r';
        addLine(tr("minihud.info_line.sculk_warning_level", {str::sprintf("§%c%d§r", color, w)}));
        break;
    }

    case InfoLine::WEATHER: {
        // The client knows the weather of its dimension; the time left is
        // only known by the (integrated) server.
        bool const inOw = player.getDimensionId() != 0;
        Weather const* weather = dim.mWeather.get();
        if (!weather) break;
        bool const thunder = weather->mTargetLightningLevel > 0.f;
        bool const rain    = weather->mTargetRainLevel > 0.f;
        std::string const type = thunder && rain ? "thundering" : rain ? "raining" : "clear";
        auto const        snap = data::ServerTargetData::get();
        int const time = !snap.valid ? -1 : thunder && rain ? snap.lightningTime : rain ? snap.rainTime : std::min(snap.rainTime, snap.lightningTime);
        std::string rest;
        if (time >= 1) rest = ", " + formatDuration(time * 50LL) + " " + tr("minihud.info_line.remaining");
        addLine(tr(inOw ? "minihud.info_line.weather.in_overworld" : "minihud.info_line.weather", {tr("minihud.info_line.weather." + type), rest}));
        break;
    }

    case InfoLine::BEE_COUNT:
    case InfoLine::COMPARATOR_OUTPUT:
    case InfoLine::FURNACE_XP: {
        if (hit.mType != HitResultType::Tile) break;
        auto const snap = data::ServerTargetData::get();
        if (!snap.valid || !snap.blockPos || *snap.blockPos != BPos{hit.mBlock.x, hit.mBlock.y, hit.mBlock.z}) break;
        if (type == InfoLine::BEE_COUNT && snap.beeCount >= 0) addLine(tr("minihud.info_line.bee_count", {std::to_string(snap.beeCount)}));
        if (type == InfoLine::COMPARATOR_OUTPUT && snap.comparatorOutput >= 0)
            addLine(tr("minihud.info_line.comparator_output_signal", {std::to_string(snap.comparatorOutput)}));
        if (type == InfoLine::FURNACE_XP && snap.furnaceXp >= 0) addLine(tr("minihud.info_line.furnace_xp", {std::to_string(snap.furnaceXp)}));
        break;
    }

    case InfoLine::HONEY_LEVEL: {
        if (hit.mType != HitResultType::Tile) break;
        if (auto honey = blockStateInt(bs.getBlock(hit.mBlock), "honey_level")) addLine(tr("minihud.info_line.honey_level", {std::to_string(*honey)}));
        break;
    }

    case InfoLine::LOOKING_AT_EFFECTS:
    case InfoLine::LOOKING_AT_PLAYER_EXP:
    case InfoLine::ZOMBIE_CONVERSION:
    case InfoLine::ENTITY_HOME_POS:
    case InfoLine::DOLPHIN_TREASURE:
    case InfoLine::ENTITY_COPPER_AGING:
    case InfoLine::PANDA_GENE: {
        if (hit.mType != HitResultType::Entity) break;
        Actor* target = hit.getEntity();
        if (!target) break;
        // Mob effects, the experience of other players, cure timers, home
        // positions and genes are server side data on Bedrock.
        auto const snap = data::ServerTargetData::get();
        if (!snap.valid || snap.entityId != target->getOrCreateUniqueID().rawID) break;
        if (type == InfoLine::ZOMBIE_CONVERSION && snap.conversionTicks > 0) {
            addLine(tr("minihud.info_line.zombie_conversion", {prettyName(target->getTypeName()), formatDuration((snap.conversionTicks / 20) * 1000LL)}));
        } else if (type == InfoLine::ENTITY_HOME_POS && snap.homePos) {
            BPos const& h = *snap.homePos;
            addLine(tr("minihud.info_line.home_pos", {str::sprintf("%d, %d, %d", h.x, h.y, h.z), std::to_string(snap.homeRadius)}));
        } else if (type == InfoLine::PANDA_GENE && snap.pandaMain >= 0 && target->getTypeName() == "minecraft:panda") {
            auto const [mainGene, mainRecessive]     = pandaGene(snap.pandaMain);
            auto const [hiddenGene, hiddenRecessive] = pandaGene(snap.pandaHidden);
            auto       dom = [](bool recessive) { return tr(recessive ? "minihud.info_line.panda_gene.recessive_gene" : "minihud.info_line.panda_gene.dominant_gene"); };
            addLine(tr("minihud.info_line.panda_gene.main_gene", {tr(std::string("minihud.info_line.panda_gene.gene.") + mainGene), dom(mainRecessive)}));
            addLine(tr("minihud.info_line.panda_gene.hidden_gene", {tr(std::string("minihud.info_line.panda_gene.gene.") + hiddenGene), dom(hiddenRecessive)}));
        } else if (type == InfoLine::LOOKING_AT_EFFECTS) {
            for (auto const& e : snap.effects) {
                std::string const amp  = e.amplifier > 0 ? tr("minihud.info_line.looking_at_effects.amplifier", {std::to_string(e.amplifier + 1)}) : "";
                std::string const time = e.duration < 0 ? tr("minihud.info_line.looking_at_effects.infinite") : formatDuration((e.duration / 20) * 1000LL);
                addLine(tr("minihud.info_line.looking_at_effects", {prettyName(e.name), amp, time, tr("minihud.info_line.remaining")}));
            }
        } else if (type == InfoLine::ENTITY_COPPER_AGING && !snap.copperLevel.empty()) {
            // Bedrock: the "minecraft:oxidation_level" property, advanced by
            // the golem's minecraft:timer (25200..27600 s); waxed golems stop.
            std::string const level = snap.copperLevel;
            if (snap.copperWaxed == 1) {
                addLine(tr("minihud.info_line.entity_copper_aging.waxed", {level}));
            } else if (snap.timerRemaining > 0 && level != "oxidized") {
                std::string const left = copperCountdown(snap.timerRemaining);
                addLine(left.empty() ? tr("minihud.info_line.entity_copper_aging.not_aging", {level})
                                     : tr("minihud.info_line.entity_copper_aging.aging", {level, left}));
            } else {
                addLine(tr("minihud.info_line.entity_copper_aging.not_aging", {level}));
            }
        } else if (type == InfoLine::DOLPHIN_TREASURE && target->getTypeName() == "minecraft:dolphin" && snap.dryingTicks) {
            // Bedrock: the dolphin's drying_out_timer (120 s on land). The
            // treasure the dolphin leads to is internal to its goal.
            int const t = *snap.dryingTicks;
            if (!snap.driedOut && t > 0) {
                addLine(tr("minihud.info_line.dolphin_treasure.drying_no_treasure", {formatDuration(t * 50LL)}));
            } else {
                addLine(tr("minihud.info_line.dolphin_treasure.dying_no_treasure", {formatDuration(std::abs(t) * 50LL)}));
            }
        } else if (type == InfoLine::LOOKING_AT_PLAYER_EXP && snap.targetXpLevel >= 0) {
            int const total = totalXpAtLevel(snap.targetXpLevel) + static_cast<int>(snap.targetXpProgress * xpForLevel(snap.targetXpLevel));
            addLine(tr(
                "minihud.info_line.looking_at_player_exp",
                {std::to_string(snap.targetXpLevel), str::sprintf("%.2f", snap.targetXpProgress * 100.0), std::to_string(total)}
            ));
        }
        break;
    }

    case InfoLine::HORSE_SPEED:
    case InfoLine::HORSE_JUMP:
    case InfoLine::HORSE_MAX_HEALTH: {
        // The looked-at horse, or the one being ridden
        Actor* horse = hit.mType == HitResultType::Entity ? hit.getEntity() : nullptr;
        if (!horse || !isHorseLike(horse->getTypeName())) horse = player.getVehicle();
        if (!horse || !isHorseLike(horse->getTypeName())) break;
        std::string const name = prettyName(horse->getTypeName());
        if (type == InfoLine::HORSE_SPEED) {
            // getAttributeBaseValue(): without the effect / modifier changes
            if (auto v = attribute(*horse, SharedAttributes::MOVEMENT_SPEED()); v && v->base > 0) {
                addLine(tr("minihud.info_line.horse_speed", {name, str::sprintf("%.3f", v->base * 43.171815466666658 - 0.000000339999999)}));
            }
        } else if (type == InfoLine::HORSE_JUMP) {
            if (auto v = attribute(*horse, SharedAttributes::JUMP_STRENGTH()); v && v->base > 0) {
                double const j        = v->base;
                double const velocity = -0.09333 * j * j + 1.05367 * j + 0.01177;
                addLine(tr("minihud.info_line.horse_jump", {name, str::sprintf("%.3f", velocity * velocity / (2.0 * 0.08))}));
            }
        } else if (auto v = attribute(*horse, SharedAttributes::HEALTH())) {
            addLine(tr("minihud.info_line.horse_max_health", {name, str::sprintf("%.0f", static_cast<double>(v->max))}));
        }
        break;
    }

    case InfoLine::ENTITY_VARIANT: {
        // Bedrock mobs carry their variant as the "variant" / "mark_variant"
        // actor properties instead of Java's registry variants.
        if (hit.mType != HitResultType::Entity) break;
        if (Actor* target = hit.getEntity()) {
            addLine(tr(
                "minihud.info_line.entity_variant.bedrock",
                {prettyName(target->getTypeName()), std::to_string(target->getVariant()), std::to_string(target->getMarkVariant())}
            ));
        }
        break;
    }

    case InfoLine::GOAT_TYPE: {
        // goat.json: "goat_default" is variant 0, "goat_screamer" variant 1.
        // The variant is synced actor data, so no server mod is needed.
        if (hit.mType != HitResultType::Entity) break;
        if (Actor* target = hit.getEntity(); target && target->getTypeName() == "minecraft:goat") {
            addLine(tr(target->getVariant() == 1 ? "minihud.info_line.goat_type.screaming" : "minihud.info_line.goat_type.normal"));
        }
        break;
    }

    case InfoLine::COUNT: break;
    }
}

void InfoLines::addBlockProperties() {
    auto ci = ll::service::getClientInstance();
    if (!ci || !ci->getLocalPlayer()) return;
    HitResult const& hit = ci->getLatestHitResult();
    if (hit.mType != HitResultType::Tile) return;

    Block const& block = ci->getLocalPlayer()->getDimensionBlockSource().getBlock(hit.mBlock);
    addLine(withNamespace(block.getTypeName()));

    // malilib BlockUtils.getFormattedBlockStateProperties()
    auto const& root = *block.mSerializationId;
    if (!root.contains("states")) return;
    auto const& states = root.at("states");
    if (!states.is_object()) return;
    std::string const sep = ": ";
    for (auto const& [name, v] : states.items()) {
        std::string value;
        char const* key;
        if (v.is_boolean()) {
            bool const b = v.get<ByteTag>().data != 0;
            value        = b ? "true" : "false";
            key          = b ? "malilib.label.block_state_properties.boolean.true" : "malilib.label.block_state_properties.boolean.false";
        } else if (v.is_string()) {
            value = static_cast<std::string const&>(v.get<StringTag>());
            key   = (name.find("direction") != std::string::npos || name.find("facing") != std::string::npos)
                      ? "malilib.label.block_state_properties.direction"
                      : "malilib.label.block_state_properties.enum";
        } else if (v.is_number_integer()) {
            value = v.toSnbt(SnbtFormat::Minimize);
            key   = "malilib.label.block_state_properties.integer";
        } else {
            value = v.toSnbt(SnbtFormat::Minimize);
            key   = "malilib.label.block_state_properties.generic";
        }
        addLine(tr(key, {name, sep, value}));
    }
}

} // namespace minihud::hud
