// SPDX-License-Identifier: LGPL-3.0-only
#include "gui/ConfigTabs.h"

#include "config/Configs.h"
#include "config/Options.h"
#include "config/Toggles.h"

namespace minihud::gui {

namespace {

ConfigRow single(config::ConfigOption* o) { return {o, nullptr}; }

void addAll(std::vector<ConfigRow>& rows, std::vector<config::ConfigOption*> const& list) {
    for (auto* o : list) rows.push_back(single(o));
}

std::vector<ConfigRow> genericRows() {
    std::vector<ConfigRow> rows;
    for (auto const& cat : config::categories()) {
        if (cat.id == "Generic" || cat.id == "Internal") addAll(rows, cat.options);
    }
    return rows;
}

std::vector<ConfigRow> categoryRows(char const* id) {
    std::vector<ConfigRow> rows;
    for (auto const& cat : config::categories()) {
        if (cat.id == id) addAll(rows, cat.options);
    }
    return rows;
}

std::vector<ConfigRow> infoLineRows() {
    std::vector<ConfigRow> rows;
    rows.push_back(single(&config::Generic::INFO_LINES_RENDERING_TOGGLE));
    for (int i = 0; i < static_cast<int>(InfoLine::COUNT); ++i) {
        auto& t = infoLine(static_cast<InfoLine>(i));
        rows.push_back({&t.getBooleanConfig(), &t.getHotkeyConfig()});
    }
    // ConfigUtils.createConfigWrapperForType(INTEGER, INFO_LINE_LIST)
    for (int i = 0; i < static_cast<int>(InfoLine::COUNT); ++i) {
        rows.push_back(single(&infoLine(static_cast<InfoLine>(i)).getLineOrderConfig()));
    }
    return rows;
}

std::vector<ConfigRow> structureRows() {
    std::vector<ConfigRow> rows;
    rows.push_back(single(&config::Generic::OVERLAYS_RENDERING_TOGGLE));
    auto& main = renderer(Renderer::STRUCTURE_BOUNDING_BOXES);
    rows.push_back({&main.getBooleanConfig(), &main.getHotkeyConfig()});
    for (int i = 0; i < static_cast<int>(Structure::COUNT); ++i) {
        auto& s = structure(static_cast<Structure>(i));
        rows.push_back({&s.getBooleanConfig(), &s.getHotkeyConfig()});
    }
    addAll(rows, toggles::structureColorConfigs());
    return rows;
}

std::vector<ConfigRow> rendererRows() {
    std::vector<ConfigRow> rows;
    rows.push_back(single(&config::Generic::OVERLAYS_RENDERING_TOGGLE));
    for (int i = 0; i < static_cast<int>(Renderer::COUNT); ++i) {
        auto const type = static_cast<Renderer>(i);
        if (type == Renderer::STRUCTURE_BOUNDING_BOXES) continue; // on the Structures tab
        auto& r = renderer(type);
        rows.push_back({&r.getBooleanConfig(), &r.getHotkeyConfig()});
    }
    return rows;
}

std::vector<ConfigTab> build() {
    std::vector<ConfigTab> tabs;
    tabs.push_back({"minihud.gui.button.config_gui.generic", genericRows()});
    tabs.push_back({"minihud.gui.button.config_gui.colors", categoryRows("Colors")});
    tabs.push_back({"minihud.gui.button.config_gui.info_lines", infoLineRows()});
    tabs.push_back({"minihud.gui.button.config_gui.structures", structureRows()});
    tabs.push_back({"minihud.gui.button.config_gui.renderers", rendererRows()});
    tabs.push_back({"minihud.gui.button.config_gui.generic_hotkeys", categoryRows("Hotkeys")});
    tabs.push_back({"minihud.gui.button.config_gui.shapes", {}, true});

    // The "All" tab (malilib's IConfigGuiAllTab), first
    ConfigTab all{"malilib.gui.button.config_gui.all", {}};
    for (auto const& t : tabs) {
        for (auto const& r : t.rows) {
            bool dup = false;
            for (auto const& e : all.rows) dup = dup || e.option == r.option;
            if (!dup) all.rows.push_back(r);
        }
    }
    tabs.insert(tabs.begin(), std::move(all));
    return tabs;
}

} // namespace

std::vector<ConfigTab> const& configTabs() {
    static std::vector<ConfigTab> tabs = build();
    return tabs;
}

} // namespace minihud::gui
