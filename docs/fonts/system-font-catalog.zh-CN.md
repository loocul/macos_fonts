# macOS 系统字体目录整理与分类指南

[English](system-font-catalog.md) | **简体中文**

`data/fonts/provenance/macos-system/` 完整保存了 macOS 系统中的 **639 个字体文件**，横跨 **19 个目录**。本文档在不改动 `data/fonts/provenance/macos-system/` 下任何原有文件的前提下，对全部字体进行盘点、按文字体系与系统功能分类，并结合 OpenType 元数据与官方资料提供简要介绍。

> 位置说明：本文档描述的是原始系统字体快照 `data/fonts/provenance/macos-system/`；整理后供运行时使用的字体集位于 `data/fonts/catalog/`。

> [!IMPORTANT]
> **使用前必读：完整字体 vs 预览子集（Stub/Subset）**
> 1. **`FontServices.framework/.../Fonts/Subsets/` 下的 176 个文件并非完整字体**：它们仅包含 **9–166 个字形**（文件最大仅 207 KB），是 macOS「字体册（Font Book）」用于在未联网下载前展示字体名称预览的**子集占位文件**，不可直接用于常规排版。
> 2. **完整苹方字体（PingFang）的位置**：不在 `data/fonts/provenance/macos-system/Library/Fonts/` 下，而保存在 `FontServices.framework/.../Reserved/PingFangUI.ttc`（60 MB，含 32 个字面、47,102 个字形、支持可变字重）。
> 3. **应用专属与隐藏框架字体**：`ApplicationSupport/`（53 个）为供 Pages / Keynote / Numbers 等内置应用或旧文档兼容使用的**完整字体**；另有 13 个框架/应用目录存放了终端专用的 `SF Mono`、Apple Cash、开机动画、证件扫描 OCR 等特殊字体。

---

## 目录

