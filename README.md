<p align="left">
  <a href="README.ja.md">日本語</a>
</p>

# MiniHUD for LeviLamina

**Version 0.1.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60**

An unofficial port of masa (maruohon)'s Java mod **[MiniHUD](https://github.com/maruohon/minihud)** for the LeviLamina client on Minecraft Bedrock Edition 26.60.

> Unofficial port. Not affiliated with the author of Java MiniHUD.

## Table of Contents

1. [Features](#features)
2. [Usage](#usage)
3. [Building](#building)
4. [License](#license)

## Features

- **Info Lines**: coordinates, direction, chunk / region, light level, time, TPS / MSPT,
  mob count, FPS, memory, ping, the looked-at block / entity, block states, and
  all of MiniHUD's info lines. Order, hotkeys, position, scale, and background are configurable.
- **Overlays**: beacon range, block grid, light level (spawn markers / numbers),
  random tick range, region borders, slime chunks, spawnable chunks,
  spawnable heights, spawner positions, structure ranges, water springs, and debug display
  (hitboxes, solid faces, heightmap, water level, lava, chunk borders, light level).
- **MiniHUD 1.21 additions**: biome border (overlayBiomeBorder), conduit range, lightning rod range,
  villager info (librarian enchanted book price / zombie villager cure time), experience, weather, speed (horizontal / vertical),
  sculk warning level, bee count, comparator output, furnace experience, effects, horse stats,
  panda genes, and other info lines. Server-side values are shown only in singleplayer / when hosting.
- **Shapes**: circle / cylinder, blocky sphere, despawn sphere (128), can-despawn sphere (32),
  can-spawn sphere (24). Render type, block snap, and layer range are supported, and shapes are saved per world.
- **Config screen**: the same tab layout as MiniHUD, with search, reset, tooltips, and hotkey settings.
- **`/minihud` command** (client-side): open the screen, view and change settings.

Differences from Bedrock Edition and Java-only features that could not be ported are summarized in [docs/PORTING.md](docs/PORTING.md).

## Usage

| Action | Default |
|---|---|
| Open the config screen | `H + C` |
| Toggle info lines | `H` |
| Toggle all overlays | (unassigned, toggle in the config screen) |
| Shape manager / shape editor | (unassigned) |

Each overlay and info line can have its own hotkey.
Use `/minihud help` to list the commands.

In singleplayer (or when hosting a world), TPS, mob count,
generated dungeon spawners, and structure data are taken from the integrated server. In multiplayer,
it works within the data received by the client.

## Building

[xmake](https://xmake.io) and clang-cl (Visual Studio 2022 Build Tools) are required.

```powershell
xmake f -m release -y
```

```powershell
xmake
```

The output is placed in `bin/MiniHUD/`.

## License

**LGPL-3.0-only** ([LICENSE](LICENSE), [COPYING](COPYING)). The same license as the original MiniHUD / malilib.
Code taken from BetterF3-Bedrock (MIT) keeps its MIT notice in the relevant file headers.
See [NOTICE.md](NOTICE.md) for the full attribution list.

Minecraft is a trademark of Mojang Studios. This project is not affiliated with Mojang / Microsoft.
