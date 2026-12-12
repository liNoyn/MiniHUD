// SPDX-License-Identifier: MIT
// The /minihud client command.
//
// The client side command technique (registering the command for the
// client's command list and catching the CommandRequestPacket in
// LoopbackPacketSender::sendToServer before it leaves the client) is
// adapted from ch1-k-mc/BetterF3-Bedrock, src/command/BetterF3Command.cpp
// (Copyright (c) ch1-k-mc, MIT License, see licenses/BetterF3-Bedrock-MIT.txt).
//
// Java MiniHUD has no command; this is a Bedrock convenience to reach the
// screens and options from chat.
#include "mod/Command.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <variant>
#include <sstream>
#include <vector>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientJoinLevelEvent.h"
#include "ll/api/event/client/ClientStartJoinLevelEvent.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/screens/interfaces/ISceneStack.h"
#include "mc/network/LoopbackPacketSender.h"
#include "mc/network/MinecraftPacketIds.h"
#include "mc/network/Packet.h"
#include "mc/network/packet/AvailableCommandsPacket.h"
#include "mc/network/packet/CommandRequestPacket.h"
#include "mc/network/packet/CommandRequestPacketPayload.h"
#include "mc/network/packet/TextPacket.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandRawText.h"
#include "mc/server/commands/CommandRegistry.h"

#include "net/ServerLink.h"
#include "config/ConfigStorage.h"
#include "config/Configs.h"
#include "gui/ConfigScreen.h"
#include "gui/ShapeScreens.h"
#include "mod/Events.h"
#include "util/Lang.h"
#include "util/StringUtils.h"

struct MiniHudCommandArgs {
    CommandRawText args;
};


