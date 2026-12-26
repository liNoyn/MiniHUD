<p align="left">
  <a href="README.ja.md">日本語</a> &nbsp;·&nbsp; <a href="README.zh-CN.md">简体中文</a>
</p>

# MiniHUD for LeviLamina

<p align="center"><img src="assets/icon.png" width="128" alt="MiniHUD for LeviLamina"></p>

**Version 0.4.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60**

An unofficial port of masa (maruohon)'s Java mod **[MiniHUD](https://github.com/maruohon/minihud)** for the LeviLamina client on Minecraft Bedrock Edition 26.60.

> Unofficial port. Not affiliated with the author of Java MiniHUD.

## Table of Contents

1. [Features](#features)
2. [Usage](#usage)
3. [Server-side mod (MiniHUD-Server)](#server-side-mod-minihud-server)
4. [Building](#building)
5. [Acknowledgments](#acknowledgments)
6. [License](#license)

## Features

- **Info Lines**: coordinates, direction, chunk / region, light level, time, TPS / MSPT,
  mob count, FPS, memory, ping, the looked-at block / entity, block states, and
  all of MiniHUD's info lines. Order, hotkeys, position, scale, and background are configurable.
- **Overlays**: beacon range, block grid, light level (spawn markers / numbers),
  random tick range, region borders, slime chunks, spawnable chunks,
  spawnable heights, spawner positions, structure ranges and hardcoded spawn areas, water springs, and debug display
  (hitboxes, solid faces, heightmap, water level, lava, chunk borders, light level).
- **MiniHUD 1.21 additions**: biome border, conduit range, lightning rod range,
  villager info (librarian enchanted book price / zombie villager cure time), entity hitboxes, supporting blocks,
  and the experience, weather, speed (horizontal / vertical), sculk warning level, bee count, comparator output,
  furnace experience, effects, horse stats, panda genes, dolphin drying and copper golem aging info lines.
  Server-side values are shown in singleplayer / when hosting, or on servers with MiniHUD-Server.
- **Goat type (an addition of this port)**: shows whether the looked-at goat is a screaming goat
  or a normal one. Works on any server, without MiniHUD-Server.
- **Villages (an addition of this port)**: village bounds, bed / job site / meeting point (bell) POIs,
  and the villager, golem, cat and POI counts. Lines from the villagers to the job sites
  (and optionally beds) they claimed, with the looked-at pair highlighted.
- **Tooltips and previews**: food, beehive, bucket and lodestone compass info, item IDs and item NBT
  in the tooltips. Shulker box, ender chest and map previews with Shift, drawn like the Java mod
  (the vanilla container look, tinted with the dye color). The `inventoryPreview` key (Alt by default)
  shows the contents of the looked-at container / entity.
- **Shapes**: circle / cylinder, blocky sphere, despawn sphere (128), can-despawn sphere (32),
  can-spawn sphere (24) and more. Render type, block snap, and layer range are supported, and shapes are saved per world.
- **Config screen**: the same tabs as MiniHUD, with search (`modified` lists the changed options), reset,
  tooltips, sliders and a key assignment dialog. Laid out and drawn like malilib's screens.
- **Languages**: English, Japanese, Chinese (simplified / traditional) and Korean. Follows the game language
  by default; switch it with "Language" in the config screen.
- **Works with other mods (an addition of this port)**: with [Harness](https://github.com/liNoyn/Harness) installed,
  the HUD lines of other mods appear below the info lines ("Lines of Other Mods" turns them off), and other mods can
  see and change MiniHUD's hotkeys and options. MiniHUD does not need Harness.
  In [ModMenu](https://github.com/liNoyn/ModMenu) and [ModMenuBE](https://github.com/AFAlimru/ModMenuBE), the Config button opens MiniHUD's own config screen, on the title screen too.
- **`/minihud` command** (client-side): open the screen, view and change settings.
  Works even in worlds with cheats disabled (`.minihud ...` in chat is also accepted as a fallback).

Differences from Bedrock Edition and Java-only features that could not be ported are summarized in [docs/PORTING.md](docs/PORTING.md).

## Usage

| Action | Default |
|---|---|
| Open the config screen | `H + C` |
| Toggle info lines | `H` |
| Toggle all overlays | (unassigned, toggle in the config screen) |
| Shape manager / shape editor | (unassigned) |
| Preview container contents | `Alt` (hold) |

Each overlay and info line can have its own hotkey.
Use `/minihud help` to list the commands.

In singleplayer (or when hosting a world), TPS, mob count,
generated dungeon spawners, and structure data are taken from the integrated server. In multiplayer,
it works within the data received by the client (and the data MiniHUD-Server sends).

## Server-side mod (MiniHUD-Server)

A mod for Bedrock Dedicated Server (LeviLamina), like Servux for the Java mod (`server/`).
With it on the server, the client also gets this data in multiplayer:

| Data | Used by |
|---|---|
| `stats` | Server TPS / MSPT, mob counts, server entity and chunk counts, the total world time |
| `target` | Server-side values of the looked-at block / entity (effects, bee count, furnace experience, cure time, panda genes, ...), the sculk warning level, the weather time left |
| `structures` | Structure ranges and hardcoded spawn areas (HSA) |
| `villagers` | The villager info overlay (enchanted book prices, cure times) |
| `villages` | The village overlay and the job site / bed lines |

- The data goes through a LeviLamina custom packet (`minihud:data`, optional):
  connecting and playing are not affected when only one side has the mod.
- The settings are in `mods/MiniHUD-Server/config/config.json`: each feature on / off,
  OP only (`requireOp`), the max distance of the looked-at target (`maxTargetDistance`)
  and the max structure range in chunks (`maxStructureRange`).
- `/minihud server` on the client shows the connection state.

## Building

[xmake](https://xmake.io) and clang-cl (Visual Studio 2022 Build Tools) are required.

```powershell
xmake f -m release -y
```

```powershell
xmake
```

The output is placed in `bin/MiniHUD/`.

The server-side mod is a separate project that uses the server SDK:

```powershell
cd server
```

```powershell
xmake f -P . -y
```

```powershell
xmake -P .
```

The output is placed in `server/bin/MiniHUD-Server/`. Copy the folder into the server's `mods/`.

## Acknowledgments

- [MiniHUD](https://github.com/maruohon/minihud) by masa (maruohon) (LGPL-3.0): the Java mod this ports — feature design, option names and defaults, info line formats, and the overlay and shape algorithms.
- [MiniHUD 1.21](https://github.com/sakura-ryoko/minihud) by sakura-ryoko and contributors (LGPL-3.0): the 1.21 features, and the Japanese, Chinese and Korean translations used here.
- [malilib](https://github.com/maruohon/malilib) by masa (maruohon) (LGPL-3.0): the config option model, keybind semantics, config GUI layout and the icons of the Java style screens.
- The mod icon: the icon of masa's [MiniHUD](https://github.com/maruohon/minihud) (LGPL-3.0).
- [LeviLamina](https://github.com/LiteLDev/LeviLamina) by LiteLDev: the mod loader and build tools.
- [Lamium](https://github.com/amatouhake/Lamium) by amatouhake (LGPL-3.0): the world rendering technique and the slime chunk check.
- [BetterF3-Bedrock](https://github.com/ch1-k-mc/BetterF3-Bedrock) by ch1-k-mc (MIT): 2D HUD drawing, the GUI screen overlay approach, and server sampling and ping patterns.
- [Item Scroller for LeviLamina](https://github.com/liNoyn/ItemScroller) (LGPL-3.0): item icon drawing, and parts of the config screen.
- [CoralFans](https://github.com/CoralFans-Dev/CoralFans), [trapdoor-ll](https://github.com/bedrock-dev/trapdoor-ll), [BedrockServerClientInterface](https://github.com/OEOTYAN/BedrockServerClientInterface), [BedrockTools](https://github.com/QYCottage/BedrockTools), [Tessera](https://github.com/AFAlimru/Tessera), [ModMenuBE](https://github.com/AFAlimru/ModMenuBE) and [Praxis](https://github.com/LHolo/praxis): references for Bedrock's behavior and UI.

See [NOTICE.md](NOTICE.md) for what was used from each project.

## License

**LGPL-3.0-only** ([LICENSE](LICENSE), [COPYING](COPYING)). The same license as the original MiniHUD / malilib.
Code taken from BetterF3-Bedrock (MIT) keeps its MIT notice in the relevant file headers.
See [NOTICE.md](NOTICE.md) for the full attribution list.

Minecraft is a trademark of Mojang Studios. This project is not affiliated with Mojang / Microsoft.
