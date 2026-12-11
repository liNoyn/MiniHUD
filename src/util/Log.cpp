// SPDX-License-Identifier: LGPL-3.0-only
#include "util/Log.h"

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"

#include "config/Configs.h"

namespace minihud::log {

namespace {

ll::io::Logger* logger() {
    auto mod = ll::mod::NativeMod::current();
    return mod ? &mod->getLogger() : nullptr;
}

} // namespace

void infoRaw(std::string const& s) {
    if (auto* l = logger()) l->info("{}", s);
}

void warnRaw(std::string const& s) {
    if (auto* l = logger()) l->warn("{}", s);
}

void errorRaw(std::string const& s) {
    if (auto* l = logger()) l->error("{}", s);
}

void debugRaw(std::string const& s) {
    if (!config::Generic::DEBUG_MESSAGES.getBooleanValue()) return;
    if (auto* l = logger()) l->info("[debug] {}", s);
}

} // namespace minihud::log
