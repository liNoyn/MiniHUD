// SPDX-License-Identifier: LGPL-3.0-only
// Reads and writes <mod>/config/minihud.json (malilib's per-mod config file
// layout: one object per category, option name -> value).
#pragma once

#include <filesystem>

namespace minihud::config {

void setConfigDir(std::filesystem::path dir);
std::filesystem::path const& configDir();

void load();
void save();
// Saves on the next tick (coalesces the many writes a GUI session makes).
void markDirty();
void saveIfDirty();

} // namespace minihud::config
