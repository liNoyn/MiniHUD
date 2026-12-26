<p align="left">
  <a href="README.md">English</a> &nbsp;·&nbsp; <a href="README.zh-CN.md">简体中文</a>
</p>

# MiniHUD for LeviLamina

<p align="center"><img src="assets/icon.png" width="128" alt="MiniHUD for LeviLamina"></p>

**Version 0.4.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60**

masa (maruohon) 氏の Java 版 MOD **[MiniHUD](https://github.com/maruohon/minihud)** を、
Minecraft 統合版 (Bedrock Edition 26.60) の LeviLamina クライアント向けに移植したものです。

> 非公式の移植です。Java 版 MiniHUD の作者とは関係ありません。

## 目次

1. [機能](#機能)
2. [使い方](#使い方)
3. [サーバー側 MOD (MiniHUD-Server)](#サーバー側-mod-minihud-server)
4. [ビルド](#ビルド)
5. [謝辞](#謝辞)
6. [ライセンス](#ライセンス)

## 機能

- **情報行 (Info Lines)**: 座標、向き、チャンク・リージョン、明るさ、時刻、TPS/MSPT、
  モブ数、FPS、メモリ、ピング、見ているブロック・エンティティ、ブロックステートなど、
  MiniHUD の全情報行。表示順・ホットキー・位置・スケール・背景も設定できます。
- **オーバーレイ**: ビーコン範囲、ブロックグリッド、明るさレベル (湧き判定マーカー/数値)、
  ランダムティック範囲、リージョン境界、スライムチャンク、スポーン可能チャンク、
  スポーン可能な高さ、スポナー位置、構造物の範囲と固定湧き範囲、湧き水 (滝)、デバッグ表示
  (当たり判定・ソリッド面・ハイトマップ・水位・溶岩・チャンク境界・明るさ)。
- **MiniHUD 1.21 の追加機能**: バイオーム境界、コンジット範囲、避雷針範囲、
  村人情報 (司書のエンチャント本の価格/ゾンビ村人の治療時間)、エンティティの当たり判定、
  足元のブロック表示、経験値・天候・速度 (水平/垂直)・スカルク警戒レベル・ミツバチ数・
  コンパレーター出力・かまどの経験値・エフェクト・馬の能力値・パンダの遺伝子・
  イルカの乾燥時間・銅ゴーレムの酸化などの情報行。サーバー側の値はシングルプレイ/ホスト時、
  または MiniHUD-Server を入れたサーバーで表示されます。
- **ヤギの種類 (移植版の追加機能)**: 見ているヤギが叫ぶヤギか通常のヤギかを表示します。
  MiniHUD-Server のないサーバーでも使えます。
- **村 (移植版の追加機能)**: 村の範囲、ベッド・職業ブロック・集会所 (鐘) の POI、
  村人数・ゴーレム数・ネコ数・POI の使用状況の表示。村人から紐づいた職業ブロック
  (と任意でベッド) に線を引き、見ている組を強調できます。
- **ツールチップとプレビュー**: 食料・ハチの巣・バケツ・ロードストーンコンパスの情報、
  アイテム ID、アイテム NBT をツールチップに追加。シュルカーボックス・エンダーチェスト・地図の中身を
  Shift+カーソルで、Java 版と同じバニラのコンテナ風の見た目 (染料色で着色) でプレビュー。
  `inventoryPreview` キー (既定 Alt) で見ているコンテナ/エンティティの中身を表示します。
- **図形 (Shapes)**: 円/円柱、ブロック球、デスポーン球 (128)、デスポーン可能球 (32)、
  スポーン可能球 (24) など。描画タイプ、ブロックスナップ、レイヤー範囲に対応し、ワールドごとに保存されます。
- **設定画面**: MiniHUD と同じタブ構成に、検索 (`modified` で変更した項目)、リセット、
  ツールチップ、スライダー、キー割り当てダイアログ。malilib の画面と同じ配置と
  見た目です。
- **言語**: 英語、日本語、中国語 (簡体字/繁体字)、韓国語。既定ではゲームの言語に合わせ、
  設定画面の「言語」で切り替えられます。
- **他の MOD との連携 (移植版の追加機能)**: [Harness](https://github.com/liNoyn/Harness) を入れると、
  他の MOD の HUD の行を情報行の下に表示し (「他の MOD の行を表示」でオフにできます)、
  MiniHUD のホットキーと設定を他の MOD から見たり変えたりできます。Harness がなくても MiniHUD は動きます。
  [ModMenu](https://github.com/liNoyn/ModMenu) と [ModMenuBE](https://github.com/AFAlimru/ModMenuBE) の設定ボタンを押すと、MiniHUD 自身の設定画面が開きます。タイトル画面からも開けます。
- **`/minihud` コマンド** (クライアント側): 画面を開く、設定の確認と変更。
  チートが無効のワールドでもそのまま使えます（チャットでの `.minihud ...` 入力もフォールバックとして利用可能です）。

統合版との違いや、移植できなかった Java 版専用機能は [docs/PORTING.md](docs/PORTING.md) にまとめています。

## 使い方

| 操作 | デフォルト |
|---|---|
| 設定画面を開く | `H + C` |
| 情報行の表示切り替え | `H` |
| オーバーレイ全体の表示切り替え | (未割り当て、設定画面で ON/OFF) |
| 図形マネージャー / 図形エディター | (未割り当て) |
| コンテナの中身のプレビュー | `Alt` (押している間) |

各オーバーレイと情報行には、それぞれ個別にホットキーを割り当てられます。
`/minihud help` でコマンドの一覧を表示します。

シングルプレイ (またはワールドのホスト) の場合は、統合サーバーから TPS、モブ数、
生成されたダンジョンスポナー、構造物データを取得します。マルチプレイでは、
クライアントが受け取ったデータ (と MiniHUD-Server が送るデータ) の範囲で動作します。

## サーバー側 MOD (MiniHUD-Server)

Java 版の Servux に相当する、Bedrock Dedicated Server (LeviLamina) 用の MOD です (`server/`)。
サーバーに入れると、マルチプレイでも次のデータがクライアントに送られます。

| データ | 使う機能 |
|---|---|
| `stats` | サーバー TPS/MSPT、モブ数、サーバー側のエンティティ数・チャンク数、ワールドの合計時間 |
| `target` | 見ているブロック・エンティティのサーバー側の値 (エフェクト、ミツバチ数、かまどの経験値、治療時間、パンダの遺伝子など)、スカルク警戒レベル、天候の残り時間 |
| `structures` | 構造物の範囲と固定湧き範囲 (HSA) |
| `villagers` | 村人情報オーバーレイ (エンチャント本の価格、治療時間) |
| `villages` | 村オーバーレイと職業ブロック/ベッドへの線 |

- 通信は LeviLamina のカスタムパケット (`minihud:data`、オプション扱い) です。
  どちらか片方にしか MOD がない場合でも、接続や通常のプレイには影響しません。
- 設定は `mods/MiniHUD-Server/config/config.json` です。機能ごとの ON/OFF、
  OP 限定 (`requireOp`)、見ている対象の最大距離 (`maxTargetDistance`)、
  構造物の最大チャンク範囲 (`maxStructureRange`) を変えられます。
- クライアントで `/minihud server` を実行すると、接続状態を表示します。

## ビルド

[xmake](https://xmake.io) と clang-cl (Visual Studio 2022 Build Tools) が必要です。

```powershell
xmake f -m release -y
```

```powershell
xmake
```

成果物は `bin/MiniHUD/` に出力されます。

サーバー側 MOD はサーバー SDK を使う別プロジェクトです。

```powershell
cd server
```

```powershell
xmake f -P . -y
```

```powershell
xmake -P .
```

成果物は `server/bin/MiniHUD-Server/` に出力されます。BDS の `mods/` にフォルダーごとコピーしてください。

## 謝辞

- [MiniHUD](https://github.com/maruohon/minihud) by masa (maruohon) (LGPL-3.0): 移植元の Java 版 MOD。機能の設計、設定名と初期値、情報行の書式、オーバーレイと図形のアルゴリズム。
- [MiniHUD 1.21](https://github.com/sakura-ryoko/minihud) by sakura-ryoko とコントリビューター (LGPL-3.0): 1.21 の機能と、日本語・中国語・韓国語の翻訳。
- [malilib](https://github.com/maruohon/malilib) by masa (maruohon) (LGPL-3.0): 設定のモデル、キーバインドの仕組み、設定画面のレイアウト、Java 風画面のアイコン。
- MOD のアイコン: masa の [MiniHUD](https://github.com/maruohon/minihud) のアイコン (LGPL-3.0)。
- [LeviLamina](https://github.com/LiteLDev/LeviLamina) by LiteLDev: MOD ローダーとビルドツール。
- [Lamium](https://github.com/amatouhake/Lamium) by amatouhake (LGPL-3.0): ワールド描画の方法とスライムチャンクの判定。
- [BetterF3-Bedrock](https://github.com/ch1-k-mc/BetterF3-Bedrock) by ch1-k-mc (MIT): 2D HUD の描画、GUI 画面のオーバーレイ、サーバーのサンプリングとピングの方法。
- [Item Scroller for LeviLamina](https://github.com/liNoyn/ItemScroller) (LGPL-3.0): アイテムアイコンの描画、設定画面の一部。
- [CoralFans](https://github.com/CoralFans-Dev/CoralFans)、[trapdoor-ll](https://github.com/bedrock-dev/trapdoor-ll)、[BedrockServerClientInterface](https://github.com/OEOTYAN/BedrockServerClientInterface)、[BedrockTools](https://github.com/QYCottage/BedrockTools)、[Tessera](https://github.com/AFAlimru/Tessera)、[ModMenuBE](https://github.com/AFAlimru/ModMenuBE)、[Praxis](https://github.com/LHolo/praxis): 統合版の挙動と UI の参考。

各プロジェクトから何を使ったかは [NOTICE.md](NOTICE.md) を参照してください。

## ライセンス

**LGPL-3.0-only**（[LICENSE](LICENSE)、[COPYING](COPYING)）。元の MiniHUD / malilib と同じライセンスです。
BetterF3-Bedrock (MIT) から取り込んだコードは、該当ファイルのヘッダーに MIT の表示を残しています。
帰属表示の一覧は [NOTICE.md](NOTICE.md) を参照してください。

Minecraft は Mojang Studios の商標です。本プロジェクトは Mojang / Microsoft とは関係ありません。
