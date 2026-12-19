# NOTICE

MiniHUD for LeviLamina is a port of **MiniHUD** by masa (maruohon) to
Minecraft Bedrock Edition (LeviLamina client).

## License

This project is licensed under the **GNU Lesser General Public License v3.0
only** (see `LICENSE` and `COPYING`), the same license as the original
MiniHUD and malilib.

## Derived works and attributions

| Project | Author | License | Used for |
|---|---|---|---|
| [maruohon/minihud](https://github.com/maruohon/minihud) | masa (maruohon) | LGPL-3.0 | Feature design, option names/defaults, info line formats, overlay and shape algorithms, translation strings (`assets/lang/en_US.json`), the mod icon (`assets/icon.png`, enlarged from 32 x 32) |
| [sakura-ryoko/minihud](https://github.com/sakura-ryoko/minihud) (MiniHUD 1.21) | masa (maruohon), sakura-ryoko and contributors | LGPL-3.0 | The 1.21 features: biome border, conduit / lightning rod range and villager info overlays, the 1.21 info lines and debug renderers, the item tooltips and the shulker box / map / inventory previews, the 1.21 HUD options (algorithms, option names/defaults, formats, translation strings); the Japanese, Chinese (simplified / traditional) and Korean translations (`tools/gen_lang.py` maps them to this port's keys; the strings the port added were translated for it) |
| [maruohon/malilib](https://github.com/maruohon/malilib) | masa (maruohon) | LGPL-3.0 | Config option model, keybind semantics (settings, activation, exclusivity), config GUI layout, the icons of its screens (src/gui/MalilibIcons.inc), the translations of its strings |
| [amatouhake/Lamium](https://github.com/amatouhake/Lamium) | amatouhake | LGPL-3.0 | World rendering technique (hook point, materials, line colors, depth pull), slime chunk check; its notes on where 26.60 keeps structure data guided the structure overlay (no code copied for that part) |
| Item Scroller for LeviLamina (a port of [maruohon/itemscroller](https://github.com/maruohon/itemscroller) by the author of this port) | Noyn (the author of this port) | LGPL-3.0 | Item icon drawing in the 2D UI (`src/gui/ItemIcons.cpp`); the config screen's layout, colors, widgets and key assignment dialog (`src/gui/Theme.cpp`, `ConfigScreen.cpp`, `ConfigWidgets.cpp`); the UI font rendering (`src/gui/UiFont.cpp`) |
| [Noto Sans JP](https://github.com/google/fonts/tree/main/ofl/notosansjp) | Google | SIL Open Font License 1.1 (`assets/fonts/`) | The text font of the screens (bundled unchanged) |
| [ch1-k-mc/BetterF3-Bedrock](https://github.com/ch1-k-mc/BetterF3-Bedrock) | ch1-k-mc | MIT (`licenses/BetterF3-Bedrock-MIT.txt`) | 2D HUD drawing, GUI screen overlay approach, server sampling and ping patterns, client command hook, build configuration |

Files containing code adapted from BetterF3-Bedrock keep its MIT notice in
their header.

The following projects were consulted only as references for Bedrock game
behaviour (no code was copied from them):

- [CoralFans-Dev/CoralFans](https://github.com/CoralFans-Dev/CoralFans) (AGPL-3.0): its `hsa` command showed where the game keeps the hardcoded spawn areas; the overlay was written independently
- [OEOTYAN/BedrockServerClientInterface](https://github.com/OEOTYAN/BedrockServerClientInterface) (AGPL-3.0)
- [bedrock-dev/trapdoor-ll](https://github.com/bedrock-dev/trapdoor-ll) (AGPL-3.0)
- [QYCottage/BedrockTools](https://github.com/QYCottage/BedrockTools)
- [kurumin-server/WorldAtlas](https://github.com/kurumin-server/WorldAtlas) (all rights reserved): the on/off switch of the screens is drawn after its settings toggle (shape and colors; the drawing was rewritten for MiniHUD's painter), at the request of the port's author
- [AFAlimru/ModMenuBE](https://github.com/AFAlimru/ModMenuBE) (MIT), [AFAlimru/Tessera](https://github.com/AFAlimru/Tessera) (LGPL-3.0) and [LHolo/praxis](https://github.com/LHolo/praxis) (GPL-3.0): looked at for the Ore UI style of the screens and the container previews; no code was copied from them
- [masa (maruohon)/Servux](https://github.com/maruohon/servux) (LGPL-3.0): the idea of a server-side companion mod; MiniHUD-Server has its own protocol

Minecraft is a trademark of Mojang Studios. This project is not affiliated
with Mojang or Microsoft.
