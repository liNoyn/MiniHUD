<p align="left">
  <a href="README.md">English</a> &nbsp;·&nbsp; <a href="README.ja.md">日本語</a>
</p>

# MiniHUD for LeviLamina

<p align="center"><img src="assets/icon.png" width="128" alt="MiniHUD for LeviLamina"></p>

**Version 0.4.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60**

masa（maruohon）的 Java 版模组 **[MiniHUD](https://github.com/maruohon/minihud)** 的非官方移植，面向 Minecraft 基岩版 26.60 的 LeviLamina 客户端。

> 非官方移植。与 Java 版 MiniHUD 的作者无关。

## 目录

1. [功能](#功能)
2. [使用方法](#使用方法)
3. [服务器端模组（MiniHUD-Server）](#服务器端模组minihud-server)
4. [构建](#构建)
5. [致谢](#致谢)
6. [许可证](#许可证)

## 功能

- **信息行**：坐标、朝向、区块 / 区域、光照等级、时间、TPS / MSPT、
  生物数量、FPS、内存、延迟、所看的方块 / 实体、方块状态，以及
  MiniHUD 的全部信息行。顺序、热键、位置、缩放与背景均可配置。
- **覆盖层**：信标范围、方块网格、光照等级（生成标记 / 数字）、
  随机刻范围、区域边界、史莱姆区块、可生成区块、
  可生成高度、刷怪笼位置、结构范围与硬编码生成区域、水泉，以及调试显示
  （碰撞箱、实体面、高度图、水位、岩浆、区块边界、光照等级）。
- **MiniHUD 1.21 新增内容**：生物群系边界、潮涌核心范围、避雷针范围、
  村民信息（图书管理员附魔书价格 / 僵尸村民治愈时间）、实体碰撞箱、支撑方块，
  以及经验、天气、速度（水平 / 垂直）、幽匿警告等级、蜜蜂数量、比较器输出、
  熔炉经验、效果、马的属性、熊猫基因、海豚干涸与铜傀儡老化等信息行。
  服务器端数值在单人游戏 / 作为房主时显示，或在装有 MiniHUD-Server 的服务器上显示。
- **山羊类型（本移植版的新增功能）**：显示所看的山羊是尖叫山羊还是普通山羊。
  在没有 MiniHUD-Server 的服务器上也可使用。
- **村庄（本移植版的新增功能）**：村庄范围、床 / 职业方块 / 集会点（钟）的 POI，
  以及村民、傀儡、猫与 POI 的数量。从村民到其认领的职业方块
  （以及可选的床）绘制连线，所看的一组会高亮显示。
- **提示框与预览**：食物、蜂巢、桶与磁石指南针信息，提示框中的物品 ID 与物品 NBT。
  按住 Shift 可预览潜影盒、末影箱与地图，绘制方式与 Java 版模组相同
  （原版容器外观，并按染料颜色着色）。`inventoryPreview` 按键（默认 Alt）
  可显示所看容器 / 实体的内容。
- **形状**：圆形 / 圆柱、方块球、消失球（128）、可消失球（32）、
  可生成球（24）等。支持渲染类型、方块对齐与层范围，形状按世界保存。
- **配置界面**：与 MiniHUD 相同的标签页，带搜索（`modified` 列出已修改的选项）、重置、
  提示框、滑杆与按键分配对话框。布局和外观与 malilib 的界面相同。
- **语言**：English、日本語、简体中文 / 繁體中文与 한국어。默认跟随游戏语言；
  可在配置界面的“Language”中切换。
- **与其他模组协作（本移植版的新增功能）**：安装 [Harness](https://github.com/liNoyn/Harness) 后，
  其他模组的 HUD 行会显示在信息行下方（可用“显示其他模组的信息行”关闭），其他模组也能查看和修改
  MiniHUD 的热键与选项。MiniHUD 不依赖 Harness。
  按下 [ModMenu](https://github.com/liNoyn/ModMenu) 或 [ModMenuBE](https://github.com/AFAlimru/ModMenuBE) 的设置按钮，会打开 MiniHUD 自己的配置界面，在标题画面也可以。
- **`/minihud` 命令**（客户端）：打开界面、查看与修改设置。
  即使在未开启作弊的世界中也可直接使用（聊天中输入 `.minihud ...` 也仍作为备用方式支持）。

与基岩版的差异以及无法移植的 Java 版独有功能，汇总在 [docs/PORTING.md](docs/PORTING.md) 中。

## 使用方法

| 操作 | 默认按键 |
|---|---|
| 打开配置界面 | `H + C` |
| 开关信息行 | `H` |
| 开关全部覆盖层 | （未分配，在配置界面中开关） |
| 形状管理器 / 形状编辑器 | （未分配） |
| 预览容器内容 | `Alt`（按住） |

每个覆盖层与信息行都可以设置自己的热键。
使用 `/minihud help` 可列出命令。

在单人游戏（或作为世界房主）时，TPS、生物数量、
生成的地牢刷怪笼与结构数据取自集成服务器。在多人游戏中，
仅使用客户端收到的数据（以及 MiniHUD-Server 发送的数据）。

## 服务器端模组（MiniHUD-Server）

面向 Bedrock Dedicated Server（LeviLamina）的模组，相当于 Java 版模组的 Servux（`server/`）。
服务器装有它时，客户端在多人游戏中也能获得以下数据：

| 数据 | 用途 |
|---|---|
| `stats` | 服务器 TPS / MSPT、生物数量、服务器实体与区块数量、世界总时间 |
| `target` | 所看方块 / 实体的服务器端数值（效果、蜜蜂数量、熔炉经验、治愈时间、熊猫基因等）、幽匿警告等级、剩余天气时间 |
| `structures` | 结构范围与硬编码生成区域（HSA） |
| `villagers` | 村民信息覆盖层（附魔书价格、治愈时间） |
| `villages` | 村庄覆盖层以及职业方块 / 床的连线 |

- 数据通过 LeviLamina 自定义数据包（`minihud:data`，可选）传输：
  只有一侧装有模组时，连接与游玩不受影响。
- 设置位于 `mods/MiniHUD-Server/config/config.json`：各功能的开关、
  仅 OP（`requireOp`）、所看目标的最大距离（`maxTargetDistance`）
  与结构的最大范围（以区块计，`maxStructureRange`）。
- 客户端的 `/minihud server` 可显示连接状态。

## 构建

需要 [xmake](https://xmake.io) 与 clang-cl（Visual Studio 2022 Build Tools）。

```powershell
xmake f -m release -y
```

```powershell
xmake
```

输出位于 `bin/MiniHUD/`。

服务器端模组是使用服务器 SDK 的独立项目：

```powershell
cd server
```

```powershell
xmake f -P . -y
```

```powershell
xmake -P .
```

输出位于 `server/bin/MiniHUD-Server/`。将该文件夹复制到服务器的 `mods/` 中。

## 致谢

- [MiniHUD](https://github.com/maruohon/minihud) by masa (maruohon) (LGPL-3.0)：本移植的 Java 版模组。功能设计、选项名称与默认值、信息行格式，以及覆盖层与形状的算法。
- [MiniHUD 1.21](https://github.com/sakura-ryoko/minihud) by sakura-ryoko 与贡献者 (LGPL-3.0)：1.21 的功能，以及此处使用的日语、中文与韩语翻译。
- [malilib](https://github.com/maruohon/malilib) by masa (maruohon) (LGPL-3.0)：配置选项模型、按键绑定机制与配置界面布局。
- 模组图标与 Java 风格界面的图标：masa 的 [MiniHUD](https://github.com/maruohon/minihud) 和 [malilib](https://github.com/maruohon/malilib)（LGPL-3.0）。
- [LeviLamina](https://github.com/LiteLDev/LeviLamina) by LiteLDev：模组加载器与构建工具。
- [Lamium](https://github.com/amatouhake/Lamium) by amatouhake (LGPL-3.0)：世界渲染方法与史莱姆区块判定。
- [BetterF3-Bedrock](https://github.com/ch1-k-mc/BetterF3-Bedrock) by ch1-k-mc (MIT)：2D HUD 绘制、GUI 界面覆盖层的方法，以及服务器采样与延迟测量的方法。
- [Item Scroller for LeviLamina](https://github.com/liNoyn/ItemScroller) (LGPL-3.0)：物品图标绘制，以及配置界面的部分代码。
- [CoralFans](https://github.com/CoralFans-Dev/CoralFans)、[trapdoor-ll](https://github.com/bedrock-dev/trapdoor-ll)、[BedrockServerClientInterface](https://github.com/OEOTYAN/BedrockServerClientInterface)、[BedrockTools](https://github.com/QYCottage/BedrockTools)、[Tessera](https://github.com/AFAlimru/Tessera)、[ModMenuBE](https://github.com/AFAlimru/ModMenuBE)、[Praxis](https://github.com/LHolo/praxis)：基岩版行为与 UI 的参考。

各项目具体使用了什么，见 [NOTICE.md](NOTICE.md)。

## 许可证

**LGPL-3.0-only**（[LICENSE](LICENSE)、[COPYING](COPYING)）。与原版 MiniHUD / malilib 相同的许可证。
取自 BetterF3-Bedrock（MIT）的代码在相关文件头中保留其 MIT 声明。
完整的归属列表见 [NOTICE.md](NOTICE.md)。

Minecraft 是 Mojang Studios 的商标。本项目与 Mojang / Microsoft 无关。
