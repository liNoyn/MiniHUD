// SPDX-License-Identifier: LGPL-3.0-only
// The network (JSON) form of the server data (common/ServerData.h).
#include "common/ServerData.h"

#include <algorithm>

namespace minihud::common {

using nlohmann::json;

namespace {

json pos(BPos const& p) { return json::array({p.x, p.y, p.z}); }

std::optional<BPos> posOpt(json const& j, char const* key) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_array() || it->size() != 3) return std::nullopt;
    return BPos{(*it)[0].get<int>(), (*it)[1].get<int>(), (*it)[2].get<int>()};
}

json box(StructureBox const& b) { return json::array({b.minX, b.minY, b.minZ, b.maxX, b.maxY, b.maxZ}); }

StructureBox boxFrom(json const& j) {
    if (!j.is_array() || j.size() != 6) return {};
    return {j[0].get<int>(), j[1].get<int>(), j[2].get<int>(), j[3].get<int>(), j[4].get<int>(), j[5].get<int>()};
}

template <class T>
T get(json const& j, char const* key, T def) {
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return def;
    try {
        return it->get<T>();
    } catch (...) {
        return def;
    }
}

} // namespace

json toJson(StatsSnapshot const& s) {
    return {
        {"mspt",     s.mspt                },
        {"mobs",     s.mobCounts           },
        {"entities", s.entityCount         },
        {"chunks",   s.loadedChunks        },
        {"diff",     s.difficultyMultiplier},
        {"time",     s.time                },
        {"tick",     s.tick                },
    };
}

StatsSnapshot statsFromJson(json const& j) {
    StatsSnapshot s;
    if (!j.is_object()) return s;
    s.mspt = get(j, "mspt", 0.0);
    s.tps  = s.mspt <= 50.0 ? 20.0 : 1000.0 / s.mspt;
    if (auto it = j.find("mobs"); it != j.end() && it->is_array()) {
        for (std::size_t i = 0; i < s.mobCounts.size() && i < it->size(); ++i) s.mobCounts[i] = (*it)[i].get<int>();
    }
    s.entityCount          = get<std::size_t>(j, "entities", 0);
    s.loadedChunks         = get<std::size_t>(j, "chunks", 0);
    s.difficultyMultiplier = get(j, "diff", 0.f);
    s.time                 = get<std::int64_t>(j, "time", 0);
    s.tick                 = get<std::int64_t>(j, "tick", 0);
    s.valid                = true;
    return s;
}

json toJson(TargetSnapshot const& s) {
    json j = {
        {"entity",     s.entityId         },
        {"comparator", s.comparatorOutput },
        {"furnaceXp",  s.furnaceXp        },
        {"bees",       s.beeCount         },
        {"conversion", s.conversionTicks  },
        {"homeRadius", s.homeRadius       },
        {"pandaMain",  s.pandaMain        },
        {"pandaHidden", s.pandaHidden     },
        {"copper",     s.copperLevel      },
        {"waxed",      s.copperWaxed      },
        {"timer",      s.timerRemaining   },
        {"driedOut",   s.driedOut         },
        {"xpLevel",    s.targetXpLevel    },
        {"xpProgress", s.targetXpProgress },
        {"sculk",      s.sculkWarningLevel},
        {"rain",       s.rainTime         },
        {"lightning",  s.lightningTime    },
    };
    if (s.blockPos) j["block"] = pos(*s.blockPos);
    if (s.homePos) j["home"] = pos(*s.homePos);
    if (s.dryingTicks) j["drying"] = *s.dryingTicks;
    json effects = json::array();
    for (auto const& e : s.effects) effects.push_back({e.name, e.amplifier, e.duration});
    j["effects"] = std::move(effects);
    return j;
}

TargetSnapshot targetFromJson(json const& j) {
    TargetSnapshot s;
    if (!j.is_object()) return s;
    s.blockPos         = posOpt(j, "block");
    s.entityId         = get<std::int64_t>(j, "entity", 0);
    s.comparatorOutput = get(j, "comparator", -1);
    s.furnaceXp        = get(j, "furnaceXp", -1);
    s.beeCount         = get(j, "bees", -1);
    s.conversionTicks  = get(j, "conversion", -1);
    s.homePos          = posOpt(j, "home");
    s.homeRadius       = get(j, "homeRadius", -1);
    s.pandaMain        = get(j, "pandaMain", -1);
    s.pandaHidden      = get(j, "pandaHidden", -1);
    s.copperLevel      = get<std::string>(j, "copper", "");
    s.copperWaxed      = get(j, "waxed", -1);
    s.timerRemaining   = get<std::int64_t>(j, "timer", -1);
    if (j.contains("drying")) s.dryingTicks = get(j, "drying", 0);
    s.driedOut          = get(j, "driedOut", false);
    s.targetXpLevel     = get(j, "xpLevel", -1);
    s.targetXpProgress  = get(j, "xpProgress", 0.f);
    s.sculkWarningLevel = get(j, "sculk", -1);
    s.rainTime          = get(j, "rain", -1);
    s.lightningTime     = get(j, "lightning", -1);
    if (auto it = j.find("effects"); it != j.end() && it->is_array()) {
        for (auto const& e : *it) {
            if (e.is_array() && e.size() == 3) s.effects.push_back({e[0].get<std::string>(), e[1].get<int>(), e[2].get<int>()});
        }
    }
    s.valid = true;
    return s;
}