namespace minihud::command {

namespace {

std::function<void()>               gPending; // run on the next client tick (after the chat screen closed)
bool                                gRegistered = false;
std::vector<ll::event::ListenerPtr> gListeners;

void say(std::string const& s) {
    if (auto ci = ll::service::getClientInstance()) ci->getGuiData()->displayClientMessage("§6[MiniHUD]§r " + s, std::nullopt, false);
}

std::vector<std::string> split(std::string const& s) {
    std::vector<std::string> out;
    std::istringstream       in(s);
    for (std::string w; in >> w;) out.push_back(w);
    return out;
}

// Every option with this name: renderer toggles share their names with the
// overlay colors (blockGrid, debugWater, ...), like in MiniHUD.
std::vector<config::ConfigOption*> findOptions(std::string const& name) {
    std::string const                  needle = str::toLower(name);
    std::vector<config::ConfigOption*> found;
    for (auto const& cat : config::categories()) {
        for (auto* o : cat.options) {
            if (str::toLower(o->getName()) == needle && std::find(found.begin(), found.end(), o) == found.end()) found.push_back(o);
        }
    }
    return found;
}

bool isBoolean(config::ConfigOption const* o) { return o->kind() == config::Kind::Boolean || o->kind() == config::Kind::HotkeyedBoolean; }

void execute(std::vector<std::string> const& a) {
    std::string const sub = a.empty() ? "" : str::toLower(a[0]);
    if (sub.empty() || sub == "config" || sub == "gui") {
        gPending = [] { gui::openConfigScreen(); };
    } else if (sub == "shapes") {
        gPending = [] { gui::openShapeManager(); };
    } else if (sub == "help") {
        say(tr("minihud.command.help"));
    } else if (sub == "list") {
        std::string const filter = a.size() >= 2 ? str::toLower(a[1]) : "";
        std::string       line;
        for (auto const& cat : config::categories()) {
            for (auto* o : cat.options) {
                if (!filter.empty() && str::toLower(o->getName()).find(filter) == std::string::npos) continue;
                line += (line.empty() ? "" : ", ") + o->getName();
            }
        }
        say(line.empty() ? tr("minihud.command.none") : line);
    } else if (sub == "get" || sub == "set" || sub == "toggle" || sub == "reset") {
        if (a.size() < 2) return say(tr("minihud.command.usage." + sub));
        auto const matches = findOptions(a[1]);
        if (matches.empty()) return say(tr("minihud.command.unknown_option", {a[1]}));
        // A toggle first when the name is shared.
        config::ConfigOption* o = matches.front();
        for (auto* m : matches) {
            if (isBoolean(m)) {
                o = m;
                break;
            }
        }
        if (sub == "set") {
            if (a.size() < 3) return say(tr("minihud.command.usage.set"));
            std::string value = a[2];
            for (std::size_t i = 3; i < a.size(); ++i) value += " " + a[i];
            // The first option with this name that takes the value.
            config::ConfigOption* target = nullptr;
            if (o->setValueFromString(value)) target = o;
            for (auto* m : matches) {
                if (!target && m != o && m->setValueFromString(value)) target = m;
            }
            if (!target) return say(tr("minihud.command.invalid_value", {value}));
            o = target;
        } else if (sub == "toggle") {
            if (o->kind() != config::Kind::Boolean && o->kind() != config::Kind::HotkeyedBoolean) {
                return say(tr("minihud.command.not_boolean", {o->getName()}));
            }
            static_cast<config::BooleanConfig*>(o)->toggleBooleanValue();
        } else if (sub == "reset") {
            o->resetToDefault();
        }
        if (sub != "get") config::markDirty();
        say(o->getDisplayName() + " = §b" + o->valueString());
    } else if (sub == "server") {
        say(tr("minihud.command.server", {net::ServerLink::status()}));
    } else if (sub == "reload") {
        config::load();
        Lang::get().refresh(config::Generic::LANGUAGE.getValue());
        say(tr("minihud.command.reloaded"));
    } else {
        say(tr("minihud.command.unknown", {sub}));
    }
}

bool handle(std::string const& raw) {
    std::string cmd  = (!raw.empty() && raw[0] == '/') ? raw.substr(1) : raw;
    auto        args = split(cmd);
    if (args.empty() || str::toLower(args[0]) != "minihud") return false;
    args.erase(args.begin());
    execute(args);
    return true;
}

bool tryRegister() {
    if (gRegistered) return true;
    if (!ll::service::getCommandRegistry(true)) return false;
    auto& cmd = ll::command::CommandRegistrar::getInstance(true).getOrCreateCommand("minihud", "MiniHUD", CommandPermissionLevel::Any);
    cmd.overload().execute([](CommandOrigin const&, CommandOutput&) {});
    cmd.overload<MiniHudCommandArgs>().required("args").execute([](CommandOrigin const&, CommandOutput&, MiniHudCommandArgs const&) {});
    gRegistered = true;
    return true;
}

} // namespace

// Chat text of a message (".minihud ..." is also accepted as a fallback).
std::optional<std::string> chatMessage(::Packet const& packet) {
    if (packet.getId() != MinecraftPacketIds::Text) return std::nullopt;
    auto const& body = static_cast<::TextPacket const&>(packet).mBody;
    return std::visit([](auto const& m) -> std::string { return m.mMessage; }, *body);
}

// Inject /minihud as a NotCheat remote command when the client loads
// AvailableCommandsPacket from the server (integrated or dedicated).
// This allows /minihud to work with tab completion even in worlds with
// cheats disabled and on non-OP multiplayer servers; the outgoing
// CommandRequestPacket is intercepted locally in MiniHudSendToServerHook.
LL_TYPE_INSTANCE_HOOK(
    MiniHudLoadRemoteCommandsHook,
    ll::memory::HookPriority::Normal,
    CommandRegistry,
    &CommandRegistry::loadRemoteCommands,
    void,
    ::AvailableCommandsPacket const& packet
) {
    auto& commands = const_cast<::AvailableCommandsPacket&>(packet).mCommands.get();
    bool  exists   = false;
    AvailableCommandsPacketPayload::CommandData const* templateCmd = nullptr;
    for (auto const& c : commands) {
        if (c.name.get() == "minihud") {
            exists = true;
            break;
        }
        if (c.name.get() == "me") templateCmd = &c;
    }
    if (!exists && !commands.empty()) {
        if (!templateCmd) templateCmd = &commands.front();
        AvailableCommandsPacketPayload::CommandData entry(*templateCmd);
        entry.name        = "minihud";
        entry.description = "MiniHUD";
        entry.flags       = static_cast<ushort>(CommandFlagValue::NotCheat);
        entry.permission  = CommandPermissionLevel::Any;
        entry.aliasEnum   = -1;
        entry.chainedSubcommandIndexes->clear();

        // Keep an optional raw-text / message overload (from /me when present)
        // plus a zero-arg overload for opening the config screen with `/minihud`.
        auto& overloads = entry.overloads.get();
        if (templateCmd->name.get() == "me" && !overloads.empty()) {
            overloads.resize(1);
            if (!overloads[0].params->empty()) {
                overloads[0].params.get()[0].name     = "args";
                overloads[0].params.get()[0].optional = true;
            }
        } else {
            overloads.clear();
            AvailableCommandsPacketPayload::OverloadData emptyOv{};
            emptyOv.isChaining = false;
            overloads.push_back(std::move(emptyOv));
        }

        commands.push_back(entry);
        origin(packet);
        commands.pop_back();
        return;
    }
    origin(packet);
}

LL_TYPE_INSTANCE_HOOK(
    MiniHudSendToServerHook,
    ll::memory::HookPriority::Normal,
    LoopbackPacketSender,
    &LoopbackPacketSender::$sendToServer,
    void,
    ::Packet& packet
) {
    if (packet.getId() == MinecraftPacketIds::CommandRequest) {
        auto const& req = static_cast<::CommandRequestPacket const&>(packet);
        if (handle(req.mCommand.get())) return;
    } else if (auto msg = chatMessage(packet); msg && msg->starts_with(".minihud") && handle(msg->substr(1))) {
        return;
    }
    origin(packet);
}

bool install() {
    static bool tickRegistered = false;
    if (!tickRegistered) {
        tickRegistered = true;
        // Screens opened from chat: Bedrock may keep the chat screen open after
        // a message is sent, and MiniHUD screens are drawn on the HUD, so the
        // chat screen is closed first and the screen opens once the HUD is
        // on top again.
        events::onClientTick([] {
            static int waited = 0;
            if (!gPending) {
                waited = 0;
                return;
            }
            auto ci = ll::service::getClientInstance();
            if (!ci) return;
            std::string const top = ci->getTopScreenName();
            if (top == "hud_screen" || ++waited > 100) {
                auto fn  = std::move(gPending);
                gPending = nullptr;
                waited   = 0;
                if (top == "hud_screen") fn();
            } else if (top == "chat_screen" && waited >= 2 && ci->getClientSceneStack()->getScheduledPopCount() == 0) {
                // The game may have scheduled closing the chat already: a
                // second pop would close the HUD screen too.
                ci->getClientSceneStack()->schedulePopScreenWithExpectedNames({"chat_screen"});
            }
        });
    }
    if (!tryRegister()) {
        auto& bus = ll::event::EventBus::getInstance();
        gListeners.push_back(bus.emplaceListener<ll::event::ClientStartJoinLevelEvent>([](ll::event::ClientStartJoinLevelEvent&) { tryRegister(); }));
        gListeners.push_back(bus.emplaceListener<ll::event::ClientJoinLevelEvent>([](ll::event::ClientJoinLevelEvent&) { tryRegister(); }));
    }
    bool const remoteHook = MiniHudLoadRemoteCommandsHook::hook() == 0;
    bool const packetHook = MiniHudSendToServerHook::hook() == 0;
    return remoteHook && packetHook;
}

void uninstall() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& l : gListeners) bus.removeListener(l);
    gListeners.clear();
    MiniHudLoadRemoteCommandsHook::unhook();
    MiniHudSendToServerHook::unhook();
}

} // namespace minihud::command
