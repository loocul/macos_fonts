# Linux 字体可用性分级、CoreText 私有层取舍与运行时目录

[English](linux-usability.md) | **简体中文**

> 范围：以 Linux / Fontconfig 可用性为目标，对原始 639 个系统字体做分级、决定 CoreText 私有字体去留，并说明运行时字体集 `data/fonts/catalog/` 的结构。

## 1. 原始 639 个字体的 Linux 三梯度审计

1. **绝不可能用到 / 完全不可用（213 个）**：`Subsets/` 预览桩（176 个）、原版 `hvgl` `PingFangUI.ttc`（1 个）、macOS 私有框架与内部专用字体（23 个，如 `MacintoshSkeletal.otf`、`AGC.otf`、`HYCuSong-CAICT.ttf`、`pcf.otf`、`WorkflowGlyphs.ttf`、PassKit/CoreRecognition 等）、Watch `.SF Compact*` 与数字专用体（12 个）、纯点阵 `NISC18030.ttf`（1 个）。
2. **明确实用主力（157 个）**：`SF Pro`/`New York`/`SF Mono`、核心中日韩、经典西文、微软兼容、开源 `Source Code Pro`/`Lato`、`STIX Two`、`Apple Color Emoji`。
3. **可选补充/历史兼容（269 个）**：`ApplicationSupport/`（53 个）与展示手写体（21 个）、现代小语种（90 个）、Noto 古文字与民族文字（102 个）、盲文（5 个）等。

## 2. CoreText 私有回退层的保留策略

| 私有字体 | 决策 | 原因与配置策略 |
|---|---|---|
| `LastResort.otf` | **保留并沉底** | 不应屏蔽，用于在所有字体都缺字时显示方框字区提示；必须配合 `05-scan-lastresort.conf` 清空其语言标记并压低权重，确保排在 `fc-match -s` 末尾 |
| `CJKSymbolsFallback.ttc` | **保留** | CoreText 原生 CJK 标点/符号补齐层（10 face 可变） |
| `ThonburiUI.ttc` | **保留** | 现代泰文 UI 可变字重层（优于静态 `Thonburi.ttc`） |
| `DecoTypeNastaleeqUrdu.ttc` | **保留（语言受限）** | 仅在 `ur` 乌尔都语规则下前置，不污染其他阿拉伯文 |
| `AquaKana.ttc` | **移除（移入冲突隔离区）** | 老旧遗留假名匹配层，现代系统已有 `Hiragino Sans` |

## 3. 运行时目录结构（`data/fonts/catalog/` 共 640 个独立副本）

为便于随工作区迁移而无需保留外链，采用零软链独立副本结构：
- `01_Apple_UI/`（25）：`SF_Latin` (10)、`SF_Scripts` (10)、`PingFang_Variable` (1：转换版可变 `PingFangUI.ttc`)、`PingFang_Static` (1：静态 `PingFang.ttc`)、`CoreText_Special` (3：`CJKSymbolsFallback.ttc`、`DecoTypeNastaleeqUrdu.ttc`、`LastResort.otf`)
- `02_CJK/`（80）：`Chinese` (36，含 `LXGW WenKai` 6 文件及 CDN 拉取的 `Kaiti`/`Yuanti`/`Lantinghei`)、`Japanese` (27)、`Korean` (17)
- `03_Latin/`（191）：`Sans` (60)、`Serif` (49)、`Mono` (40，含 `MapleMono-NF-CN` 16 文件 + 静态 `SF-Mono-*.otf` 12 文件)、`Display_Script` (42)
- `04_World_Scripts/`（186）：`MiddleEast_Caucasian` (43)、`SouthAsia_Tibetan` (110)、`SoutheastAsia` (29)、`Indigenous_African` (4)
- `05_Historical_Noto/`（102）：全套 102 个 Noto 民族/古文字
- `06_Symbols_Math_Emoji/`（48）：`Emoji` (1)、`Math_STIX` (32)、`Symbols_Dingbats` (10)、`Braille` (5)
- `99_Disabled_Conflicts/`（8）：`AquaKana.ttc`、重复/旧版占位冲突文件（由 `00-rejects.conf` 全局拒载）