json toJson(StructureSet const& s) {
    json list = json::array();
    for (auto const& r : s.structures) {
        json comps = json::array();
        for (auto const& c : r.components) comps.push_back(box(c));
        list.push_back({
            {"id",    r.id              },
            {"box",   box(r.box)        },
            {"parts", std::move(comps)  },
        });
    }
    json spawns = json::array();
    for (auto const& p : s.spawnAreas) spawns.push_back(pos(p));
    return {
        {"structures", std::move(list)  },
        {"hsa",        std::move(spawns)},
    };
}

StructureSet structuresFromJson(json const& j) {
    StructureSet s;
    if (!j.is_object()) return s;
    if (auto it = j.find("structures"); it != j.end() && it->is_array()) {
        for (auto const& e : *it) {
            if (!e.is_object()) continue;
            StructureRecord r{get<std::string>(e, "id", ""), boxFrom(e.value("box", json())), {}};
            if (auto parts = e.find("parts"); parts != e.end() && parts->is_array()) {
                for (auto const& p : *parts) r.components.push_back(boxFrom(p));
            }
            s.structures.push_back(std::move(r));
        }
    }
    if (auto it = j.find("hsa"); it != j.end() && it->is_array()) {
        for (auto const& p : *it) {
            if (p.is_array() && p.size() == 3) s.spawnAreas.push_back({p[0].get<int>(), p[1].get<int>(), p[2].get<int>()});
        }
    }
    return s;
}

json toJson(std::vector<VillagerRecord> const& list) {
    json out = json::array();
    for (auto const& v : list) {
        json books = json::array();
        for (auto const& b : v.books) books.push_back({b.enchant, b.level, b.maxLevel, b.treasure, b.name, b.emeralds});
        json e = {
            {"id",         v.uniqueId                            },
            {"pos",        json::array({v.pos.x, v.pos.y, v.pos.z})},
            {"books",      std::move(books)                      },
            {"conversion", v.conversionTicks                     },
        };
        if (v.jobSite) e["job"] = pos(*v.jobSite);
        out.push_back(std::move(e));
    }
    return out;
}

std::vector<VillagerRecord> villagersFromJson(json const& j) {
    std::vector<VillagerRecord> out;
    if (!j.is_array()) return out;
    for (auto const& e : j) {
        if (!e.is_object()) continue;
        VillagerRecord v{get<std::int64_t>(e, "id", 0), {}, {}, get(e, "conversion", -1), posOpt(e, "job")};
        if (auto p = e.find("pos"); p != e.end() && p->is_array() && p->size() == 3) v.pos = {(*p)[0].get<double>(), (*p)[1].get<double>(), (*p)[2].get<double>()};
        if (auto books = e.find("books"); books != e.end() && books->is_array()) {
            for (auto const& b : *books) {
                if (!b.is_array() || b.size() != 6) continue;
                v.books.push_back({b[0].get<int>(), b[1].get<int>(), b[2].get<int>(), b[3].get<bool>(), b[4].get<std::string>(), b[5].get<int>()});
            }
        }
        out.push_back(std::move(v));
    }
    return out;
}

json toJson(std::vector<VillageRecord> const& list) {
    json out = json::array();
    for (auto const& v : list) {
        json pois = json::array();
        for (auto const& p : v.pois) pois.push_back({static_cast<int>(p.kind), pos(p.pos), p.capacity, p.name, p.owners});
        out.push_back({
            {"id",       v.id                                                     },
            {"bounds",   json::array({v.minX, v.minY, v.minZ, v.maxX, v.maxY, v.maxZ})},
            {"dwellers", v.dwellers                                               },
            {"pois",     std::move(pois)                                          },
            {"raid",     v.raid                                                   },
        });
    }
    return out;
}

std::vector<VillageRecord> villagesFromJson(json const& j) {
    std::vector<VillageRecord> out;
    if (!j.is_array()) return out;
    for (auto const& e : j) {
        if (!e.is_object()) continue;
        VillageRecord v{};
        v.id = get<std::string>(e, "id", "");
        auto b = e.find("bounds");
        if (b == e.end() || !b->is_array() || b->size() != 6) continue;
        v.minX = (*b)[0].get<double>();
        v.minY = (*b)[1].get<double>();
        v.minZ = (*b)[2].get<double>();
        v.maxX = (*b)[3].get<double>();
        v.maxY = (*b)[4].get<double>();
        v.maxZ = (*b)[5].get<double>();
        if (auto d = e.find("dwellers"); d != e.end() && d->is_array()) {
            for (std::size_t i = 0; i < v.dwellers.size() && i < d->size(); ++i) v.dwellers[i] = (*d)[i].get<int>();
        }
        v.raid = get(e, "raid", false);
        if (auto pois = e.find("pois"); pois != e.end() && pois->is_array()) {
            for (auto const& p : *pois) {
                if (!p.is_array() || p.size() != 5) continue;
                auto const at = posOpt(json{{"p", p[1]}}, "p");
                if (!at) continue;
                PoiRecord r{static_cast<PoiKind>(std::clamp(p[0].get<int>(), 0, 2)), *at, p[2].get<int>(), p[3].get<std::string>(), {}};
                if (p[4].is_array()) {
                    for (auto const& o : p[4]) r.owners.push_back(o.get<std::int64_t>());
                }
                v.pois.push_back(std::move(r));
            }
        }
        out.push_back(std::move(v));
    }
    return out;
}

} // namespace minihud::common