- [一、目录结构总览](#一目录结构总览)
- [二、字体分类与简要介绍](#二字体分类与简要介绍)
  - [1. Apple 官方系统与 UI 字体](#1-apple-官方系统与-ui-字体)
  - [2. 中文字体（含简体、繁体与港澳标准）](#2-中文字体含简体繁体与港澳标准)
  - [3. 日文字体](#3-日文字体)
  - [4. 韩文字体](#4-韩文字体)
  - [5. 西文无衬线体（Latin Sans-Serif）](#5-西文无衬线体latin-sans-serif)
  - [6. 西文衬线体与粗衬线体（Latin Serif & Slab Serif）](#6-西文衬线体与粗衬线体latin-serif--slab-serif)
  - [7. 等宽与编程字体（Monospace & Coding）](#7-等宽与编程字体monospace--coding)
  - [8. 手写体、书法体与艺术展示体（Script, Handwriting & Display）](#8-手写体书法体与艺术展示体script-handwriting--display)
  - [9. 中东、闪米特与高加索文字（阿拉伯、波斯/乌尔都、希伯来、亚美尼亚、格鲁吉亚）](#9-中东闪米特与高加索文字阿拉伯波斯乌尔都希伯来亚美尼亚格鲁吉亚)
  - [10. 南亚文字（印度系文字与藏文）](#10-南亚文字印度系文字与藏文)
  - [11. 东南亚文字（泰文、缅甸文、高棉文、老挝文、越南喃字）](#11-东南亚文字泰文缅甸文高棉文老挝文越南喃字)
  - [12. 世界民族、原住民与历史古文字（含 Noto 102 款小语种全集）](#12-世界民族原住民与历史古文字含-noto-102-款小语种全集)
  - [13. 符号、数学、Emoji、盲文与装饰字体](#13-符号数学emoji盲文与装饰字体)
  - [14. 系统私有框架与特殊用途隐藏字体](#14-系统私有框架与特殊用途隐藏字体)

---

## 一、目录结构总览

| 序号 | 目录路径（相对仓库根目录） | 文件数 | 状态说明 | 主要用途 |
|---:|---|---:|---|---|
| 1 | `data/fonts/provenance/macos-system/Library/Fonts/` | 80 | 完整系统字体 | macOS 核心 UI、SF 全系、经典西文、中日韩基础字体、Emoji 与多语种核心字库 |
| 2 | `data/fonts/provenance/macos-system/Library/Fonts/Supplemental/` | 289 | 完整补充字体 | 经典西文、微软核心字体、STIX 数学字体（32 个）、Noto 小语种/古文字（102 个）等 |
| 3 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/` | 1 | 完整可变字体 | `PingFangUI.ttc`，系统级苹方中/日文 UI 与正文核心字库 |
| 4 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/ApplicationSupport/` | 53 | 完整支持字体 | 供 Apple iWork（Pages/Keynote/Numbers）及旧版文档兼容调用的专属字体 |
| 5 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/Subsets/` | 176 | **预览子集占位** | 仅含少量字形用于字体册名称预览，实际使用需通过字体册按需下载 |
| 6 | `data/fonts/provenance/macos-system/Applications/Utilities/Terminal.app/Contents/Resources/Fonts/` | 14 | 完整字体 | 终端应用内置的 SF Mono（12 个静态字重 + 2 个终端可变字体） |
| 7 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/PassKitUIFoundation.framework/Versions/A/Resources/` | 6 | 完整/专用字体 | Apple Cash 卡面与 Apple Pay 界面字体 |
| 8 | `data/fonts/provenance/macos-system/Library/Frameworks/Ruby.framework/Versions/2.6/usr/lib/ruby/2.6.0/rdoc/generator/template/darkfish/fonts/` | 6 | 完整开源字体 | Ruby RDoc Darkfish 文档模板自带的 Lato 与 Source Code Pro |
| 9 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/Slideshows.framework/Versions/A/Resources/Content/Fonts/` | 3 | 完整字体 | 「照片」幻灯片主题内置字体 |
| 10 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/CoreRecognition.framework/Versions/A/Resources/Fonts/` | 2 | 专用字体 | 相机识别礼品卡/银行卡 OCR 与卡号脱敏字体 |
| 11 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/AgentCanvasUICore.framework/Versions/A/Resources/` | 1 | 完整可变字体 | `ADTGaramond.ttf`（2026 Apple 定制可变 Garamond） |
| 12 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/SetupAssistantSupportUI.framework/Versions/A/Resources/` | 1 | 专用矢量字体 | `MacintoshSkeletal.otf`（开机「hello / 你好」手写动画骨架字体） |
| 13 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/AppleMediaServicesUI.framework/Versions/A/Resources/` | 1 | 专用子集字体 | `AGC.otf`（Apple Gift Card 金额数字专用字体） |
| 14 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/DeviceRegulatoryInfo.framework/Versions/A/Resources/` | 1 | 专用子集字体 | `HYCuSong-CAICT.ttf`（中国信通院监管进网许可信息显示） |
| 15 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/VoiceShortcutClient.framework/Versions/A/Resources/` | 1 | 专用图标字体 | `WorkflowGlyphs.ttf`（快捷指令图标字形） |
| 16 | `data/fonts/provenance/macos-system/Library/Frameworks/MapKit.framework/Versions/A/Resources/` | 1 | 专用子集字体 | `pcf.otf`（Apple 地图路标/交通标志字符子集） |
| 17 | `data/fonts/provenance/macos-system/Library/Frameworks/MediaToolbox.framework/Versions/A/Resources/` | 1 | 专用符号字体 | `SFSymbolsNeededByCoreMedia-Semibold.ttf`（媒体播放控件所需的 5 个 SF Symbols） |
| 18 | `data/fonts/provenance/macos-system/Library/QuickLook/iWork.qlgenerator/Contents/Frameworks/TSText.framework/Versions/A/Resources/` | 1 | 专用符号字体 | `invisible_glyphs.ttf`（iWork 快速查看中的不可见控制符/数字占位） |
| 19 | `data/fonts/provenance/macos-system/iOSSupport/data/fonts/provenance/macos-system/Library/PrivateFrameworks/UIKitCore.framework/Versions/A/Resources/` | 1 | 专用可变字体 | `SFProRoundedStatusBar.ttf`（Mac Catalyst / iOS 状态栏圆体数字与时间） |
| **合计** | **19 个目录** | **639** | — | — |

> 注：文件名 `Bodoni Ornaments.ttf` 同时存在于 `Supplemental/` 与 `ApplicationSupport/` 两处（其余 637 个文件名全局唯一）。

---

## 二、字体分类与简要介绍

下文中的来源目录采用简写标记：
- `[Core]` = `data/fonts/provenance/macos-system/Library/Fonts/`
- `[Supp]` = `data/fonts/provenance/macos-system/Library/Fonts/Supplemental/`
- `[Reserved]` = `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/`
- `[AppSup]` = `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/ApplicationSupport/`
- `[Subset]` = `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/Subsets/`
- `[Terminal]` = `data/fonts/provenance/macos-system/Applications/Utilities/Terminal.app/Contents/Resources/Fonts/`
- 其余框架字体以完整或短路径注明。

---

### 1. Apple 官方系统与 UI 字体

Apple 原创设计或深度定制的系统级 UI、数字时钟及基础界面字体（多为隐藏家族名 `.SF*` 或系统内部调用）。

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **San Francisco Pro (SF NS)** | `[Core]` `SFNS.ttf`, `SFNSItalic.ttf` | 完整·可变 | macOS 现行主力系统界面字体（新人文主义无衬线体），支持字重、视觉尺寸等可变轴。 |
| **SF Pro Rounded (SF NS Rounded)** | `[Core]` `SFNSRounded.ttf` | 完整·可变 | San Francisco 的圆角变体，柔和现代，常用于图标标注、大标题与友好型 UI 元素。 |
| **SF NS Mono** | `[Core]` `SFNSMono.ttf`, `SFNSMonoItalic.ttf` | 完整·可变 | SF 家族的等宽版本，用于 Xcode、系统日志与界面中的等宽数据排版。 |
| **SF Compact / Rounded** | `[Core]` `SFCompact.ttf`, `SFCompactItalic.ttf`, `SFCompactRounded.ttf` | 完整·可变 | 为 watchOS 等小屏幕高密度场景优化的紧凑版 San Francisco，收窄字腔提升小字号辨识度。 |
| **SF Camera** | `[Core]` `SFCamera.ttf` | 完整·可变 | 相机界面与取景器专用无衬线字体，强调在复杂背景下的高对比度与可读性。 |
| **New York** | `[Core]` `NewYork.ttf`, `NewYorkItalic.ttf` | 完整·可变 | Apple 设计的现代过渡型衬线字体，与 SF Pro 配套用于长文阅读（如 Apple Books、新闻排版）。 |
| **ADT Numeric / SF Numeric** | `[Core]` `ADTNumeric.ttc` | 完整·可变 | 含 12 个内部数字家族（`.SF Numeric`、`.New York Numeric`、`.SF Rail Numeric`、`.ADT Slab Numeric` 等），用于锁屏大时钟与表盘数字。 |
| **Lucida Grande** | `[Core]` `LucidaGrande.ttc` | 完整（4 字面） | Kris Holmes 与 Charles Bigelow 设计；Mac OS X 10.0–10.9 时代的经典系统 UI 字体，字距宽松、清晰度极高。 |
| **Geneva** | `[Core]` `Geneva.ttf` | 完整 | Susan Kare 于初代 Macintosh 设计的经典无衬线系统字体，早期 macOS Finder 与界面核心字体之一。 |
| **Helvetica / Helvetica Neue** | `[Core]` `Helvetica.ttc`, `HelveticaNeue.ttc` | 完整（6 / 14 字面） | Max Miedinger 与 Eduard Hoffmann 设计的瑞士国际主义无衬线传奇；OS X Yosemite/El Capitan 时代曾作为系统 UI 字体。 |

---

### 2. 中文字体（含简体、繁体与港澳标准）

#### 2.1 完整可用中文字体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **苹方（PingFang SC / TC / HK / MO）** | `[Reserved]` `PingFangUI.ttc` | 完整·可变 | 2015 年起苹果系统默认中文无衬线 UI 字体（32 个字面、47,102 字形），覆盖简体、繁中（台）、香港、澳门及日文/Watch 变体。 |
| **冬青黑体简体中文（Hiragino Sans GB）** | `[Core]` `Hiragino Sans GB.ttc` | 完整（4 字面） | 日本 SCREEN / 字游工房设计，macOS 最早内置的高品质现代简体黑体（W3/W6），中宫饱满、排版优雅，深受设计师喜爱。 |
| **华文黑体（Heiti SC / TC）** | `[Core]` `STHeiti Light.ttc`, `STHeiti Medium.ttc` | 完整 | 常州华文（SinoType）出品，苹果在苹方推出前的默认中文黑体，包含简繁体细/中两个字重，字形逾 5 万个。 |
| **华文宋体（Songti SC / TC / STSong）** | `[Supp]` `Songti.ttc` | 完整（7 字面） | 经典中文衬线宋体，包含简体、繁体多个字重，常用于公文、出版及传统中文正文排版。 |
| **兰亭黑-繁（Lantinghei TC Extralight）** | `[AppSup]` `LantingheiTC-Extralight.ttf` | 完整（18,709 字形） | 方正字库与苹果合作推出的现代纤细黑体，供 iWork 等应用直接调用的完整繁体极细体。 |
| **GB18030 点阵字库（GB18030 Bitmap）** | `[Supp]` `NISC18030.ttf` | 完整（27,542 字形） | 中国国家强制标准 GB18030 的全字符集内嵌位图字库，确保罕见汉字及生僻字在系统中的基本兜底显示。 |

#### 2.2 中文字体预览子集（`Subsets/`，需联网下载完整版）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **冬青黑体繁体中文（Hiragino Sans TC）** | `[Subset]` `Hiragino Sans TC.ttc` | 预览子集（12 字形） | SCREEN / 字游工房出品的繁体中文黑体，线条现代均衡。 |
| **兰亭黑（Lantinghei SC / TC）** | `[Subset]` `Lantinghei.ttc` | 预览子集（14 字形） | 源自方正兰亭黑，现代黑体风格，曾大量用于 Keynote 演示主题。 |
| **圆体（Yuanti SC / TC）** | `[Subset]` `Yuanti.ttc` | 预览子集（25 字形） | 华康/苹果合作风格圆体，笔画末端圆润亲和，适合标题与儿童/轻快设计。 |
| **楷体（Kaiti SC / TC / STKaiti）** | `[Subset]` `Kaiti.ttc` | 预览子集（25 字形） | 经典中文手写楷书体，端庄秀丽，广泛用于引文、古诗词及教育场景。 |
| **标楷体（BiauKaiHK / BiauKaiTC）** | `[Subset]` `BiauKai.ttc` | 预览子集（13 字形） | 华康科技（DynaComware）与苹果设计的香港/台湾标准教育楷书体。 |
| **行楷（Xingkai SC / TC）** | `[Subset]` `Xingkai.ttc` | 预览子集（25 字形） | 兼顾楷书结构与行书连笔流动感的书法体，常用于中式标题与海报。 |
| **隶变（Libian SC / TC）** | `[Subset]` `Libian.ttc` | 预览子集（25 字形） | 带有现代平面设计装饰感的隶书变体，适合广告标题与包装。 |
| **报隶（Baoli SC / TC）** | `[Subset]` `Baoli.ttc` | 预览子集（25 字形） | 源自早期报纸标题的传统厚重隶书风格，古朴庄重。 |
| **魏碑（Weibei SC / TC）** | `[Subset]` `WeibeiSC-Bold.otf`, `WeibeiTC-Bold.otf` | 预览子集（13 / 12 字形） | 文鼎科技（Arphic）设计，融合北魏碑刻刀锋感与厚重粗体结构，极具视觉冲击力。 |
| **手札体（Hannotate SC / TC）** | `[Subset]` `Hannotate.ttc` | 预览子集（25 字形） | 华康设计的手写便签风格字体，自然随性、富有生活气息。 |
| **翩翩体（Hanzipen SC / TC）** | `[Subset]` `Hanzipen.ttc` | 预览子集（25 字形） | 华康设计的灵动圆珠笔手写体，轻盈活泼，适合贺卡与轻松文案。 |
| **娃娃体（Wawati SC / TC）** | `[Subset]` `WawaSC-Regular.otf`, `WawaTC-Regular.otf` | 预览子集（14 / 12 字形） | 华康经典卡通趣味字体，笔画稚拙可爱。 |
| **雅痞（Yuppy SC / TC）** | `[Subset]` `YuppySC-Regular.otf`, `YuppyTC-Regular.otf` | 预览子集（14 / 12 字形） | 蒙纳（Monotype）出品的都市时尚手写变体黑体，字形活泼跳脱。 |
| **凌慧体（LingWai SC / TC）** | `[Subset]` `LingWaiSC-Medium.otf`, `LingWaiTC-Medium.otf` | 预览子集（14 / 12 字形） | 兼具毛笔笔意与现代简练美感的休闲手写体。 |
| **简宋（SimSong）** | `[Subset]` `SimSong.ttc` | 预览子集（14 字形） | 华康出品的传统宋体（Regular / Bold），风格严谨端正。 |
| **华文经典早期字体** | `[Subset]` `华文仿宋.ttf`, `华文黑体.ttf`, `华文细黑.ttf`, `Hei.ttf`, `Kai.ttf` | 预览子集（14 字形） | 早年 macOS 系统保留的华文仿宋、黑体、细黑及早期简体黑/楷体兼容文件。 |
| **早期繁体标准字体** | `[Subset]` `儷黑 Pro.ttf`, `儷宋 Pro.ttf`, `Apple LiGothic Medium.ttf`, `Apple LiSung Light.ttf` | 预览子集（12 字形） | OS X 早期台湾繁体默认黑体（LiHei Pro / Apple LiGothic）与明体（LiSong Pro / Apple LiSung）。 |

---

### 3. 日文字体

#### 3.1 完整可用日文字体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **冬青黑体（Hiragino Sans / Kaku Gothic）W0–W9** | `[Core]` `ヒラギノ角ゴシック W0.ttc`, `ヒラギノ角ゴシック W1.ttc`, `ヒラギノ角ゴシック W2.ttc`, `ヒラギノ角ゴシック W3.ttc`, `ヒラギノ角ゴシック W4.ttc`, `ヒラギノ角ゴシック W5.ttc`, `ヒラギノ角ゴシック W6.ttc`, `ヒラギノ角ゴシック W7.ttc`, `ヒラギノ角ゴシック W8.ttc`, `ヒラギノ角ゴシック W9.ttc` | 完整（10 个文件） | SCREEN 与字游工房（JIYUKOBO）联手打造的日文无衬线旗舰，覆盖 W0（极细）到 W9（特粗）全 10 档字重，是 macOS 日文 UI 与日本平面设计的行业标准。 |
| **冬青明朝（Hiragino Mincho ProN）** | `[Core]` `ヒラギノ明朝 ProN.ttc` | 完整 | 高品质日文衬线明朝体，假名优雅锐利，与冬青黑体齐名，常用于书籍与高级视觉设计。 |
| **冬青圆体（Hiragino Maru Gothic ProN W4）** | `[Core]` `ヒラギノ丸ゴ ProN W4.ttc` | 完整 | 冬青家族的圆角无衬线体（W4 字重），兼具现代几何感与柔和亲切感。 |
| **Aqua Kana（.Aqua かな）** | `[Core]` `AquaKana.ttc` | 完整（20,815 字形） | 字游工房为 macOS 系统底层日文排版搭配的专用假名回退/界面字体。 |

#### 3.2 日文字体预览子集（`Subsets/`）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **游黑体（YuGothic）** | `[Subset]` `Yu Gothic Bold.otf`, `Yu Gothic Medium.otf` | 预览子集（9 字形） | 字游工房鸟海修主导设计，被 macOS 与 Windows 共同采纳的现代标准日文黑体，适合长篇屏幕阅读。 |
| **游明朝体（YuMincho / +36p Kana）** | `[Subset]` `YuMincho.ttc` | 预览子集（17 字形） | 字游工房专为大段文学作品排版设计的现代明朝体，假名略微收小以提升行间呼吸感。 |
| **游教科书体（YuKyokasho / Yoko）** | `[Subset]` `Kyokasho.ttc` | 预览子集（17 字形） | 字游工房出品的日文教科书体（含横排专用变体），还原规范手写笔顺与起收笔。 |
| **凸版文久黑体 / 明朝 / 标题体** | `[Subset]` `ToppanBunkyuGothicPr6N.ttc`, `ToppanBunkyuMidashiGothicStdN-ExtraBold.otf`, `ToppanBunkyuMinchoPr6N-Regular.otf`, `ToppanBunkyuMidashiMinchoStdN-ExtraBold.otf` | 预览子集（9 字形） | 凸版印刷（Toppan）委托字游工房研发的新一代出版字体家族，涵盖正文与特粗标题（見出し）变体。 |
| **筑紫 A/B 丸ゴシック** | `[Subset]` `TsukushiAMaruGothic.ttc`, `TsukushiBMaruGothic.ttc` | 预览子集（9 字形） | Fontworks（藤田重信）名作；A 版走经典柔和路线，B 版带复古活字韵味，假名极富个性。 |
| **Klee（クレー）** | `[Subset]` `Klee.ttc` | 预览子集（9 字形） | Fontworks 出品，融合硬笔手写体与教科书体特征，非常适合手账、字幕与轻松正文。 |
| **BIZ UD 黑体 / 明朝** | `[Subset]` `BIZ_UDGothic_stub.ttc`, `BIZ_UDMincho-regular_stub.ttf` | 预览子集（9 字形） | 森泽（Morisawa）基于通用设计（UD）理念开发的商务文档字体，极大化汉字与数字的易读性。 |
| **Osaka / Osaka Mono** | `[Subset]` `Osaka.ttf`, `OsakaMono.ttf` | 预览子集（9 字形） | 经典 Mac OS 9 时代的日文黑体及等宽字体（包含日本程序员怀旧的等宽编码版本）。 |

---

### 4. 韩文字体

#### 4.1 完整可用韩文字体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Apple SD Gothic Neo** | `[Core]` `AppleSDGothicNeo.ttc` | 完整（18 字面） | 韩国 Sandoll 设计，现代感极强的韩文无衬线主力系统字体，包含多达 9 档字重（Thin 至 Heavy）的对称式 UI 排版。 |
| **AppleGothic** | `[Supp]` `AppleGothic.ttf` | 完整（19,810 字形） | 早期经典 Mac OS X 默认韩文无衬线黑体，保留用于历史文档兼容。 |
| **AppleMyungjo** | `[Supp]` `AppleMyungjo.ttf` | 完整（19,745 字形） | 经典 Mac 韩文明朝（衬线）体，用于传统出版与正式文档兼容。 |

#### 4.2 韩文字体预览子集（`Subsets/`）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **外卖的民族系列（BM Fonts）** | `[Subset]` `BMDoHyeon-Regular.otf`, `BMHanna11yrs-Regular.otf`, `BMHannaAir-Regular.otf`, `BMHannaPro-Regular.otf`, `BMJua-Regular.otf`, `BMKirangHaerang-Regular.otf`, `BMYeongSung-Regular.otf` | 预览子集（13–14 字形） | 韩国 Woowa Brothers 与 Sandoll 联合发布的知名免费商用标题字库（道贤体、汉娜体 11 岁/Air/Pro、周雅体、起朗海朗体、延星体），在韩文海报与综艺字幕中出镜率极高。 |
| **Nanum 分享系列（나눔글꼴）** | `[Subset]` `NanumGothic.ttc`, `NanumMyeongjo.ttc`, `NanumScript.ttc` | 预览子集（13 字形） | 韩国 NHN（Naver）出品的国民级开源韩文字体，包含高丽黑体、明朝体及毛笔/钢笔手写体（Brush / Pen Script）。 |
| **韩国传统与标题兼容字体** | `[Subset]` `Gungseouche.ttf`, `HeadlineA.ttf`, `PCmyoungjo.ttf`, `Pilgiche.ttf` | 预览子集（13 字形） | 分别对应传统宫书体（GungSeo）、粗黑标题体（HeadLineA）、经典 PC 明朝（PCMyungjo）与笔记手写体（PilGi）。 |

---

### 5. 西文无衬线体（Latin Sans-Serif）

#### 5.1 核心与补充目录完整无衬线体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Avenir / Avenir Next / Condensed** | `[Core]` `Avenir.ttc`, `Avenir Next.ttc`, `Avenir Next Condensed.ttc` | 完整（各 12 字面） | Adrian Frutiger 名作（Next 版由小林章联合优化）；兼顾几何美感与人文温润，是苹果 Maps、Pages 及现代商业设计的常客。 |
| **Optima** | `[Core]` `Optima.ttc` | 完整（5 字面） | Hermann Zapf 设计的无衬线奇葩，融入古典罗马碑铭的粗细笔锋变化（无衬线但有衬线体气质），优雅高贵。 |
| **Arial 系列** | `[Supp]` `Arial.ttf`, `Arial Bold.ttf`, `Arial Italic.ttf`, `Arial Bold Italic.ttf`, `Arial Black.ttf`, `Arial Narrow.ttf`, `Arial Narrow Bold.ttf`, `Arial Narrow Italic.ttf`, `Arial Narrow Bold Italic.ttf`, `Arial Rounded Bold.ttf`, `Arial Unicode.ttf` | 完整 | Robin Nicholas 与 Patricia Saunders 为 Monotype 设计；跨平台兼容基石。注：`Arial Unicode.ttf` 含 50,377 字形，曾是史上覆盖 Unicode 最广的泛文种字体。 |
| **Futura** | `[Supp]` `Futura.ttc` | 完整（5 字面） | Paul Renner 1927 年包豪斯风格几何无衬线代表作，全圆弧与锐利三角形构成，极富现代与未来感。 |
| **Gill Sans** | `[Supp]` `GillSans.ttc` | 完整（9 字面） | Eric Gill 1928 年设计的人文主义无衬线经典，伦敦地铁及 BBC 的历史标志性字体。 |
| **DIN Alternate / Condensed** | `[Supp]` `DIN Alternate Bold.ttf`, `DIN Condensed Bold.ttf` | 完整 | 源于德国工业标准（DIN 1451）的冷峻工业风格无衬线，特别适合数字报表、运动海报与紧凑大标题。 |
| **Impact** | `[Supp]` `Impact.ttf` | 完整 | Geoffrey Lee 1965 年设计，字怀极窄、笔画极粗，专为强视觉冲击力标题而生（也是互联网 Meme 常用字）。 |
| **PT Sans / Caption / Narrow** | `[Supp]` `PTSans.ttc` | 完整（8 字面） | ParaType 为俄罗斯联邦多语种设计的人文主义无衬线开源名作，西里尔文与拉丁文同步高度优化。 |
| **Seravek** | `[Supp]` `Seravek.ttc` | 完整（10 字面） | Eric Olson（Process Type Foundry）设计，低对比、克制而现代的界面与编辑排版无衬线体（Apple Books 内置选项之一）。 |
| **Skia** | `[Supp]` `Skia.ttf` | 完整·可变 | Matthew Carter 为苹果 QuickDraw GX 研发的首批可变形（Multiple Master / Variable）无衬线字体，灵感源自古希腊碑刻。 |
| **Tahoma / Verdana** | `[Supp]` `Tahoma.ttf`, `Tahoma Bold.ttf`, `Verdana.ttf`, `Verdana Bold.ttf`, `Verdana Italic.ttf`, `Verdana Bold Italic.ttf` | 完整 | Matthew Carter 为微软打造的经典高辨识度屏幕阅读字体，x 字高大、字距宽松，是 Web 1.0 时代网页基石。 |
| **Trebuchet MS** | `[Supp]` `Trebuchet MS.ttf`, `Trebuchet MS Bold.ttf`, `Trebuchet MS Italic.ttf`, `Trebuchet MS Bold Italic.ttf` | 完整 | Vincent Connare 1996 年为微软设计的人文主义无衬线，带有略微活泼的字尾细节。 |
| **Microsoft Sans Serif** | `[Supp]` `Microsoft Sans Serif.ttf` | 完整（3,053 字形） | 微软为跨平台文档兼容提供的传统系统无衬线字体（支持多语言扩展字符）。 |

#### 5.2 应用与框架自带完整无衬线体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Druk / Text / Wide** | `[AppSup]` `Druk.ttc` | 完整（1,178 字形） | Commercial Type（Berton Hasebe）代表作，极度压缩或极度加宽的展示型无衬线家族，时尚杂志与 Keynote 高端模版最爱。 |
| **Carlito** | `[AppSup]` `Carlito.ttc` | 完整（4 字面） | Łukasz Dziedzic 设计，与微软 Calibri 度量完全兼容（Metric-compatible）的开源人文无衬线体，保障 Office 文档导入排版不走样。 |
| **Century Gothic** | `[AppSup]` `CenturyGothic.ttc` | 完整（4 字面） | Monotype 出品，几何圆润度极高的展示与标题用无衬线，气质接近 Futura 但 x 字高更大。 |
| **Tw Cen MT（Twentieth Century）** | `[AppSup]` `TwentiethCentury.ttc` | 完整（4 字面） | Sol Hess 设计的经典美国几何无衬线体，常用于现代商务简报。 |
| **Stone Sans / Sem** | `[AppSup]` `Stone Sans.ttc` | 完整（4 字面） | Sumner Stone（ITC）设计的兼具人文韵味与无衬线清晰度的全能家族（含半衬线 Sem 变体）。 |
| **Forgotten Futurist** | `[AppSup]` `ForgottenFuturist.ttc` | 完整（4 字面） | Ray Larabie（Typodermic）设计的干净利落的未来主义无衬线体，常用于科技感 Keynote 模板。 |
| **Scheme** | `[AppSup]` `SchemeBold.otf` | 完整 | Ray Larabie 设计的略带圆润与机械拐角的现代几何无衬线粗体。 |
| **Asphalt** | `[AppSup]` `AsphaltMedium.otf` | 完整 | Gareth Hague（Alias）设计，紧凑厚实、具有当代街道标识气质的无衬线展示体。 |
| **Journal Sans New** | `[AppSup]` `JournalSansInline.otf` | 完整（2,047 字形） | ParaType 设计（带有内嵌线雕 Inline 效果），在保留杂志无衬线结构的同时增加装饰线条层次。 |
| **Coolvetica** | `Slideshows.framework/.../Fonts/Coolvetica.ttf` | 完整 | Ray Larabie 受 1970 年代美式复古标题启发设计的紧凑圆润无衬线体（类似紧密字距版的 Helvetica）。 |
| **Proxima Nova（Bold）** | `Slideshows.framework/.../Fonts/Proxima Nova Bold.ttf` | 完整 | Mark Simonson 设计的现代几何+人文融合无衬线，在互联网界面与媒体设计中风靡十余年。 |
| **Lato（Light / Regular）** | `Ruby.framework/.../darkfish/fonts/` `Lato-Light.ttf`, `Lato-LightItalic.ttf`, `Lato-Regular.ttf`, `Lato-RegularItalic.ttf` | 完整 | Łukasz Dziedzic 设计的温润人文无衬线体，随 Ruby RDoc 模板附带。 |
| **Source Sans 3（Italic）** | `PassKitUIFoundation.framework/.../SourceSans3-Italic.ttf` | 完整 | Adobe Paul D. Hunt 设计的著名开源 UI 无衬线斜体，用于 PassKit 界面辅助文本。 |

#### 5.3 西文无衬线预览子集（`Subsets/`）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Founders Grotesk 系列** | `[Subset]` `FoundersGrotesk.ttc`, `FoundersGroteskCondensed.ttc`, `FoundersGroteskText.ttc` | 预览子集（15 字形） | 新西兰 Klim Type Foundry（Kris Sowersby）名作，向 19 世纪晚期英美 Grotesque 经典致敬，兼具历史质感与当代锐度。 |
| **Graphik / Graphik Compact** | `[Subset]` `Graphik.ttc`, `GraphikCompact.ttc` | 预览子集（15 字形） | Commercial Type（Christian Schwartz）设计，极简、百搭的瑞士风格现代无衬线，广泛用于品牌识别与界面。 |
| **Proxima Nova** | `[Subset]` `ProximaNova.ttc` | 预览子集（15 字形） | Mark Simonson 打造的现代最受欢迎全能无衬线字体全家族版本。 |

---

### 6. 西文衬线体与粗衬线体（Latin Serif & Slab Serif）

#### 6.1 核心与补充目录完整衬线体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Palatino** | `[Core]` `Palatino.ttc` | 完整（4 字面） | Hermann Zapf 1949 年受文艺复兴人文书体启发设计的典雅老派衬线体，经典长文排版首选。 |
| **Times / Times New Roman** | `[Core]` `Times.ttc`；`[Supp]` `Times New Roman.ttf`, `Times New Roman Bold.ttf`, `Times New Roman Italic.ttf`, `Times New Roman Bold Italic.ttf` | 完整 | Stanley Morison 为英国《泰晤士报》设计的历史上最著名的报纸衬线体；`Times.ttc` 为苹果经典版，后者为微软/Monotype 标准版。 |
| **Baskerville** | `[Supp]` `Baskerville.ttc` | 完整（6 字面） | 18 世纪英国 John Baskerville 设计的过渡型衬线巅峰，高贵典雅，常见于高端出版与品牌。 |
| **Georgia** | `[Supp]` `Georgia.ttf`, `Georgia Bold.ttf`, `Georgia Italic.ttf`, `Georgia Bold Italic.ttf` | 完整 | Matthew Carter 为微软屏幕阅读专门打造的过渡衬线体，x 字高大、衬线稳重，网页阅读感极佳。 |
| **Didot / Bodoni 72** | `[Supp]` `Didot.ttc`, `Bodoni 72.ttc`, `Bodoni 72 OS.ttc`, `Bodoni 72 Smallcaps Book.ttf` | 完整 | 18 世纪末现代派衬线（Modern / Didone）两大代表，极强粗细对比与平直发丝衬线，时尚杂志（如《Vogue》）的标志性字体。 |
| **Big Caslon** | `[Supp]` `BigCaslon.ttf` | 完整 | Matthew Carter 基于威廉·卡斯隆字体复刻的展示标题版，极具历史感与书卷气。 |
| **Hoefler Text** | `[Supp]` `Hoefler Text.ttc` | 完整（4 字面） | Jonathan Hoefler 为苹果设计的多功能经典旧体衬线体，支持丰富连字与小型大写字母（Small Caps），苹果早期系统标志字体。 |
| **Cochin** | `[Supp]` `Cochin.ttc` | 完整（4 字面） | 源自 18 世纪法国铜版雕刻风格的精致衬线，升部较高、x 字高较小，典雅复古。 |
| **Charter** | `[Supp]` `Charter.ttc` | 完整（6 字面） | Matthew Carter 1987 年为早期低分辨率激光打印机设计的强韧衬线体，如今在屏幕长文阅读中依然表现极佳。 |
| **Iowan Old Style** | `[Supp]` `Iowan Old Style.ttc` | 完整（4 字面） | John Downer（Bitstream）设计，Apple Books 内置经典正文衬线，字怀宽敞、结构清晰。 |
| **Athelas** | `[Supp]` `Athelas.ttc` | 完整（4 字面） | TypeTogether 设计，专为文学作品与长篇阅读打造的温暖典雅现代旧体衬线。 |
| **Marion** | `[Supp]` `Marion.ttc` | 完整（3 字面） | Ray Larabie 设计，略带锐利刻痕的现代衬线体。 |
| **PT Serif / Caption** | `[Supp]` `PTSerif.ttc`, `PTSerifCaption.ttc` | 完整（4 / 2 字面） | ParaType 出品的与 PT Sans 配套的跨语种衬线体（Caption 专为极小字号优化）。 |
| **Rockwell** | `[Supp]` `Rockwell.ttc` | 完整（4 字面） | Monotype 1934 年出品的几何粗衬线（Slab Serif）经典，笔画等宽有力，常用于海报与硬朗风格标题。 |
| **Superclarendon** | `[Supp]` `SuperClarendon.ttc` | 完整（12 字面） | Ray Larabie 打造的庞大现代粗衬线（Clarendon）家族，自带括号衬线与 6 档字重，兼具复古与现代感。 |
| **American Typewriter** | `[Supp]` `AmericanTypewriter.ttc` | 完整（6 字面） | 1974 年 ITC 推出的著名打字机风格比例衬线体（非等宽），著名「I ♥ NY」标志用字。 |
| **Kefa III** | `[Supp]` `KefaIII.ttf` | 完整·可变 | Black[Foundry]（Jérémie Hornus、Gaëtan Baehr）重新设计的可变粗衬线字体，融合拉丁手写与埃塞俄比亚字母特征（替代旧版 `Kefa.ttc`）。 |

#### 6.2 应用与框架自带完整衬线体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Garamond** | `[AppSup]` `Garamond.ttc` | 完整（4 字面） | 致敬 16 世纪法国印刷大师 Claude Garamond 的经典旧体衬线，文艺优雅，是图书排版界最负盛名的字体之一。 |
| **Book Antiqua** | `[AppSup]` `BookAntiqua.ttc` | 完整（4 字面） | Monotype 基于 Hermann Zapf 的 Palatino 开发的文档兼容衬线体，常见于 Word 与 Pages。 |
| **Bookman Old Style** | `[AppSup]` `BookmanOldStyle.ttc` | 完整（4 字面） | 19 世纪晚期苏格兰老牌衬线复刻，字符宽阔饱满、可读性极强。 |
| **Century Schoolbook** | `[AppSup]` `CenturySchoolbook.ttc` | 完整（4 字面） | Morris Fuller Benton 1919 年专门为美国小学教科书设计的经典易读衬线，也是美国最高法院判决书用字。 |
| **Bodoni SvtyTwo (ITC TT)** | `[AppSup]` `Bodoni SvtyTwo.ttc`, `Bodoni SvtyTwo OS.ttc`, `Bodoni SvtyTwo SC Book.ttf` | 完整 | ITC 版本的 Bodoni 72 家族（标准、Oldstyle 数字版及小型大写字母版），供 iWork 使用。 |
| **Fakt Slab Stencil Pro** | `[AppSup]` `FaktSlabStencilPro-medium.otf` | 完整（2,548 字形） | OurType（Thomas Thiemich）设计，结合粗衬线与模板镂空（Stencil）效果，工业设计感极强。 |
| **The Hand Serif** | `[AppSup]` `TheHandSerif-semibold.otf` | 完整（1,805 字形） | Julien Saurin & Fanny Coulez 设计的手工感粗衬线字体，带有温暖的不规则手工雕刻笔触。 |
| **Balega** | `[AppSup]` `BalegaRegular.otf` | 完整 | Jürgen Weltin 为 Linotype 设计的带有锐利楔形衬线的个性展示字体。 |
| **ADT Garamond** | `AgentCanvasUICore.framework/.../ADTGaramond.ttf` | 完整·可变 | 2026 年 Apple Inc. 内部定制的可变 Garamond 衬线体（含 Light 至 Black 多字重），供 AgentCanvasUICore 框架渲染使用。 |

#### 6.3 西文衬线与粗衬线预览子集（`Subsets/`）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Canela / Deck / Text** | `[Subset]` `Canela.ttc`, `CanelaDeck.ttc`, `CanelaText.ttc` | 预览子集（15 字形） | Commercial Type（Miguel Reyes）设计，在无衬线与超细衬线间取得绝妙平衡的「无明显衬线」优雅展示与正文家族。 |
| **Domaine Display** | `[Subset]` `DomaineDisplay.ttc` | 预览子集（15 字形） | Klim Type Foundry（Kris Sowersby）代表作，现代感与经典曲线兼具的高端杂志大标题衬线体。 |
| **Publico Headline / Text** | `[Subset]` `PublicoHeadline.ttc`, `PublicoText.ttc` | 预览子集（15 字形） | Commercial Type 为《Público》报纸设计的锐利现代新闻衬线体。 |
| **Produkt** | `[Subset]` `Produkt.ttc` | 预览子集（92 字形） | Commercial Type（Christian Schwartz）设计的带圆角特征的硬朗几何粗衬线家族。 |
| **Brill** | `[Subset]` `Brill-Roman.ttf`, `Brill-Italic.ttf` | 预览子集（28 字形·可变） | Tiro Typeworks（John Hudson）为荷兰博睿学术出版社定制的高端学术衬线体，涵盖海量古典学、古希腊、拉丁扩展音标与语言学符号。 |
| **Kefa** | `[Subset]` `Kefa.ttc` | 预览子集（82 字形） | Jérémie Hornus 设计的初代 Kefa 粗衬线旧版兼容子集。 |
| **Katari** | `[Subset]` `Katari.ttc` | 预览子集（15 字形） | Erin McLaughlin 设计的带有手写温度与趣味感的休闲衬线字体家族（含 8 个字面）。 |

---

### 7. 等宽与编程字体（Monospace & Coding）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **SF Mono** | `[Terminal]` `SF-Mono-Light.otf`, `SF-Mono-LightItalic.otf`, `SF-Mono-Regular.otf`, `SF-Mono-RegularItalic.otf`, `SF-Mono-Medium.otf`, `SF-Mono-MediumItalic.otf`, `SF-Mono-Semibold.otf`, `SF-Mono-SemiboldItalic.otf`, `SF-Mono-Bold.otf`, `SF-Mono-BoldItalic.otf`, `SF-Mono-Heavy.otf`, `SF-Mono-HeavyItalic.otf` | 完整（12 文件） | Apple San Francisco 的官方等宽版本，6 档字重含斜体，内置于 Terminal.app，Xcode 默认代码字体。 |
| **SF Mono Terminal** | `[Terminal]` `SFMono-Terminal.ttf`, `SFMonoItalic-Terminal.ttf` | 完整·可变 | 为 macOS 终端应用专门打包的可变字体版本，支持动态字重调整与更丰富的终端符号集（1,640 字形）。 |
| **Menlo** | `[Core]` `Menlo.ttc` | 完整（4 字面） | Bitstream（Jim Lyles）基于 DejaVu Sans Mono 为苹果定制；Mac OS X 10.6–10.11 时期的默认终端与编程字体，符号极全。 |
| **Monaco** | `[Core]` `Monaco.ttf` | 完整 | Susan Kare 与 Kris Holmes 设计，初代 Mac 经典编程字体；以独特的括号形状和清晰零/O 区分著称。 |
| **Courier** | `[Core]` `Courier.ttc` | 完整（4 字面） | Howard Kettler 1955 年为 IBM 打字机设计的等宽字体鼻祖，苹果经典系统内置版。 |
| **Courier New** | `[Supp]` `Courier New.ttf`, `Courier New Bold.ttf`, `Courier New Italic.ttf`, `Courier New Bold Italic.ttf` | 完整 | Monotype 出品的略微修细的 Courier 跨平台版本（剧本写作与公文常用）。 |
| **Andale Mono** | `[Supp]` `Andale Mono.ttf` | 完整 | Steve Matteson 为 Monotype 设计，专为终端仿真与代码显示打造的高区分度等宽字体。 |
| **PT Mono** | `[Supp]` `PTMono.ttc` | 完整（2 字面） | ParaType 开源 PT 系列中的等宽成员，字符紧凑、表格与财务表单对齐优秀。 |
| **Source Code Pro** | `Ruby.framework/.../darkfish/fonts/SourceCodePro-Regular.ttf`, `SourceCodePro-Bold.ttf` | 完整 | Adobe Paul D. Hunt 设计的极受欢迎的开源等宽编程字体，内嵌于 Ruby RDoc 模板中。 |
| **Spot Mono** | `[Subset]` `SpotMono.ttc` | 预览子集（15 字形） | Schick Toikka 设计的带有圆角几何与微弱粗细变化的现代个性化等宽字体。 |

---

### 8. 手写体、书法体与艺术展示体（Script, Handwriting & Display）

#### 8.1 系统与补充目录完整手写/展示字体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Zapfino** | `[Supp]` `Zapfino.ttf` | 完整 | 德国大师 Hermann Zapf 与苹果合力开发的划时代数字花体书法，拥有极其丰富的上下文连字与花饰变体。 |
| **Snell Roundhand** | `[Supp]` `SnellRoundhand.ttc` | 完整（3 字面） | Matthew Carter 1966 年设计，以 17 世纪书法大师 Charles Snell 命名的经典铜版花体字，常用于正式请柬与证书。 |
| **Apple Chancery** | `[Supp]` `Apple Chancery.ttf` | 完整 | Kris Holmes 1994 年为苹果 QuickDraw GX 设计的文艺复兴斜体手写书法（Chancery Cursive），典雅而富含连字。 |
| **Brush Script MT** | `[Supp]` `Brush Script.ttf` | 完整 | Robert E. Smith 1942 年设计的经典连笔毛刷手写体，充满 1950 年代美式复古招牌气息。 |
| **Bradley Hand** | `[Supp]` `Bradley Hand Bold.ttf` | 完整 | Richard Bradley 设计的优雅随性毡头笔手写体。 |
| **SignPainter** | `[Supp]` `SignPainter.ttc` | 完整（2 字面） | House Industries 出品的美式手工橱窗招牌画师手写体（HouseScript），充满复古商业活力。 |
| **Marker Felt** | `[Core]` `MarkerFelt.ttc` | 完整（2 字面） | 粗细适中的马克笔手写字体，曾长期作为 iOS「备忘录」早期版本的默认字体。 |
| **Noteworthy** | `[Core]` `Noteworthy.ttc` | 完整（2 字面） | iOS/macOS「备忘录」继 Marker Felt 之后引入的更秀丽整洁的手写字体。 |
| **Chalkboard / SE / Chalkduster** | `[Supp]` `Chalkboard.ttc`, `ChalkboardSE.ttc`, `Chalkduster.ttf` | 完整 | 前两者为卡通友好型无衬线手写体（常用于替代 Comic Sans）；`Chalkduster` 则是带有真实粉笔擦拭颗粒感的黑板展示体。 |
| **Comic Sans MS** | `[Supp]` `Comic Sans MS.ttf`, `Comic Sans MS Bold.ttf` | 完整 | Vincent Connare 1994 年为微软设计的漫画气泡手写体，跨平台文档兼容必备。 |
| **Copperplate** | `[Supp]` `Copperplate.ttc` | 完整（3 字面） | Frederic Goudy 1901 年设计的经典全大写（仅极小楔形衬线）铭文体，常见于律师函、名片与荣誉证书。 |
| **Papyrus** | `[Supp]` `Papyrus.ttc` | 完整（2 字面） | Chris Costello 设计的带有莎草纸粗糙边缘质感的手写展示体（因《阿凡达》海报闻名）。 |
| **Herculanum** | `[Supp]` `Herculanum.ttf` | 完整 | Adrian Frutiger 设计，灵感来自古罗马庞贝赫库兰尼姆古城遗址壁画书写的古代展示字体。 |
| **Luminari** | `[Supp]` `Luminari.ttf` | 完整 | Canada Type（Philip Bouwsma）设计，融合中世纪安色尔体（Uncial）与现代展示风格的奇幻复古字体。 |
| **Trattatello** | `[Supp]` `Trattatello.ttf` | 完整 | James Grieshaber 设计的意大利文艺复兴复古草书/手稿字体，充满古典羊皮纸气息。 |
| **Phosphate** | `[Supp]` `Phosphate.ttc` | 完整（2 字面：Inline / Solid） | International Typefounders 设计的 1970 年代几何艺术装饰（Art Deco）全大写标题体，在 Apple 视频/海报模板中高频出现。 |
| **Academy Engraved LET** | `[Supp]` `Academy Engraved LET Fonts.ttf` | 完整 | Letraset 经典内雕阴影（Engraved）罗马体，适合豪华邀请函与徽章。 |
| **Party LET** | `[Supp]` `PartyLET-plain.ttf` | 完整 | Letraset 出品的欢快俏皮装饰展示体，常用于派对海报与生日贺卡。 |
| **Savoye LET** | `[Supp]` `Savoye LET.ttc` | 完整（2 字面） | Letraset 出品的细长优雅的垂直连笔花体手写字体。 |

#### 8.2 应用与框架自带完整手写/展示体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Hopper Script** | `[AppSup]` `Hopper Script.ttf`；`Slideshows.framework/.../HopperScript.ttf` | 完整 | P22 与 Apple 基于著名画家 Edward Hopper 真实手迹联合开发的优雅手写体（两个目录内容相同）。 |
| **Dear Joe Four** | `[AppSup]` `DearJoe.ttc` | 完整（830 字形） | JOEBOB graphics（JJW van der Ham）设计的极具真实笔迹感与丰富异体字的现代硬笔手写体。 |
| **SchoolHouse Cursive B / Printed A** | `[AppSup]` `SchoolHouse Cursive B.ttf`, `SchoolHouse Printed A.ttf` | 完整 | 美式小学教学专用标准花体字（Cursive）与印刷手写楷模体（Printed）。 |
| **Bank Gothic** | `[AppSup]` `BankGothic.ttc` | 完整（2 字面） | Morris Fuller Benton 1930 年代设计的方正科幻/金融感全大写无衬线标题体。 |
| **Blair Medium (ITC)** | `[AppSup]` `Blair Medium.ttf` | 完整 | 扁宽几何全大写装饰无衬线体，常见于现代高端品牌与极简标题。 |
| **Capitals** | `[AppSup]` `Capitals.ttf` | 完整 | Kris Holmes & Charles Bigelow 为苹果设计的经典全大写（含大小型大写字母）高对比衬线标题体。 |
| **Bebas Neue** | `[AppSup]` `BebasNeue.otf` | 完整 | Ryoichi Tsunekawa 设计的极受欢迎的全大写窄体展示无衬线，海报与影视封面的常青树。 |
| **Blackmoor LET** | `[AppSup]` `Blackmoor LET Fonts.ttf` | 完整 | Letraset 经典哥特黑体（Blackletter）展示字，带有浓郁中世纪欧洲庄严感。 |
| **Bordeaux Roman Bold LET** | `[AppSup]` `Bordeaux Roman Bold LET Fonts.ttf` | 完整 | Letraset 出品的高对比弧线艺术装饰罗马体。 |
| **Braganza** | `[AppSup]` `Braganza.ttf` | 完整（1,267 字形） | 苹果 iLife / iDVD 时期传承下来的华丽复古雕刻展示字体。 |
| **Jazz LET** | `[AppSup]` `Jazz LET Fonts.ttf` | 完整 | Letraset 极具动感与复古爵士海报风格的斜切手绘感展示字体。 |
| **Mona Lisa Solid ITC TT** | `[AppSup]` `Mona Lisa Solid ITC TT.ttf` | 完整 | 受 1920 年代装饰艺术（Art Deco）海报启发的超细长戏剧性全大写字体。 |
| **Portago ITC TT** | `[AppSup]` `PortagoITC TT.ttf` | 完整 | ITC 出品的带有风化感与镂空工业印记的粗犷标题衬线体。 |
| **Princetown LET** | `[AppSup]` `Princetown LET Fonts.ttf` | 完整 | 经典的校园运动服/大学卫衣双线描边全大写（Collegiate）字体。 |
| **Santa Fe LET** | `[AppSup]` `Santa Fe LET Fonts.ttf` | 完整 | 带有西南风情与画笔飞白动感的装饰性斜体展示字体。 |
| **Synchro LET** | `[AppSup]` `Synchro LET Fonts.ttf` | 完整 | 带有早期计算机打孔/数码机械感的像素风复古科技展示体。 |

#### 8.3 手写与展示字体预览子集（`Subsets/`）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Dash** | `[Subset]` `Dash.ttc` | 预览子集（54 字形） | Typotheque（Petra Dočekalová）设计，模拟四种不同书写速度的现代连笔教学手写体（含 Practice / Regular）。 |
| **Quotes Caps / Script** | `[Subset]` `QuotesCaps-Regular.otf`, `QuotesScript-Regular.otf` | 预览子集（15 字形） | 阿根廷 Sudtipos 出品的复古手绘看板大写与粗刷连笔手写体组合。 |
| **Sauber Script** | `[Subset]` `SauberScript.ttc` | 预览子集（17 字形） | Typejockeys（Michael Hochleitner）设计，干净利落、酷似 50 年代复古品牌标志的手写连笔字体。 |

---

### 9. 中东、闪米特与高加索文字（阿拉伯、波斯/乌尔都、希伯来、亚美尼亚、格鲁吉亚）

#### 9.1 阿拉伯文、波斯文与乌尔都文

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **SF Arabic / Rounded** | `[Core]` `SFArabic.ttf`, `SFArabicRounded.ttf` | 完整·可变 | Apple 官方设计的现代阿拉伯文 UI 字体（含圆体版本），完美匹配 SF Pro 拉丁文高度与节奏。 |
| **Geeza Pro** | `[Core]` `GeezaPro.ttc` | 完整（7 字面） | macOS 长期以来的经典核心阿拉伯文衬线/Naskh 字体，兼具系统界面与正文阅读功能。 |
| **DecoType Nastaleeq Urdu UI** | `[Core]` `DecoTypeNastaleeqUrdu.ttc` | 完整（53,137 字形） | Mirjam Somers / DecoType 研发的高复杂度智能排版字体，专为乌尔都语传统的斜体波斯书法（Nastaliq）打造。 |
| **Noto Nastaliq Urdu** | `[Core]` `NotoNastaliq.ttc` | 完整（1,138 字形） | Monotype 为 Google Noto 系列开发的跨平台乌尔都语 Nastaliq 书法体。 |
| **macOS 补充阿拉伯文字体** | `[Supp]` `Al Nile.ttc`, `Al Tarikh.ttc`, `AlBayan.ttc`, `Baghdad.ttc`, `Beirut.ttc`, `Damascus.ttc`, `DecoTypeNaskh.ttc`, `Diwan Kufi.ttc`, `Diwan Thuluth.ttf`, `Farah.ttc`, `Farisi.ttf`, `KufiStandardGK.ttc`, `Mishafi.ttf`, `Mishafi Gold.ttf`, `Muna.ttc`, `Nadeem.ttc`, `Sana.ttc`, `Waseem.ttc` | 完整（18 文件） | 涵盖 Naskh 正文体（Al Bayan、Damascus、DecoTypeNaskh）、库法体（Diwan Kufi、KufiStandardGK、Sana）、三一体书法（Diwan Thuluth）、波斯体（Farisi）、古兰经手抄装饰风（Mishafi / Mishafi Gold）等阿拉伯书法流派。 |
| **iWork 应用支持阿拉伯文字体** | `[AppSup]` `AlFirat.ttc`, `AlKhalil.ttc`, `AlRafidain.ttc`, `AlRafidainAlFanni.ttc`, `Algiers.ttc`, `Basra.ttc`, `Dijla.ttc`, `KoufiAbjadi.ttc`, `Laimoon.ttc`, `Nisan.ttc`, `Raya.ttc`, `Somer.ttc`, `Yaziji.ttc`, `Zawra.ttc` | 完整（14 文件） | Apple 为 iWork 及中东地区文档兼容收录的 14 款经典阿拉伯字体，多以中东河流、城市与月份命名（如幼发拉底河 AlFirat、底格里斯河 Dijla 等）。 |
| **Myriad Arabic** | `[Subset]` `MyriadArabic.ttc` | 预览子集（26 字形） | Adobe（Robert Slimbach / Carol Twombly）经典人文无衬线 Myriad 的阿拉伯文扩展版本。 |
| **Kigelia Arabic** | `[Subset]` `KigeliaArabic.ttc` | 预览子集（45 字形） | Jamra Patel 设计，专为非洲地区使用阿拉伯字母书写的语言（Ajami）定制的配套字体。 |
| **Baloo Bhaijaan** | `[Subset]` `BalooBhaijaanUrdu-Regular.ttf` | 预览子集（41 字形） | Ek Type 出品的圆润饱满、充满趣味性的阿拉伯文与乌尔都文展示字体。 |

#### 9.2 希伯来文、亚美尼亚文与格鲁吉亚文

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **SF Hebrew / Rounded** | `[Core]` `SFHebrew.ttf`, `SFHebrewRounded.ttf` | 完整·可变 | Apple 官方设计的现代希伯来文系统 UI 无衬线字体（含圆体变体）。 |
| **Arial Hebrew** | `[Core]` `ArialHB.ttc` | 完整（9 字面） | 含 `Arial Hebrew` 与 `Arial Hebrew Scholar` 等变体，长期作为 macOS 希伯来文核心字体。 |
| **补充希伯来文字体** | `[Supp]` `Corsiva.ttc`, `NewPeninimMT.ttc`, `Raanana.ttc` | 完整（3 文件） | 分别提供手写斜体风格的 `Corsiva Hebrew`、经典无衬线 `New Peninim MT` 与衬线风 `Raanana`。 |
| **SF Armenian / Rounded** | `[Core]` `SFArmenian.ttf`, `SFArmenianRounded.ttf` | 完整·可变 | Apple 官方现代亚美尼亚文 UI 字体。 |
| **Noto Sans Armenian** | `[Core]` `NotoSansArmenian.ttc` | 完整 | Monotype 为系统内置的亚美尼亚文无衬线字体。 |
| **Mshtakan** | `[Supp]` `Mshtakan.ttc` | 完整（4 字面） | 知名语言学家/字体设计师 Michael Everson 设计的传统亚美尼亚文衬线字体。 |
| **SF Georgian / Rounded** | `[Core]` `SFGeorgian.ttf`, `SFGeorgianRounded.ttf` | 完整·可变 | Apple 官方现代格鲁吉亚文 UI 字体。 |

---

### 10. 南亚文字（印度系文字与藏文）

#### 10.1 完整可用南亚与藏文字体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **SF India（9 大印度文系统家族）** | `[Core]` `SFIndia.ttc` | 完整·可变 | Apple 2025 年集成的系统可变字体，单文件包含 `.SF Bangla`、`.SF Devanagari`、`.SF Gujarati`、`.SF Gurmukhi`、`.SF Kannada`、`.SF Malayalam`、`.SF Odia`、`.SF Tamil`、`.SF Telugu` 9 大印度文字系统 UI 字体。 |
| **Kohinoor 系列** | `[Core]` `Kohinoor.ttc`, `KohinoorBangla.ttc`, `KohinoorGujarati.ttc`, `KohinoorTelugu.ttc` | 完整（各 5 字面） | Indian Type Foundry（Satya Rajpurohit 等）设计，极具现代感与可读性的多字重印度文字旗舰（覆盖天城文、孟加拉文、古吉拉特文、泰卢固文）。 |
| **Mukta Mahee** | `[Core]` `MuktaMahee.ttc` | 完整（7 字面） | Ek Type 设计的高品质免费开源字体，系统内置版本专攻古尔穆基文（旁遮普语）。 |
| **Noto Sans Kannada / Oriya** | `[Core]` `NotoSansKannada.ttc`, `NotoSansOriya.ttc` | 完整 | Monotype 设计，分别作为卡纳达文与奥里亚文的系统核心无衬线字体。 |
| **MN / Sangam MN 系列** | `[Supp]` `Bangla MN.ttc`, `Bangla Sangam MN.ttc`, `Devanagari Sangam MN.ttc`, `Gujarati Sangam MN.ttc`, `Gurmukhi MN.ttc`, `Gurmukhi Sangam MN.ttc`, `InaiMathi-MN.ttc`, `Kannada MN.ttc`, `Kannada Sangam MN.ttc`, `Malayalam MN.ttc`, `Malayalam Sangam MN.ttc`, `Oriya MN.ttc`, `Oriya Sangam MN.ttc`, `Sinhala MN.ttc`, `Sinhala Sangam MN.ttc`, `Tamil MN.ttc`, `Tamil Sangam MN.ttc`, `Telugu MN.ttc`, `Telugu Sangam MN.ttc` | 完整（19 文件） | 马来西亚 Murasu Systems（Muthu Nedumaran）创作的经典双系列，几乎覆盖全印度及斯里兰卡（僧伽罗文）主要文字；`MN` 偏传统衬线，`Sangam MN` 偏现代无衬线；`InaiMathi` 为现代泰米尔文无衬线；`Tamil Sangam MN.ttc` 还包含格兰塔文（Grantha）。 |
| **ITF / MT 天城文与古吉拉特/旁遮普文** | `[Supp]` `DevanagariMT.ttc`, `GujaratiMT.ttc`, `Gurmukhi.ttf`, `ITFDevanagari.ttc`, `Shree714.ttc` | 完整（5 文件） | 早期 Monotype 经典（MT 系列）、ITF 出品的印地语/马拉地语天城文，以及经典的 Shree Devanagari 714。 |
| **藏文（Kailasa / Kokonor）** | `[Supp]` `Kailasa.ttc`, `Kokonor.ttf` | 完整（2 文件） | Steve Hartwell 与野村庄治郎设计，以冈仁波齐峰（Kailasa）和青海湖（Kokonor）命名的经典藏文有头体印刷字体。 |

#### 10.2 南亚文字预览子集（`Subsets/`）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **October 系列（28 文件）** | `[Subset]` `OctoberIndia.otf`（可变）、`October{Devanagari,Gujarati,Gurmukhi,Kannada,MeeteiMayek,Odia,OlChiki,Tamil,Telugu}.ttc`（标准 9 文件）、`OctoberCondensed*.ttc`（窄体 9 文件）、`OctoberCompressed*.ttc`（超窄 9 文件） | 预览子集（12–166 字形） | Typotheque（Peter Biľak 等）专为道路标识与高效可读性设计的工业圆角多文种大家族，涵盖全印度 9 种主流及少数民族文字。 |
| **November 系列** | `[Subset]` `NovemberIndia.otf`, `NovemberBanglaTraditional.ttf` | 预览子集（可变） | Typotheque 专为导视系统与长文本设计的高清晰度南亚全文字家族。 |
| **Tiro 出版级古典系列（8 文件）** | `[Subset]` `TiroBangla.ttc`, `TiroGurmukhi.ttc`, `TiroHindi.ttc`, `TiroKannada.ttc`, `TiroMarathi.ttc`, `TiroSanskrit.ttc`, `TiroTamil.ttc`, `TiroTelugu.ttc` | 预览子集（12–29 字形） | Tiro Typeworks（John Hudson、Fiona Ross 等）设计的顶级传统出版衬线风格，尤其适合梵文（Sanskrit）、印地语与诗歌排版。 |
| **Baloo 2 趣味圆体家族（9 文件）** | `[Subset]` `Baloo-Devanagari.ttc`, `BalooBhai-Gujarati.ttc`, `BalooBhainaOdia.ttc`, `BalooChettanMalayalam.ttc`, `BalooDaBanga.ttc`, `BalooPaajiGurmukhi.ttc`, `BalooTammaKannada.ttc`, `BalooTammuduTelugu.ttc`, `BalooThambiTamil.ttc` | 预览子集（12–16 字形） | Ek Type 设计的超圆润展示体家族，兼具印度各地方文字特色的亲和力与海报表现力。 |
| **Sama 系列（6 文件）** | `[Subset]` `SamaDevanagari.ttc`, `SamaGujarati.ttc`, `SamaGurmukhi.ttc`, `SamaKannada.ttc`, `SamaMalayalam.ttc`, `SamaTamil.ttc` | 预览子集（12–16 字形） | Ek Type 出品的多文种高对比度标题展示字库，融合传统笔法与现代节奏。 |
| **Mukta 开源家族** | `[Subset]` `Mukta-Devanagari.ttc`, `MuktaMalar-Tamil.ttc`, `MuktaVaani-Gujarati.ttc` | 预览子集（13–15 字形） | Ek Type 现代无衬线开源多文种家族（含天城文、泰米尔文、古吉拉特文）。 |
| **Lava 系列** | `[Subset]` `LavaDevanagari.ttc`, `LavaKannada.ttc`, `LavaTelugu.ttc` | 预览子集（15–16 字形） | Typotheque 开发的专门针对杂志长文阅读的衬线字体（天城文、卡纳达文、泰卢固文）。 |
| **Arima / Akaya 系列** | `[Subset]` `ArimaKoshi.ttc`, `ArimaMadurai.ttc`, `AkayaKannada.ttf`, `AkayaTelivigala.ttf` | 预览子集（13–16 字形） | Arima 为 NDISCOVER 开发的柔和展示体（马拉雅拉姆/泰米尔）；Akaya 为轻松活泼的手绘感卡纳达文与泰卢固文。 |
| **其他南亚专题字体** | `[Subset]` `AdelleSans.ttc`, `AnnaiMN.ttf`, `CambayDevanagari.ttc`, `GotuDevanagari-Regular.ttf`, `Hubballi.otf`, `JainiDevanagari-Regular.ttf`, `JainiPurvaDevanagari-Regular.ttf`, `Kavivanar.ttf`, `LahoreGurmukhi.ttc`, `Maku-Devanagari.ttc`, `Modak-Devanagari.ttf`, `NotoSerifKannada.ttc`, `PadyakkeExpandedOne.otf`, `Shobhika-Devanagari.ttc`, `TamilSangam-MN.ttc` | 预览子集（12–60 字形） | 包含 TypeTogether `Adelle Sans` 天城文版、IIT Bombay 学术字体 `Shobhika`、基于耆那教手稿的 `Jaini`、天城文圆体 `Modak`、单线现代 `Gotu`、加宽展示体 `Padyakke Expanded One`、手写感 `Hubballi` 与 `Maku`、`Lahore Gurmukhi`、现代泰米尔体 `Annai MN` 与 `Kavivanar` 等。 |

<details>
<summary>展开查看：October 预览子集全部 28 个文件名清单</summary>

- `OctoberIndia.otf`
- `OctoberDevanagari.ttc`, `OctoberGujarati.ttc`, `OctoberGurmukhi.ttc`, `OctoberKannada.ttc`, `OctoberMeeteiMayek.ttc`, `OctoberOdia.ttc`, `OctoberOlChiki.ttc`, `OctoberTamil.ttc`, `OctoberTelugu.ttc`
- `OctoberCondensedDevanagari.ttc`, `OctoberCondensedGujarati.ttc`, `OctoberCondensedGurmukhi.ttc`, `OctoberCondensedKannada.ttc`, `OctoberCondensedMeeteiMayek.ttc`, `OctoberCondensedOdia.ttc`, `OctoberCondensedOlChiki.ttc`, `OctoberCondensedTamil.ttc`, `OctoberCondensedTelugu.ttc`
- `OctoberCompressedDevanagari.ttc`, `OctoberCompressedGujarati.ttc`, `OctoberCompressedGurmukhi.ttc`, `OctoberCompressedKannada.ttc`, `OctoberCompressedMeeteiMayek.ttc`, `OctoberCompressedOdia.ttc`, `OctoberCompressedOlChiki.ttc`, `OctoberCompressedTamil.ttc`, `OctoberCompressedTelugu.ttc`

</details>

---

### 11. 东南亚文字（泰文、缅甸文、高棉文、老挝文、越南喃字）

#### 11.1 完整可用东南亚字体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Thonburi / Thonburi UI** | `[Core]` `ThonburiUI.ttc`；`[Supp]` `Thonburi.ttc` | 完整 | macOS 系统默认的传统有圈环（Looped）泰文 UI 与正文字体。 |
| **Sukhumvit Set** | `[Supp]` `SukhumvitSet.ttc` | 完整（6 字面） | Anuthin Wongsunkakon 设计的现代无圈环（Loopless）泰文无衬线体，风格类似拉丁无衬线，在泰国广告与界面设计中极为流行。 |
| **经典 macOS 泰文字体** | `[Supp]` `Ayuthaya.ttf`, `Krungthep.ttf`, `Sathu.ttf`, `Silom.ttf` | 完整（4 文件） | 以泰国古都与地名命名的经典泰文字体（分别对应现代等宽风、传统报纸风、圆润风与粗黑展示风）。 |
| **缅甸文（Myanmar）** | `[Core]` `NotoSansMyanmar.ttc`, `NotoSerifMyanmar.ttc`；`[Supp]` `Myanmar MN.ttc`, `Myanmar Sangam MN.ttc` | 完整（4 文件） | 核心系统内置 Noto 黑/明朝双体（含 Zawgyi 兼容家族名）以及 Murasu 出品的 MN / Sangam MN 补充字体。 |
| **高棉文（Khmer）** | `[Supp]` `Khmer MN.ttc`, `Khmer Sangam MN.ttf` | 完整（2 文件） | Murasu Systems 设计的柬埔寨高棉文经典双体（带饰衬线风 MN 与现代无衬线风 Sangam MN）。 |
| **老挝文（Lao）** | `[Supp]` `Lao MN.ttc`, `Lao Sangam MN.ttf` | 完整（2 文件） | Murasu Systems 设计的老挝文核心双体，分别用于正式出版与屏幕界面。 |

#### 11.2 东南亚文字预览子集（`Subsets/`）

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Cadson Demak 泰国现代字体群（13 文件）** | `[Subset]` `Baijam.ttc`, `ChakraPetch.ttc`, `Charm.ttc`, `Charmonman.ttc`, `FahKwang.ttc`, `K2D.ttc`, `Kodchasan.ttc`, `KoHo.ttc`, `Krub.ttc`, `Mali.ttc`, `Niramit.ttc`, `Sarabun.ttc`, `Srisakdi.ttc` | 预览子集（10 字形） | 泰国顶尖设计工作室 Cadson Demak 与 Katatrad 联合出品的现代泰文+拉丁文双语家族，涵盖经典行政体（Sarabun）、未来机甲风（Chakra Petch）、手写风（Mali / Charm）、优雅标题（Charmonman / Srisakdi）等。 |
| **PSL Ornanong Pro** | `[Subset]` `Ornanong.ttc` | 预览子集（10 字形） | 泰国知名设计师 Phanlop Thongsuk 出品的经典现代几何泰文字体。 |
| **越南喃字（Chữ Nôm）** | `[Subset]` `NomNaTong.otf` | 预览子集（31 字形） | 越南喃字保存会（VNPF Nom Na Group）编纂的古越南汉字/喃字标准宋体字库，用于学术研究与历史文献排版。 |

---

### 12. 世界民族、原住民与历史古文字（含 Noto 102 款小语种全集）

#### 12.1 苹果系统与原住民/泛非洲多文种字体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Galvji** | `[Supp]` `Galvji.ttc` | 完整（4 字面） | Apple 与 Michael Everson 设计的现代无衬线体，专为**切罗基文（Cherokee）**提供系统支持。 |
| **Plantagenet Cherokee** | `[Supp]` `PlantagenetCherokee.ttf` | 完整 | Tiro Typeworks（Ross Mills）设计的切罗基文传统衬线体。 |
| **Euphemia UCAS** | `[Supp]` `EuphemiaCAS.ttc` | 完整（3 字面） | Tiro Typeworks（Ross Mills）设计，专为**加拿大原住民音节文字**（因纽特语、克里语、奥吉布瓦语等）打造的现代无衬线体。 |
| **Kigelia** | `[Subset]` `Kigelia.ttc` | 预览子集（96 字形） | Jamra Patel（Mark Jamra、Neil Patel）历时多年打造的泛非洲文字系统，支持拉丁、吉兹字母（Ge'ez）、阿德拉姆（Adlam）、西非书面字母（N'Ko）、提非纳（Tifinagh）、瓦伊（Vai）与奥斯曼亚（Osmanya）等。 |

#### 12.2 Google Noto 世界小语种与古文字全集（`Supplemental/` 共 102 个完整字体文件）

苹果在 `data/fonts/provenance/macos-system/Library/Fonts/Supplemental/` 中集成了 102 个 Google Noto 单字重核心字体，确保 macOS 能原生显示全世界几乎所有活跃少数民族文字与考古古文字（每项均为完整字体文件）：

##### A. 东亚、中亚与北亚民族及古文字（11 个）
| 文件名 | 字体名称 | 字形数 | 对应文字与简要介绍 |
|---|---|---:|---|
| `NotoSansMongolian-Regular.ttf` | Noto Sans Mongolian | 1,598 | **传统蒙古文**（含托忒文、锡伯文、满文等竖排连写字符）。 |
| `NotoSansPhagsPa-Regular.ttf` | Noto Sans PhagsPa | 381 | **八思巴文**，元代忽必烈时期颁行的历史统一拼音文字。 |
| `NotoSansYi-Regular.ttf` | Noto Sans Yi | 1,252 | **凉山规范彝文**（中国西南彝族现行音节文字）。 |
| `NotoSansMiao-Regular.ttf` | Noto Sans Miao | 365 | **老苗文（波拉德字母 / Pollard）**，中国西南苗族、傈僳族等使用的历史文字。 |
| `NotoSansLisu-Regular.ttf` | Noto Sans Lisu | 59 | **老傈僳文（富能仁字母）**，云南及缅北傈僳族使用的全大写字母变体文字。 |
| `NotoSansNewTaiLue-Regular.ttf` | Noto Sans New Tai Lue | 95 | **新傣仂文**（西双版纳傣文现行规范形式）。 |
| `NotoSansTaiLe-Regular.ttf` | Noto Sans Tai Le | 71 | **德宏傣文（傣哪文）**，云南德宏地区傣族使用的文字。 |
| `NotoSansTaiTham-Regular.ttf` | Noto Sans Tai Tham | 232 | **老傣仂文 / 兰纳文**，云南西双版纳传统傣文及泰北兰纳佛教文献文字。 |
| `NotoSansTaiViet-Regular.ttf` | Noto Sans Tai Viet | 83 | **越南傣文**，越南西北部及老挝傣担（泰族）使用的文字。 |
| `NotoSansPahawhHmong-Regular.ttf` | Noto Sans Pahawh Hmong | 135 | **救世苗文（Pahawh Hmong）**，老挝/东南亚苗族使用的半音节文字。 |
| `NotoSerifNyiakengPuachueHmong-Regular.ttf` | Noto Serif Hmong Nyiakeng | 76 | **创世苗文（Nyiakeng Puachue Hmong）**，现代东南亚与欧美苗族社群使用的字母文字。 |

##### B. 南亚与喜马拉雅地区文字及古文字（27 个）
| 文件名 | 字体名称 | 字形数 | 对应文字与简要介绍 |
|---|---|---:|---|
| `NotoSansBhaiksuki-Regular.ttf` | Noto Sans Bhaiksuki | 858 | **拜克舒基文（Bhaiksuki）**，11–12 世纪流行于印度东部与尼泊尔的古婆罗米系佛教抄本文字。 |
| `NotoSansChakma-Regular.ttf` | Noto Sans Chakma | 212 | **查克马文（Chakma）**，孟加拉国吉大港山地及印度东北部查克马人使用的文字。 |
| `NotoSansGunjalaGondi-Regular.otf` | Noto Sans Gunjala Gondi | 254 | **贡贾拉贡德文**，印度泰伦加纳邦贡德人使用的历史文字。 |
| `NotoSansHanifiRohingya-Regular.ttf` | Noto Sans Hanifi Rohingya | 169 | **哈乃斐罗兴亚文**，1980 年代创制的右向左书写罗兴亚语文字。 |
| `NotoSansKaithi-Regular.ttf` | Noto Sans Kaithi | 311 | **凯提文（Kaithi）**，16–20 世纪广泛用于印度北部比哈尔邦与北方邦的历史行政抄本文。 |
| `NotoSansKharoshthi-Regular.ttf` | Noto Sans Kharoshthi | 140 | **佉卢文（Kharoshthi）**，古代健驮逻与丝绸之路南道（含新疆尼雅遗址）通行的右向左古文字。 |
| `NotoSansKhojki-Regular.ttf` | Noto Sans Khojki | 177 | **霍贾文（Khojki）**，南亚信德及周边伊斯玛仪派宗教文献文字。 |
| `NotoSansKhudawadi-Regular.ttf` | Noto Sans Khudawadi | 110 | **库达瓦迪文**，信德语历史上用于商业记账的传统文字。 |
| `NotoSansLepcha-Regular.ttf` | Noto Sans Lepcha | 141 | **绒巴文（Lepcha）**，锡金、不丹及大吉岭绒巴族（雷布查人）使用的文字。 |
| `NotoSansLimbu-Regular.ttf` | Noto Sans Limbu | 79 | **林布文（Limbu）**，尼泊尔东部、锡金及印度东北部林布族使用的文字。 |
| `NotoSansMahajani-Regular.ttf` | Noto Sans Mahajani | 69 | **马哈贾尼文**，北印度传统商业簿记与汇票使用的连写文字。 |
| `NotoSansMarchen-Regular.ttf` | Noto Sans Marchen | 748 | **玛钦文（Marchen）**，西藏古老象雄苯教文献所使用的历史文字。 |
| `NotoSansMasaramGondi-Regular.otf` | Noto Sans Masaram Gondi | 187 | **马萨拉姆贡德文**，印度中部贡德人使用的现代创制文字。 |
| `NotoSansMeeteiMayek-Regular.ttf` | Noto Sans Meetei Mayek | 96 | **曼尼普尔文（Meetei Mayek）**，印度曼尼普尔邦梅泰族复兴使用的传统文字。 |
| `NotoSansModi-Regular.ttf` | Noto Sans Modi | 209 | **莫迪文（Modi）**，20 世纪前用于书写马拉地语的历史速记文字。 |
| `NotoSansMro-Regular.ttf` | Noto Sans Mro | 48 | **姆罗文（Mro）**，孟加拉国及缅甸姆罗族使用的字母文字。 |
| `NotoSansMultani-Regular.ttf` | Noto Sans Multani | 53 | **木尔坦文（Multani）**，巴基斯坦旁遮普南部木尔坦地区历史商业文字。 |
| `NotoSansNagMundari-Regular.ttf` | Noto Sans Nag Mundari | 66 | **纳格蒙达里文**，印度贾坎德邦蒙达语使用的现代文字。 |
| `NotoSansNewa-Regular.ttf` | Noto Sans Newa | 605 | **尼瓦尔文（Prachalit Nepal）**，尼泊尔加德满都谷地尼瓦尔人用于宗教与文学的传统文字。 |
| `NotoSansOlChiki-Regular.ttf` | Noto Sans Ol Chiki | 53 | **桑塔利文（Ol Chiki）**，印度及孟加拉国桑塔利语官方文字。 |
| `NotoSansSaurashtra-Regular.ttf` | Noto Sans Saurashtra | 96 | **索拉什特拉文**，南印度泰米尔纳德邦索拉什特拉社群使用的文字。 |
| `NotoSansSharada-Regular.ttf` | Noto Sans Sharada | 215 | **夏拉达文（Sharada）**，8–12 世纪通行于克什米尔与印度西北部的古老婆罗米系文字。 |
| `NotoSansSiddham-Regular.otf` | Noto Sans Siddham | 505 | **悉昙文（Siddham）**，南北朝至唐代随密宗传入中日韩的古代梵文佛经书写文字。 |
| `NotoSansSoraSompeng-Regular.ttf` | Noto Sans Sora Sompeng | 42 | **索拉僧平文**，印度奥里萨邦索拉语使用的创制字母。 |
| `NotoSansSunuwar-Regular.otf` | Noto Sans Sunuwar | 85 | **苏努瓦尔文**，尼泊尔东部与锡金苏努瓦尔语使用的文字。 |
| `NotoSansSylotiNagri-Regular.ttf` | Noto Sans Syloti Nagri | 87 | **锡尔赫特文（Syloti Nagri）**，孟加拉国东北部锡尔赫特地区历史文字。 |
| `NotoSansTakri-Regular.ttf` | Noto Sans Takri | 96 | **塔克里文（Takri）**，喜马拉雅西麓及旁遮普山区多格拉语等的历史文字。 |
| `NotoSansThaana-Regular.ttf` | Noto Sans Thaana | 90 | **它拿字母（Thaana）**，马尔代夫官方语言迪维希语的右向左书写文字。 |
| `NotoSansTirhuta-Regular.ttf` | Noto Sans Tirhuta | 262 | **底罗胡塔文（Tirhuta）**，印度比哈尔邦及尼泊尔迈蒂利语传统文学文字。 |
| `NotoSansWancho-Regular.ttf` | Noto Sans Wancho | 95 | **万乔文（Wancho）**，印度阿鲁纳恰尔邦万乔语使用的现代字母。 |
| `NotoSansWarangCiti-Regular.ttf` | Noto Sans Warang Citi | 181 | **瓦朗齐蒂文（Warang Citi）**，印度东部霍语（Ho）使用的文字。 |
| `NotoSerifAhom-Regular.ttf` | Noto Serif Ahom | 76 | **阿洪姆文（Ahom）**，印度阿萨姆邦古代阿洪姆王国历史文献文字。 |

*(注：以上共 32 个南亚及周边相关文件，含 `Thaana` 马尔代夫语与多类喜马拉雅/东北印文字；按具体分类统计其中 27 个属南亚本土及古印欧/达罗毗荼/南亚蒙达系，其余 5 个为喜马拉雅藏缅/泰语系。)*

##### C. 东南亚与太平洋岛屿文字（10 个）
| 文件名 | 字体名称 | 字形数 | 对应文字与简要介绍 |
|---|---|---:|---|
| `NotoSansBatak-Regular.ttf` | Noto Sans Batak | 91 | **巴塔克文**，印尼苏门答腊北部巴塔克诸族传统文字。 |
| `NotoSansBuginese-Regular.ttf` | Noto Sans Buginese | 41 | **布吉文（Lontara）**，印尼南苏拉威西省布吉语与望加锡语传统文字。 |
| `NotoSansBuhid-Regular.ttf` | Noto Sans Buhid | 44 | **布希德文**，菲律宾民都洛岛布希德族保留的古老婆罗米系竹刻文字。 |
| `NotoSansCham-Regular.ttf` | Noto Sans Cham | 132 | **占文（Cham）**，越南中南部及柬埔寨占族传统文字。 |
| `NotoSansHanunoo-Regular.ttf` | Noto Sans Hanunoo | 48 | **哈努诺奥文**，菲律宾民都洛岛原住民至今仍在竹简上书写的文字。 |
| `NotoSansJavanese-Regular.otf` | Noto Sans Javanese | 405 | **爪哇文（Aksara Jawa）**，印尼爪哇岛典雅的传统曲线书法文字。 |
| `NotoSansKayahLi-Regular.ttf` | Noto Sans Kayah Li | 60 | **克耶李文（Kayah Li）**，缅甸克耶邦及泰北克伦族使用的现代字母。 |
| `NotoSansPauCinHau-Regular.ttf` | Noto Sans Pau Cin Hau | 62 | **包钦豪文**，缅甸钦邦佐语族（Zomi）使用的历史文字。 |
| `NotoSansRejang-Regular.ttf` | Noto Sans Rejang | 46 | **勒姜文（Rejang）**，印尼苏门答腊西南部勒姜族传统文字。 |
| `NotoSansSundanese-Regular.ttf` | Noto Sans Sundanese | 89 | **巽他文（Aksara Sunda）**，印尼西爪哇省巽他语规范传统文字。 |
| `NotoSansTagalog-Regular.ttf` | Noto Sans Tagalog | 35 | **贝贝因文（Baybayin / Tagalog）**，西班牙殖民前菲律宾吕宋岛广泛使用的古老文字。 |
| `NotoSansTagbanwa-Regular.ttf` | Noto Sans Tagbanwa | 29 | **塔格巴努瓦文**，菲律宾巴拉望岛原住民使用的传统婆罗米系文字。 |
| `NotoSerifBalinese-Regular.ttf` | Noto Serif Balinese | 217 | **巴厘文（Aksara Bali）**，印尼巴厘岛用于宗教贝叶经书写的华丽传统文字。 |

##### D. 非洲文字（8 个）
| 文件名 | 字体名称 | 字形数 | 对应文字与简要介绍 |
|---|---|---:|---|
| `NotoSansAdlam-Regular.ttf` | Noto Sans Adlam | 361 | **阿德拉姆文（Adlam）**，几内亚富拉尼语（Fulfulde）现代创制的右向左连写字母。 |
| `NotoSansBamum-Regular.ttf` | Noto Sans Bamum | 662 | **巴姆穆文（Bamum）**，19 世纪末喀麦隆巴姆穆王国苏丹易卜拉欣·恩乔亚创制的音节文字。 |
| `NotoSansBassaVah-Regular.ttf` | Noto Sans Bassa Vah | 45 | **巴萨文（Bassa Vah）**，利比里亚巴萨语使用的历史字母。 |
| `NotoSansCoptic-Regular.ttf` | Noto Sans Coptic | 224 | **科普特文（Coptic）**，埃及基督教礼拜仪式保留的晚期古埃及语字母。 |
| `NotoSansEgyptianHieroglyphs-Regular.ttf` | Noto Sans Egyptian Hieroglyphs | 1,079 | **古埃及圣书体（象形文字）**，收录完整的加德纳（Gardiner）标准象形文字库。 |
| `NotoSansMendeKikakui-Regular.ttf` | Noto Sans Mende Kikakui | 228 | **门德基卡奎文**，塞拉利昂门德语历史右向左音节文字。 |
| `NotoSansMeroitic-Regular.ttf` | Noto Sans Meroitic | 133 | **麦罗埃文（Meroitic）**，古代努比亚（今苏丹）麦罗埃王国的圣书体与草书体古文字。 |
| `NotoSansNKo-Regular.ttf` | Noto Sans NKo | 184 | **西非书面字母（N'Ko）**，西非曼德语族通用的右向左标准化字母文字。 |
| `NotoSansOsmanya-Regular.ttf` | Noto Sans Osmanya | 45 | **奥斯曼亚文**，20 世纪索马里语使用的一种字母文字。 |
| `NotoSansTifinagh-Regular.otf` | Noto Sans Tifinagh | 161 | **提非纳文（Tifinagh）**，北非柏柏尔/阿马齐格语使用的古老几何字母。 |
| `NotoSansVai-Regular.ttf` | Noto Sans Vai | 305 | **瓦伊文（Vai）**，利比里亚与塞拉利昂瓦伊语使用的原生音节文字。 |

##### E. 古代近东、中亚与欧洲古文字（29 个）
| 文件名 | 字体名称 | 字形数 | 对应文字与简要介绍 |
|---|---|---:|---|
| `NotoSansAvestan-Regular.ttf` | Noto Sans Avestan | 76 | **阿维斯陀文**，古代波斯琐罗亚斯德教圣典《阿维斯陀》的右向左专用字母。 |
| `NotoSansCarian-Regular.ttf` | Noto Sans Carian | 54 | **卡里亚文**，古代小亚细亚西南部卡里亚地区的历史字母。 |
| `NotoSansCaucasianAlbanian-Regular.ttf` | Noto Sans Caucasian Albanian | 181 | **高加索阿尔巴尼亚文**，古代阿塞拜疆与达吉斯坦地区的古老基督教字母。 |
| `NotoSansCuneiform-Regular.ttf` | Noto Sans Cuneiform | 1,239 | **楔形文字（苏美尔-阿卡德）**，人类最早的文字体系之一，涵盖完整楔形字头。 |
| `NotoSansCypriot-Regular.ttf` | Noto Sans Cypriot | 60 | **塞浦路斯音节文字**，铁器时代塞浦路斯用于书写希腊语的古老音节文字。 |
| `NotoSansElbasan-Regular.ttf` | Noto Sans Elbasan | 79 | **爱尔巴桑文**，18 世纪阿尔巴尼亚语曾使用的一种独立字母表。 |
| `NotoSansGlagolitic-Regular.ttf` | Noto Sans Glagolitic | 142 | **格拉哥里字母**，9 世纪圣西里尔与美多德创制的最早斯拉夫语字母。 |
| `NotoSansGothic-Regular.ttf` | Noto Sans Gothic | 40 | **哥特字母（Gothic）**，4 世纪乌尔菲拉主教为翻译《圣经》而为东日耳曼哥特语创制的字母。 |
| `NotoSansHatran-Regular.ttf` | Noto Sans Hatran | 32 | **哈特拉文**，古代伊拉克北部哈特拉城亚拉姆语铭文文字。 |
| `NotoSansImperialAramaic-Regular.ttf` | Noto Sans Imperial Aramaic | 36 | **帝国亚拉姆文**，波斯阿契美尼德帝国通用官方行政文字。 |
| `NotoSansInscriptionalPahlavi-Regular.ttf` | Noto Sans Inscriptional Pahlavi | 35 | **碑铭巴列维文**，萨珊波斯帝国早期官方石刻铭文文字。 |
| `NotoSansInscriptionalParthian-Regular.ttf` | Noto Sans Inscriptional Parthian | 46 | **碑铭帕提亚文**，伊朗安息（帕提亚）帝国与萨珊早期石刻铭文文字。 |
| `NotoSansLinearA-Regular.ttf` | Noto Sans Linear A | 346 | **线形文字 A（Linear A）**，古希腊克里特岛米诺斯文明尚未完全破译的古老文字。 |
| `NotoSansLinearB-Regular.ttf` | Noto Sans Linear B | 273 | **线形文字 B（Linear B）**，迈锡尼文明时期用于书写最古老希腊语的音节文字。 |
| `NotoSansLycian-Regular.ttf` | Noto Sans Lycian | 34 | **吕基亚文**，古代小亚细亚南部吕基亚地区铭文文字。 |
| `NotoSansLydian-Regular.ttf` | Noto Sans Lydian | 32 | **吕底亚文**，古代小亚细亚西部吕底亚王国铭文文字。 |
| `NotoSansMandaic-Regular.ttf` | Noto Sans Mandaic | 132 | **曼达安文**，伊拉克与伊朗南部曼达安教徒使用的古典亚拉姆语衍生连写字母。 |
| `NotoSansManichaean-Regular.ttf` | Noto Sans Manichaean | 153 | **摩尼文**，古代摩尼教在中亚（含中国新疆吐鲁番）传播文献使用的优雅连写字母。 |
| `NotoSansNabataean-Regular.ttf` | Noto Sans Nabataean | 45 | **纳巴泰文**，佩特拉古城纳巴泰王国文字，现代阿拉伯字母的直接前身。 |
| `NotoSansOldHungarian-Regular.ttf` | Noto Sans Old Hungarian | 360 | **古匈牙利卢恩字母（Székely-Hungarian Rovás）**，中世纪匈牙利刻木记事古文字。 |
| `NotoSansOldItalic-Regular.ttf` | Noto Sans Old Italic | 65 | **古意大利字母**，伊特鲁里亚、奥斯坎等古意大利半岛部落使用的拉丁前身字母群。 |
| `NotoSansOldNorthArabian-Regular.ttf` | Noto Sans Old North Arabian | 37 | **古北阿拉伯字母**，伊斯兰教前阿拉伯半岛北部绿洲铭文文字。 |
| `NotoSansOldPermic-Regular.ttf` | Noto Sans Old Permic | 56 | **古彼尔姆文（Abur）**，14 世纪用于书写科米语的历史字母。 |
| `NotoSansOldPersian-Regular.ttf` | Noto Sans Old Persian | 55 | **古波斯楔形文字**，波斯大流士大帝贝希斯敦铭文所用的表音楔形文字。 |
| `NotoSansOldSouthArabian-Regular.ttf` | Noto Sans Old South Arabian | 37 | **古南阿拉伯字母（Musnad）**，古代也门示巴王国等使用的高度对称几何铭文文字。 |
| `NotoSansOldTurkic-Regular.ttf` | Noto Sans Old Turkic | 78 | **古突厥文（鄂尔浑鲁尼文）**，突厥汗国与回鹘汗国碑铭所用的刻划体文字。 |
| `NotoSansPalmyrene-Regular.ttf` | Noto Sans Palmyrene | 57 | **巴尔米拉文**，叙利亚沙漠古城巴尔米拉出土铭文的装饰性亚拉姆文字。 |
| `NotoSansPhoenician-Regular.ttf` | Noto Sans Phoenician | 34 | **腓尼基字母**，地中海字母文字共同祖先，希腊与拉丁字母的源头。 |
| `NotoSansPsalterPahlavi-Regular.ttf` | Noto Sans Psalter Pahlavi | 98 | **圣咏巴列维文**，中亚发现的中期波斯语基督教诗篇抄本连写文字。 |
| `NotoSansSamaritan-Regular.ttf` | Noto Sans Samaritan | 68 | **撒玛利亚字母**，撒玛利亚人保存《摩西五经》至今仍在使用的古老希伯来字母分支。 |
| `NotoSansSyriac-Regular.ttf` | Noto Sans Syriac | 288 | **叙利亚文（Syriac）**，中东及丝路沿线东方教会、景教文献使用的经典右向左文字。 |
| `NotoSansUgaritic-Regular.ttf` | Noto Sans Ugaritic | 36 | **乌加里特楔形字母**，公元前 14 世纪叙利亚海岸乌加里特城创造的早期字母式楔形文字。 |
| `NotoSerifYezidi-Regular.otf` | Noto Serif Yezidi | 56 | **雅兹迪文（Yezidi）**，伊拉克北部雅兹迪社群用于宗教典籍的历史复兴文字。 |

##### F. 美洲原住民与速记符号文字（2 个）
| 文件名 | 字体名称 | 字形数 | 对应文字与简要介绍 |
|---|---|---:|---|
| `NotoSansOsage-Regular.ttf` | Noto Sans Osage | 82 | **奥塞奇文（Osage）**，2006 年为美国俄克拉荷马州奥塞奇族创制的现代民族字母。 |
| `NotoSansDuployan-Regular.ttf` | Noto Sans Duployan | 158 | **杜普洛耶速记法（Duployan Shorthand）**，19 世纪法国发明并流传至北美用于多语言速记的几何符号体系。 |

*(核对：以上 A–F 合计 11 + 32 + 13 + 11 + 33 + 2 = **102 个** Noto 文件。)*

---

### 13. 符号、数学、Emoji、盲文与装饰字体

| 字体家族 / 名称 | 对应文件 | 状态 | 简要介绍 |
|---|---|---|---|
| **Apple Color Emoji** | `[Core]` `Apple Color Emoji.ttc` | 完整（187 MB） | 苹果标志性的高分辨率彩色位图（SBIX）表情符号字库，支持全部标准 Unicode Emoji 与肤色/性别组合变体。 |
| **Apple Symbols** | `[Core]` `Apple Symbols.ttf` | 完整（4,400 字形） | 苹果核心数学运算符、箭头、几何符号、技术标识与音乐/国际象棋等 Unicode 符号兜底字体。 |
| **CJK Symbols Fallback** | `[Core]` `CJKSymbolsFallback.ttc` | 完整·可变（10 字面） | 专门负责中、日、韩、港、澳及 Watch 环境下标点符号（如直角引号、全角顿号、波浪号）位置规范化的系统回退字体。 |
| **Keyboard** | `[Core]` `Keyboard.ttf` | 完整（211 字形） | 专用于菜单栏快捷键显示的按键图标字体（如 `⌘`、`⌥`、`⇧`、`⌃`、`⎋` 等）。 |
| **Symbol / Zapf Dingbats** | `[Core]` `Symbol.ttf`, `ZapfDingbats.ttf` | 完整 | 分别对应传统 PostScript 希腊字母/数学符号字体与 Hermann Zapf 经典的箭头、星号、勾选装饰符号字体。 |
| **LastResort** | `[Core]` `LastResort.otf` | 完整 | 当整个系统没有任何字体能匹配某个 Unicode 码位时，用来显示带有区块图标方框（ 替代框）的最终兜底系统字体。 |
| **Apple Braille（5 种点阵风格）** | `[Core]` `Apple Braille.ttf`, `Apple Braille Outline 6 Dot.ttf`, `Apple Braille Outline 8 Dot.ttf`, `Apple Braille Pinpoint 6 Dot.ttf`, `Apple Braille Pinpoint 8 Dot.ttf` | 完整（5 文件） | 专为视障辅助功能（VoiceOver）与盲文排版提供的 6 点/8 点实心、空心轮廓及微点定位盲文字库。 |
| **微软与桌面传统符号字体** | `[Supp]` `Webdings.ttf`, `Wingdings.ttf`, `Wingdings 2.ttf`, `Wingdings 3.ttf` | 完整（4 文件） | Kris Holmes、Charles Bigelow 与 Vincent Connare 等设计的经典图形图标与箭头符号集，用于跨平台 Office 文档兼容。 |
| **Bodoni / Hoefler / Type Embellishments 装饰字体** | `[Supp]` `Bodoni Ornaments.ttf`, `Hoefler Text Ornaments.ttf`；`[AppSup]` `Bodoni Ornaments.ttf`, `Type Embellishments One LET.ttf` | 完整（4 文件） | 分别包含经典书籍花边、花饰分隔符（Fleurons）与古典徽饰图案（注：`Bodoni Ornaments.ttf` 在两处均有收录）。 |
| **STIX 数学科学排版字库（v1 29 文件 + STIX Two 3 文件）** | `[Supp]` `STIXTwoMath.otf`, `STIXTwoText.ttf`, `STIXTwoText-Italic.ttf` 及 v1 版 29 个 `STIX*.otf` 文件 | 完整（32 文件） | 由美国数学会（AMS）、IEEE、Elsevier 等联合资助开发的科学出版黄金标准字库；`STIX Two` 支持现代 OpenType `MATH` 表，供 Pages / LaTeX / 浏览器渲染复杂公式。 |

<details>
<summary>展开查看：STIX v1 全部 29 个文件清单（[Supp]）</summary>

- **STIXGeneral（4）**：`STIXGeneral.otf`, `STIXGeneralBol.otf`, `STIXGeneralItalic.otf`, `STIXGeneralBolIta.otf`
- **STIXNonUnicode（4）**：`STIXNonUni.otf`, `STIXNonUniBol.otf`, `STIXNonUniIta.otf`, `STIXNonUniBolIta.otf`
- **STIXVariants（2）**：`STIXVar.otf`, `STIXVarBol.otf`
- **STIXIntegrals（10）**：`STIXIntDReg.otf`, `STIXIntDBol.otf`, `STIXIntSmReg.otf`, `STIXIntSmBol.otf`, `STIXIntUpReg.otf`, `STIXIntUpBol.otf`, `STIXIntUpDReg.otf`, `STIXIntUpDBol.otf`, `STIXIntUpSmReg.otf`, `STIXIntUpSmBol.otf`
- **STIXSizeSymbols（9）**：`STIXSizOneSymReg.otf`, `STIXSizOneSymBol.otf`, `STIXSizTwoSymReg.otf`, `STIXSizTwoSymBol.otf`, `STIXSizThreeSymReg.otf`, `STIXSizThreeSymBol.otf`, `STIXSizFourSymReg.otf`, `STIXSizFourSymBol.otf`, `STIXSizFiveSymReg.otf`

</details>

---

### 14. 系统私有框架与特殊用途隐藏字体

macOS 在系统私有框架、催化剂支持库及内置工具中嵌入了许多极具针对性的专用字体，用户通常无法在字体册中直接看到它们（Terminal 的 `SF Mono` 与 Ruby/Slideshows 的部分常用字体已在前文对应风格中收录，此处汇总其余工程专用与特殊隐藏字体）：

| 文件名 | 完整相对路径 | 家族 / 字形数 | 实际系统用途揭秘 |
|---|---|---|---|
| `MacintoshSkeletal.otf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/SetupAssistantSupportUI.framework/Versions/A/Resources/MacintoshSkeletal.otf` | `Macintosh Skeletal` (1,829) | **macOS 开机「hello / 你好」手写动画字体**：内含单线中心骨架矢量路径（Centerline Strokes），系统渲染引擎会对其动态加粗并逐笔绘制出多语言欢迎动画。 |
| `ADTGaramond.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/AgentCanvasUICore.framework/Versions/A/Resources/ADTGaramond.ttf` | `ADT Garamond` (946·可变) | 2026 年 Apple 内置可变 Garamond 字体，用于 `AgentCanvasUICore` 私有框架中的富文本与排版渲染。 |
| `SFCash-Plain.otf`, `SFCash-Chiseled.otf`, `SF-Cash-Text-Condensed-Regular.otf`, `SF-Cash-Text-Condensed-Medium.otf`, `SF-Cash-Text-Condensed-Semibold.otf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/PassKitUIFoundation.framework/Versions/A/Resources/` | `SF Cash` / `SF Cash Text Condensed` (5 文件) | **Apple Cash 与「钱包」界面专属字体**：`Chiseled` 与 `Plain` 用于渲染虚拟卡面上具有立体雕刻金属反光效果的金额数字与货币符号。 |
| `AGC.otf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/AppleMediaServicesUI.framework/Versions/A/Resources/AGC.otf` | `AGC` (14) | **Apple Gift Card（苹果礼品卡）专用数字字体**：全库仅包含 ` $,-.0123456789` 共 14 个字符，专用于绘制礼品卡面额数字。 |
| `Scancardium_2.0.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/CoreRecognition.framework/Versions/A/Resources/Fonts/Scancardium_2.0.ttf` | `Scancardium` (41) | **摄像头卡片 OCR 识别字体**：专为苹果设备摄像头快速识别实体礼品卡兑换码及银行卡凹凸字而优化设计的特征字体。 |
| `Spendcardium.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/CoreRecognition.framework/Versions/A/Resources/Fonts/Spendcardium.ttf` | `Spendcardium` (144) | 与 `Scancardium` 配套，用于在支付或扫描界面安全地输入、显示或掩码遮蔽银行卡敏感信息。 |
| `HYCuSong-CAICT.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/DeviceRegulatoryInfo.framework/Versions/A/Resources/HYCuSong-CAICT.ttf` | `HYCuSong-CAICT` (65) | **中国工信部/信通院监管认证显示专用子集**：汉仪粗宋版权（含空格、`-`、数字与 A-Za-z），用于在「设置 → 监管信息」中渲染符合 CAICT 规范的认证编号。 |
| `pcf.otf` | `data/fonts/provenance/macos-system/Library/Frameworks/MapKit.framework/Versions/A/Resources/pcf.otf` | `PCF` (36) | **Apple Maps 地图路标/公交指示子集**：仅包含 33 个指定字符（数字、特定大写字母与带重音拉丁字母），供 MapKit 特定标志渲染使用。 |
| `SFSymbolsNeededByCoreMedia-Semibold.ttf` | `data/fonts/provenance/macos-system/Library/Frameworks/MediaToolbox.framework/Versions/A/Resources/SFSymbolsNeededByCoreMedia-Semibold.ttf` | `SF Symbols CM` (9) | **CoreMedia 音视频控件精简图标字体**：仅提取了媒体播放器界面所需的 5 个私有区 SF Symbols 图标（含空格共 6 码位）。 |
| `SFProRoundedStatusBar.ttf` | `data/fonts/provenance/macos-system/iOSSupport/data/fonts/provenance/macos-system/Library/PrivateFrameworks/UIKitCore.framework/Versions/A/Resources/SFProRoundedStatusBar.ttf` | `SF Pro Rounded Status Bar` (96·可变) | **Catalyst / iOS 支持层状态栏字体**：用于在 macOS 运行 iOS/iPadOS 应用框架时渲染顶部状态栏中的圆体时间与数字。 |
| `WorkflowGlyphs.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/VoiceShortcutClient.framework/Versions/A/Resources/WorkflowGlyphs.ttf` | `Workflow Glyphs` (419) | **「快捷指令（Shortcuts）」专用图标库**：源于原 Workflow 应用，存储快捷指令动作、类别与自动化流程的矢量图标。 |
| `invisible_glyphs.ttf` | `data/fonts/provenance/macos-system/Library/QuickLook/iWork.qlgenerator/Contents/Frameworks/TSText.framework/Versions/A/Resources/invisible_glyphs.ttf` | `.Invis` (14) | **iWork 快速查看（Quick Look）不可见字符字体**：仅含空格、不换行空格与数字 `0-9`，用于文档预览中表示不可见排版标记。 |

---

*本文档基于 `data/fonts/provenance/macos-system/` 目录下全部 639 个字体文件的实际 OpenType 表头解析与官方资料整理生成，所有原字体文件均保持原始目录结构与完整状态。*
