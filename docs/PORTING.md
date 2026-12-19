# Porting notes: MiniHUD (Java) → LeviLamina (Bedrock 26.60)

This document lists how each MiniHUD feature maps to Bedrock Edition, and
what could not be ported. The source layout mirrors MiniHUD/malilib where
possible:

| Java (minihud / malilib) | This port |
|---|---|
| `config.Configs`, `config.InfoLine`, `RendererToggle`, `StructureToggle` | `src/config/Configs.*`, `src/config/Toggles.*` |
| malilib config options, `ConfigManager` | `src/config/Options.*`, `src/config/ConfigStorage.*` |
| malilib `KeyBind`, `KeyBindSettings`, `InputEventHandler` | `src/input/*` |
| `event.RenderHandler` (info lines) | `src/hud/InfoLines.*` |
| `data.DataStorage`, `MobCapDataHandler`, `TpsDataHandler` | `src/data/DataStorage.*`, `ServerSampler.*`, `ClientStats.*` |
| `renderer.OverlayRenderer*`, `RenderContainer` | `src/render/Overlay*.cpp`, `src/render/Overlays.h` |
| malilib `ShapeRenderUtils`, minihud `RenderUtils` | `src/render/ShapeRenderUtils.*` |
| `renderer.shapes.*`, malilib `LayerRange` | `src/shape/*` |
| `gui.ConfigScreen`, `GuiShapeManager`, `GuiShapeEditor` | `src/gui/ConfigScreen.*`, `src/gui/ShapeScreens.*` |
| `event.KeyCallbacks` | `src/mod/Hotkeys.cpp` |

## Info lines

All of MiniHUD's info lines are present with the same names, order values,
hotkeys and formats. Where Bedrock differs:

| Line | Bedrock behaviour |
|---|---|
| Server TPS | Exact MSPT/TPS from the integrated server (single player or when hosting). Not available on remote servers. |
| Mob caps | Bedrock has no global mob caps. The counts per category are shown with `-` as the cap (integrated server only). |
| Slime chunk | Bedrock slime chunks do not depend on the world seed, so this works everywhere (overworld only). The seed options and the `minihud-seed` chat input are not needed. |
| Local difficulty | Uses the level's special multiplier. |
| Ping | From the network peer's average ping (remote servers only). |
| Chunk updates / rendered chunks / entities | From the level renderer's chunk build counter and render queues. |
| Light level | Block and sky light from the client world. |
| Block properties | Block states of the looked-at block. |
| Memory | Process committed memory plus the game's reported memory use. |

### MiniHUD 1.21 info lines

The lines added in MiniHUD 1.21 (sakura-ryoko/minihud) are ported too. Values
that Java MiniHUD reads from the integrated server or Servux are read from the
integrated server here, so they only work in single player / when hosting a
world: **sculk warning level**, **weather time left**, **bee count**,
**comparator output**, **furnace XP**, **looking at effects**, **looking at
player exp**, **zombie conversion**, **panda gene**, **entity home
position**, **dolphin treasure** and **copper golem aging**.

| Line | Bedrock behaviour |
|---|---|
| Coordinates scaled | Nether ↔ Overworld position (×8 / ÷8), shown on the coordinates line. |
| Player experience / sneaking / sprinting / speed H/V | From the client player. Sneaking and sprinting share one line. |
| Weather | The client weather state; the time left comes from the server's rain / lightning timers. |
| Honey level | The `honey_level` block state. |
| Zombie conversion | Bedrock's `minecraft:transformation` timer (100 s with block assistance). |
| Horse speed / jump / max health | From the movement, jump strength and health attributes of the looked-at or ridden horse-like mob. Speed and jump use the attribute's base value (Java: `getAttributeBaseValue()`), so effects don't change them. |
| World time / total time | The total game time comes from the integrated server's level in single player (the client level counts from the login); on a remote server, from the client level. |
| Panda gene | Bedrock allele values: 0 lazy, 1 worried, 2 playful, 3 aggressive, 4–7 weak (recessive), 8–9 brown (recessive), others normal. |
| Entity variant | Bedrock mobs have numeric `variant` / `mark_variant` values instead of Java's registry variants. |
| Dolphin treasure | The time left on the dolphin's `minecraft:drying_out_timer` (120 s out of water, paused in rain), then the time since it dried out. The treasure the dolphin leads to is internal to its AI goal on Bedrock, so only the drying part is shown. |
| Copper golem aging | The `minecraft:oxidation_level` and `minecraft:is_waxed` entity properties, and the time left on the golem's `minecraft:timer` (25200–27600 ticks per stage). Time format: **copperAgingMode**, as in MiniHUD 1.21. |

