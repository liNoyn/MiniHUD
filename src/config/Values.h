// SPDX-License-Identifier: LGPL-3.0-only
// Option-list values (minihud.util.value.* and malilib ScreenLocation).
#pragma once

#include <vector>

#include "config/Options.h"

namespace minihud {

enum class BlockGridMode { ALL, NON_AIR, ADJACENT };
enum class LightLevelMarkerMode { NONE, SQUARE, CROSS };
enum class LightLevelNumberMode { NONE, BLOCK, SKY, BOTH };
// minihud.util.LightLevelRenderCondition (sakura-ryoko/minihud)
enum class LightLevelRenderCondition { ALWAYS, NEVER, SAFE, DIM, SPAWNABLE };
enum class ShapeRenderType { FULL_BLOCK, INNER_EDGE, OUTER_EDGE };
enum class BlockSnap { NONE, CENTER, CORNER };
enum class ScreenLocation { TOP_LEFT, TOP_CENTER, TOP_RIGHT, CENTER_LEFT, CENTER, CENTER_RIGHT, BOTTOM_LEFT, BOTTOM_CENTER, BOTTOM_RIGHT };
enum class UiStyle { ORE_UI, JAVA }; // port: the look of the MiniHUD screens

inline std::vector<config::OptionEntry> const& blockGridModeValues() {
    static std::vector<config::OptionEntry> v{
        {"all",      "minihud.name.block_grid_mode.all"     },
        {"non_air",  "minihud.name.block_grid_mode.non_air" },
        {"adjacent", "minihud.name.block_grid_mode.adjacent"},
    };
    return v;
}

inline std::vector<config::OptionEntry> const& lightLevelMarkerModeValues() {
    static std::vector<config::OptionEntry> v{
        {"none",   "minihud.name.light_level_marker_mode.none"  },
        {"square", "minihud.name.light_level_marker_mode.square"},
        {"cross",  "minihud.name.light_level_marker_mode.cross" },
    };
    return v;
}

inline std::vector<config::OptionEntry> const& lightLevelNumberModeValues() {
    static std::vector<config::OptionEntry> v{
        {"none",  "minihud.name.light_level_number_mode.none" },
        {"block", "minihud.name.light_level_number_mode.block"},
        {"sky",   "minihud.name.light_level_number_mode.sky"  },
        {"both",  "minihud.name.light_level_number_mode.both" },
    };
    return v;
}

inline std::vector<config::OptionEntry> const& lightLevelRenderConditionValues() {
    static std::vector<config::OptionEntry> v{
        {"always",    "minihud.label.light_level_render_condition.always"   },
        {"never",     "minihud.label.light_level_render_condition.never"    },
        {"safe",      "minihud.label.light_level_render_condition.safe"     },
        {"dim",       "minihud.label.light_level_render_condition.dim"      },
        {"spawnable", "minihud.label.light_level_render_condition.spawnable"},
    };
    return v;
}

// LightLevelRenderCondition.shouldRender(): b = the light level, d = the dim
// threshold, s = the safe threshold.
inline bool shouldRenderLightLevel(LightLevelRenderCondition c, int b, int d, int s) {
    switch (c) {
    case LightLevelRenderCondition::ALWAYS: return true;
    case LightLevelRenderCondition::SAFE: return b >= s && (d <= s || b > d);
    case LightLevelRenderCondition::DIM: return b <= d && d > s;
    case LightLevelRenderCondition::SPAWNABLE: return b < s;
    default: return false;
    }
}

inline std::vector<config::OptionEntry> const& shapeRenderTypeValues() {
    static std::vector<config::OptionEntry> v{
        {"full_block", "minihud.name.shape_render_type.full_block"},
        {"inner_edge", "minihud.name.shape_render_type.inner_edge"},
        {"outer_edge", "minihud.name.shape_render_type.outer_edge"},
    };
    return v;
}

inline std::vector<config::OptionEntry> const& blockSnapValues() {
    static std::vector<config::OptionEntry> v{
        {"none",   "minihud.name.block_snap.none"  },
        {"center", "minihud.name.block_snap.center"},
        {"corner", "minihud.name.block_snap.corner"},
    };
    return v;
}

inline std::vector<config::OptionEntry> const& screenLocationValues() {
    static std::vector<config::OptionEntry> v{
        {"top_left",      "minihud.name.screen_location.top_left"     },
        {"top_center",    "minihud.name.screen_location.top_center"   },
        {"top_right",     "minihud.name.screen_location.top_right"    },
        {"center_left",   "minihud.name.screen_location.center_left"  },
        {"center",        "minihud.name.screen_location.center"       },
        {"center_right",  "minihud.name.screen_location.center_right" },
        {"bottom_left",   "minihud.name.screen_location.bottom_left"  },
        {"bottom_center", "minihud.name.screen_location.bottom_center"},
        {"bottom_right",  "minihud.name.screen_location.bottom_right" },
    };
    return v;
}

inline std::vector<config::OptionEntry> const& uiStyleValues() {
    static std::vector<config::OptionEntry> v{
        {"ore_ui", "minihud.name.ui_style.ore_ui"},
        {"java",   "minihud.name.ui_style.java"  },
    };
    return v;
}

template <class E>
std::string optionName(std::vector<config::OptionEntry> const& values, E e) {
    return values[static_cast<std::size_t>(e)].name;
}

template <class E>
E optionFromName(std::vector<config::OptionEntry> const& values, std::string const& name, E fallback) {
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (values[i].name == name) return static_cast<E>(i);
    }
    return fallback;
}

} // namespace minihud