Not ported: the Servux status line (Java only).

Added by this port: **goat type** (`infoGoatType`), screaming or normal, from the
looked-at goat's `variant` (1 = screaming). It is synced actor data, so it works
on any server.

## Overlays

| Renderer | Bedrock behaviour |
|---|---|
| Beacon range | Block entity scan of the loaded client chunks, with the Bedrock rule from `BeaconBlockActor::tick` (checked by disassembly): range R = `level * 10 + 11`, a player is affected when its position (eyes) is strictly inside `bx - R < x < bx + R`, `bz - R < z < bz + R`, `y > by - R`, with no upper limit. The box is centered on the block's corner, so it is drawn from `bx - R` to `bx + R`, from `by - R - 1.62` (the feet) up to the highest block + 4 (a visual cap only). Java uses `level * 10 + 10` around the whole block. Held beacon preview included. |
| Block grid | Same three modes (all, non-air, adjacent). |
| Light level | Same scan and markers. The numbers are drawn with a small pixel font instead of MiniHUD's texture atlas. Spawn spots: a block with a full top face below (not bedrock, barrier or glass), two non-solid, non-liquid blocks (or water with water above). The options are the ones of sakura-ryoko/minihud (1.21): dim / safe thresholds (default 0 / 1). Disassembly of `MobSpawnRules::canSpawnInConditions` shows that the vanilla spawn rules compare `max(block light, sky light - sky darken)` one block above the spawn block with the rule's brightness range (hostile 0..7, with sky darken 10 in heavy rain; passive 7..15; bat 0..4). A separate block-light-0 check for hostile mobs was not found in the code that was read, so set the thresholds to 7 / 8 to see the brightness rule instead, marker and number conditions (always, never, safe, dim, spawnable), the dim colors, auto height, collision check, skip block check, under water and render through. |
| Random ticks (fixed / player) | Bedrock random-ticks the **ticking chunks** around each player. Read from the game's `ChunkTickOffsetManager` table: the chunk offsets with `dx² + dz² ≤ r² + 1` (r = simulation distance; 57 chunks at 4). That set is drawn (Java draws the 128 block radius). The table was measured at simulation distance 4 only. |
| Region files | Kept as the Java 512 × 512 block grid (Bedrock uses a LevelDB database, no region files; the grid is still useful for alignment). |
| Slime chunks | Bedrock formula, seed independent, checked by disassembly: MT19937 seeded with `(chunkX × 0x1f1f1f1f) ^ chunkZ`, first output `% 10 == 0`. Slimes spawn there only at y ≤ 38 (swamps use a separate rule: y 50–68, brightness ≤ 7, by moon phase). sakura-ryoko's *render through* and *top to player* (off: the top is y = 40) options are ported. |
| Spawnable chunks (fixed / player) | From `Spawner::isSpawnPositionOk` (checked by disassembly): a mob spawns at least 24 blocks (3D, from the player's eyes) and at most the max spawn distance (128 by default) from the nearest player. At simulation distance 4 the max is capped at 44 blocks; at 5 or more the full distance applies, but only in ticking chunks whose 3 x 3 neighbours all tick. The ticking chunks that touch that circle are drawn. |
| Spawnable column heights | Same idea: the top of the 16-high sub-chunk section holding the height-map top, per column. |
| Spawner positions | Generated dungeon spawners from a `MonsterRoomFeature::place()` hook (integrated server, newly generated chunks only, saved per world, like MiniHUD) **plus** spawner block entities of loaded chunks (also on remote servers). |
| Structure bounding boxes | Read from each chunk's volume data registry (the newer jigsaw structures: trial chambers, trail ruins, villages, ...) and, on the integrated server, from the structure starts cached by the world generator's structure features (ocean ruins, shipwrecks, mineshafts, fortresses, monuments, temples, ...). Bedrock's `minecraft:ruins` are the ocean ruins. The integrated server's chunks are used in single player; otherwise the client's chunks, which only hold what the server sent. sakura-ryoko's *render through*, *render outlines* and *white outlines* options are ported. Bedrock addition: the **hardcoded spawn areas** (the spawn spots of witch huts, pillager outposts, ocean monuments and nether fortresses, from `LevelChunkVolumeData::structureSpawnPos()`) are drawn as one-block boxes with the structures (option *Structures Hardcoded Spawn Areas*, color *Hardcoded Spawn Area*). |
| Water falls | The spring feature can't be hooked on 26.60 (not exported), so loaded chunks are scanned (one chunk per tick, rescanned on block changes) for generated springs: a water or lava source with stone-like blocks above, below and on three sides. |
| Debug renderers | Bedrock has no vanilla debug renderers for these, so collision boxes, solid faces, the height map and water levels are drawn as overlays (radius: **Debug Renderer Radius**). The fluid levels are drawn as camera-facing text on the fluid surface (black, as the vanilla water debug renderer). From MiniHUD 1.21: chunk border, lava levels and block / sky light values. |
| Biome border (1.21) | MiniHUD's strip/quad builder over the biome of every block (Bedrock stores biomes per block, in 3D: `LevelChunk::getBiome` indexes each sub-chunk by `x * 256 + z * 16 + (y & 15)`, checked by disassembly). Bedrock biome names; biomes without a Java color get a generated color. |
| Conduit range (1.21) | From the conduit's tick (checked by disassembly): range = `⌊frame blocks / 7⌋ × 16`, active from 16 frame blocks, mobs attacked at 42. Players get Conduit Power when their eyes are inside the axis-aligned **box** `conduit ± range` (inclusive, centered on the block's corner, no water needed), not a sphere like Java. The box is drawn 1.62 lower (where the feet can be), for active conduits. |
| Lightning rod range (1.21) | From the chunk tick (checked by disassembly): a strike (1 in 100000 per ticking chunk when it rains or thunders) looks for rods with `BlockSource::fetchBlocksInCylinder(strike position, 64, 64)`, so in a **cylinder** of radius 64 reaching 64 blocks up and down (Java: a 128 block POI search). Of those, the nearest rod at or above the height map where it rains gets the strike. The overlay draws that cylinder around each exposed rod. The damage area box is MiniHUD's (not verified on Bedrock). Overworld only. |
| Entity hitboxes (1.21) | Drawn from the client entities within 64 blocks (Bedrock has no hitbox debug view): the box, the eye height (red) and the look direction (blue), like Java's F3+B. |
| Supporting block (1.21) | The block each entity on the ground stands on: the collision box touching the bottom of the entity, closest to its center (the player's in green, others in yellow). |
| Villager info (1.21) | Librarian enchanted book offers and the zombie villager cure time, in the Java format: the translated enchantment name and level (`Enchantment.getFullname`), the price, green below 1/3 and red above 2/3 of the price range `2 + 3L .. 6 + 13L` (doubled for treasure enchantments and capped at 64; checked by disassembly of the `enchant_book_for_trading` loot function, base 2, random base 5, random per level 10, per level 3, the same as Java), the range in parentheses, gold for max level books. Bedrock generates the offers of all tiers at once, so only the tiers the villager has unlocked (`MerchantRecipe::mTier` ≤ the `TradeTier` actor data) are listed, like Java. Trades only exist on the server: single player / hosting, or MiniHUD-Server. The text plate follows malilib's `TextPlateRenderState` (font-pixel layout, 0x40000000 background, 0.8 blocks toward the camera, `villagerTextScale`), moved above the job site when the villager is within 1.7 blocks of it. Port addition: lines from each villager to its job site (*Villager Job Site Links*, default on) and bed (*Villager Bed Links*). Each villager-and-job-site pair gets its own color (*Villager Link Colors*), so lines stay apart in trading halls. *Villager Link Mode*: all pairs, the pair you look at highlighted with the rest dimmed (default), or only the pair you look at. Look at a villager or at a job site block to pick its pair: the villager's box and the job site are outlined, and the 48 block limit does not apply to it. |
| Villages (port addition) | Bedrock keeps villages as server objects (`Village`: bounds, dwellers, claimed / unclaimed POIs, raid), so they are drawn: the village bounds, a column at the center, the beds, job sites and meeting areas (unclaimed ones faded) and a text plate with the dwellers (villagers, golems, cats), the claimed / total beds and job sites, the bells and an active raid. Server data: integrated server, or MiniHUD-Server's `villages` feature (villages within 64 blocks of the player, once a second). |

Not ported (Java only): the 1.21 server data debug renderers (pathfinding,
brain, bees, goal selectors, game events, ...; POIs and raids are covered by the village overlay), the biome overlay's *combine quads* / *render through*
options, chunk unload buckets, spawn chunks (Bedrock has no
spawn chunks; use ticking areas), the vanilla pathfinding / neighbor update
/ collision debug renderer variants that have no Bedrock equivalent, the
Carpet wool counters, chunk unload hash size, map / shulker box tooltip
previews, and the per-dimension seed options.

### Rendering

Overlays are drawn in the world render pass (`LevelRendererPlayer::renderEntityEffects`)
with the technique from amatouhake/Lamium: tessellated meshes with the
`selection_box` (lines) and `holo_hand_pointer` / `lightning` (faces)
materials, and geometry pulled slightly toward the camera instead of a
polygon offset. Line width settings are stored but Bedrock draws 1 px lines.

Text plates (villager info, villages) are not drawn in the world pass: their
anchors are projected with the camera matrices captured there and drawn on the
HUD with the game font (`render/TextPlates.cpp`), scaled by distance, far to near,
and hidden behind opaque blocks (a block ray cast) like malilib's depth-tested plates.

*Render through* (light level, structures, slime chunks, conduit range and
each shape's own setting): the overlay is drawn with the `name_tag` material,
which has no depth test and takes its color from the shader color, so the
geometry is grouped by color.

## Shapes

All shape types are ported: circle/cylinder (with height and main axis),
blocky sphere, despawn sphere (128), can-despawn sphere (32) and can-spawn
sphere (24, margin quadrants exactly as in MiniHUD; Bedrock's `despawn_from_distance`
defaults are also 32 / 128, checked by disassembly), plus the
sakura-ryoko/minihud (1.21) shapes: box (corners, sides, grid), centered box,
square, rhombus, block line, adjustable spawn sphere, spawn sphere clipped on
Y, ellipsoid spawn, cone, pyramid, diamond pyramid and octagon pyramid. The
shape editor scrolls with the mouse wheel. Render types (full
block, outer edge, inner edge), block snap and layer ranges work as in
MiniHUD; shapes are saved per world.

Difference: MiniHUD walks the ring with a "closest to the boundary" rule
for circles and blocky spheres; this port includes the blocks whose center
is within the radius (the spawn spheres use MiniHUD's exact test). Only the
part within the render distance of the player is built.

## Tooltips, previews and options (sakura-ryoko/minihud 1.21)

| Feature | Port |
|---|---|
| Item tooltips (`axolotlTooltips`, `salmonTooltips`, `beeTooltips`, `honeyTooltips`, `foodTooltips`, `lodestoneTooltips`, `itemModelTooltips`) | Lines added to `ItemStackBase::getFormattedHovertext` (hud/Tooltips.cpp). Axolotl: the bucket's `Variant` (Bedrock ids: 0 lucy, 1 cyan, 2 gold, 3 wild, 4 blue). Salmon: the `+scale_small/normal/large` component group kept in the bucket. Bees: the `Occupants` list (`SaveData.IsBaby`, `CustomName`). Honey: the item's `honey_level` block state. Food: nutrition / 2 and Bedrock's saturation (nutrition x modifier x 2). Lodestone: the compass `trackingHandle` looked up in the client's position tracking cache (or the integrated server's). Item model: Bedrock has no item models, so the item identifier (and aux value) is shown. |
| Item NBT tooltip (maruohon `itemNbtEnabled`, `itemNbtKeyPretty`, `itemNbtKeyString`) | The identifier and the tag count; the item's user data as SNBT (pretty or one line, at most 40 lines) while a key is held. |
| `shulkerBoxPreview` (`shulkerDisplayBgColor`, `shulkerDisplayRequireShift`) | The hovered slot comes from `ContainerScreenController::_onContainerSlotHovered`; the contents from the item's `Items` list; drawn next to the cursor on the container screen. The vanilla hover text is not drawn while a preview is shown (`HoverTextRenderer::render`). The previews look like malilib's `InventoryOverlay`: the vanilla container background (drawn with the colors of Java's `generic_54` / `shulker_box` textures, which Bedrock does not have), multiplied by the box's dye color (`setShulkerboxBackgroundTintColor`, undyed `#875F87`; the ender chest untinted), no title, 8 right of the cursor and above it. |
| `shulkerDisplayEnderChest` | Single player only: the player's ender chest is read on the integrated server (the client does not know it). |
| `mapPreview` (`mapPreviewRequireShift`, `mapPreviewSize`) | The client's `MapItemSavedData` pixels for the map's `map_uuid`. |
| `inventoryPreviewEnabled` + `inventoryPreview` hotkey | Single player only: the looked at container block (chest and large chest, both halves in the vanilla order, barrel, shulker box, hopper, dispenser, dropper, crafter, furnaces, brewing stand, chiseled bookshelf, decorated pot; ender chest: the player's) or entity (player inventory, entity container, else the equipment) read on the integrated server and drawn on the HUD. |
| `hudDisplayChat`, `hudDisplayInventory` | The info lines are drawn under the chat if enabled, and over container screens (`inventory`, `chest`, `furnace` ... screens) if enabled; they are hidden under other vanilla screens. |
| `speedUnits`, `blockPosFormat`, `dateFormatType`, `durationFormatType`, `durationFormatString`, `{MINIRL}` `{SECIRL}` `{MOON}` in `mcTimeFormat` | As in 1.21. `dateFormatType` defaults to *formatted* (`realTimeFormat`) and `durationFormatType` to *classic* (maruohon's `1h 02m 03s`) so the port's output does not change. |
| `beaconRangeOverlayCheckPrimaryEffect` | `BeaconBlockActor::mPrimaryEffectId` (synced with the block entity data). |
| `moveShapeToPlayer` hotkey | Moves the selected shape to the player's feet. |
| `lightLevelRenderOffset` | Already here as `lightLevelZOffset` (1.21 renamed it). |

Not ported:

- Bundles (`bundleTooltips`, `bundlePreview`, `bundleDisplay*`): Bedrock's own
  bundle tooltip already shows the fill level and the contents.
- `disableVanillaBeeTooltips`: Bedrock has no vanilla bee tooltip;
  `customModelTooltips`: there is no custom model data on Bedrock.
- `hudStatusEffectsShift` and the subtitle offset: Bedrock draws the effect
  icons and subtitles in other places than Java's top right / bottom right.
- `conduitRangeOverlayCombineQuads` / `lightningRodRangeOverlayCombineQuads`
  (a detail of Java's quad builder) and `defaultLineWidth` (Bedrock draws
  lines one pixel wide).
- `translationLanguage` / `translationMode`: the `language` option does this.
- The shape import / export screen (and `displayFileOpsFeedback`) and the
  inventory preview screen (`inventoryPreviewToggleScreen`).
- On a dedicated server the ender chest and inventory previews have no data
  (MiniHUD-Server does not send it yet).

Java only (no Bedrock equivalent): spawn chunk overlays (real / player,
entity / lazy / redstone / outer), the server debug renderers listed above,
Servux entity / HUD data sync (MiniHUD-Server does this), the seed options.

## Screens and input

The screens keep malilib's content (tabs, search, one row per option, reset
buttons) and are laid out and drawn like the config screen of Item Scroller
for LeviLamina, in the style of Bedrock's Ore UI (`gui/Theme.cpp`,
`gui/ConfigScreen.cpp`): a window over the dimmed world with a title bar and a
close button, wrapping tab buttons (the selected one green), a full width
search field, one raised dark row per option (the name, the value controls
from a common column after the longest name, the reset button at the right
end, grayed out while the value is the default) and a draggable scroll bar.
Text uses Noto Sans JP (the Ore UI font, bundled in `assets/fonts`, SIL OFL
1.1) through a glyph atlas texture (`gui/UiFont.cpp`, from Item Scroller); the
game font is the fallback. For Chinese and Korean the Windows fonts are used
for the CJK text (Microsoft YaHei UI / Microsoft JhengHei UI / Malgun Gothic,
which also cover the characters Noto Sans JP lacks).

`configScreenStyle` (a port option) switches the look between this one
(`ore_ui`, the default) and `java`, which follows malilib's own screens
(branch `pre-rewrite/fabric/1.21.1-masa`): the positions, sizes and colors of
GuiConfigsBase, WidgetConfigOption, WidgetSearchBarConfigs, GuiScrollBar and
MiniHUD's GuiConfigs / GuiShapeManager, its icons, the slider / text field
switch of numbers, hotkeys captured in their button (`> K <`; a click or
Escape ends it, Escape as the first key clears it), gold for overlapping
hotkeys, the search by hotkey and the advanced key bind settings dialog.
Differences: the search by hotkey hides the options without a hotkey, long
tooltips are wrapped, there is no color editor dialog, and the shape editor
keeps the port's one option per row layout. `theme::useStyle()` replaces the
palette and metrics. The images are in `gui/Sprites.cpp`: the stone buttons
are the ones of the game's own `textures/gui/gui.png`, drawn like Java's nine
slice. It is read from the game (or the resource pack in use) and is not
bundled; the mod draws similar buttons itself if it is missing. The icons are
malilib's, from its `gui_widgets.png` (LGPL-3.0, `src/gui/MalilibIcons.inc`).

The strings come in English, Japanese, Chinese (simplified / traditional) and
Korean (`assets/lang/<code>.json` from the translations of sakura-ryoko's
MiniHUD and malilib, mapped by `tools/gen_lang.py`; `<code>.port.json` for
the strings of this port). The `language` option is a choice of these
(`auto`, the default, follows the game language) and switches at once.

Sizes are in screen pixels like Item Scroller's (one layout unit is two
pixels; `configScreenScale` changes it), not in the game's GUI units. The
controls: booleans have the switch of WorldAtlas' settings with "On" / "Off"
after it; numbers with a range have a field and a slider (drag, or the wheel
over either: Shift for 10 steps); option lists show their choices as buttons
when they fit (else a button that cycles, right click backwards); hotkeys
open Item Scroller's key assignment dialog (press the keys, they are kept
when all are released, Escape cancels; right click clears). Buttons act when
pressed, the tooltip of the hovered element shows at once (the option name,
its config name and its comment), long names are cut with "...". Typing
anywhere searches ("modified" lists the changed options), Tab switches tabs.
Text fields have a caret (click, Left / Right / Home / End), Backspace /
Delete, Ctrl+A / C / X / V (the Windows clipboard), Enter to apply and Escape
to restore.

The config screen follows the Java layout with fewer tabs: All, Generic,
Colors, Info lines, Structures, Renderers, Hotkeys and Shapes. A toggle and
its hotkey share one row (switch, hotkey button, reset), as in MiniHUD.
There is a search field, reset buttons and tooltips. The language follows the game
(`auto`) or can be chosen in the screen. Hotkeys are assigned in a dialog: press
the keys and release them all (Escape cancels; right click on the button clears).
The screen dims the world behind it; the info lines are hidden while a screen
is open, and the action messages are drawn above the screens. Opening a screen
from chat closes the chat screen first (only when the game has not already
scheduled closing it: a second close would also remove the HUD screen).

`/minihud` (client side, see `/minihud help`) is a port addition for opening
the screens and changing options from chat. It is injected into the client
`CommandRegistry` as a `NotCheat` command when `AvailableCommandsPacket` is
loaded, and its outgoing `CommandRequestPacket` is intercepted locally so
`/minihud` works even in worlds with cheats off and on non-OP servers.
`.minihud ...` in chat is also accepted as a fallback (handled locally and not
sent). Some names exist both as a renderer toggle and
as a color (`blockGrid`, `debugWater`, ...): `set` / `toggle` / `get` / `reset`
use the option that accepts the value (the boolean one for `true` / `false`).

## Server mod (MiniHUD-Server)

Java MiniHUD gets server-side data from Servux. This port has its own
server mod in `server/` (LeviLamina server SDK). It shares its data code with
the client in `src/common/`, so the integrated server (single player) and a
dedicated server return the same data:

| Data | Common code | Client use |
|---|---|---|
| `stats` | `common/StatsQuery.cpp` | `data/ServerSampler` (TPS/MSPT, mob caps, entity/chunk counts, total time) |
| `target` | `common/TargetQuery.cpp` | `data/ServerTargetData` (looked-at block/entity server values, sculk warning level, weather timers) |
| `structures` | `common/StructureQuery.cpp` | `data/StructureData` (structure boxes and hardcoded spawn areas) |
| `villagers` | `common/VillagerQuery.cpp` | `render/OverlayVillagerInfo` (book offers, cure timers) |
| `villages` | `common/VillageQuery.cpp` | `render/OverlayVillages` (village bounds, POIs, dwellers, job site / bed links) |

* Channel: a LeviLamina custom packet (`common/Protocol.h`, id `minihud:data`,
  optional so unmodded peers still connect). Message type byte + JSON body.
* Handshake: the client sends `HELLO` (protocol version) after joining a
  remote server (`net/ServerLink.cpp`, up to 5 tries); the server answers
  `HELLO_ACK` with its enabled features. Without an answer the client keeps
  its client-only fallbacks (client chunks for structures, no TPS).
* The server only answers for the player's own dimension and position: target
  blocks/entities within `maxTargetDistance`, structures around the player's
  chunk up to `maxStructureRange`, villagers around the player. Requests are
  rate limited per player and type; `requireOp` limits it to operators.
* Not sent yet: generated dungeon spawner positions (they need a world
  generation hook on the server).

## Data files

* `<mod config dir>/minihud.json`: the options (MiniHUD's format: one object per tab).
* `<mod config dir>/worlds/<sp_|mp_><level name>.json`: per-world data (renderer
  positions, shapes, generated spawner positions, distance reference point).
