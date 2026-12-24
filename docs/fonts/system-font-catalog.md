# macOS System Font Catalog & Classification Guide

**English** | [简体中文](system-font-catalog.zh-CN.md)

`data/fonts/provenance/macos-system/` preserves all **639 font files** from macOS across **19 directories**. Without modifying any original files under `data/fonts/provenance/macos-system/`, this document inventories all fonts, classifies them by writing system and system function, and provides brief descriptions based on OpenType metadata and official sources.

> Location note: This document describes the original macOS system font snapshot in `data/fonts/provenance/macos-system/`; the curated runtime font set lives in `data/fonts/catalog/`.

> [!IMPORTANT]
> **Read Before Using: Full Fonts vs. Preview Subsets (Stub/Subset)**
> 1. **The 176 files under `FontServices.framework/.../Fonts/Subsets/` are NOT full fonts**: they contain only **9–166 glyphs** (maximum file size is only 207 KB). They are **subset placeholder files** used by macOS Font Book to display font name previews before downloading over the network, and cannot be used directly for general typesetting.
> 2. **Location of the full PingFang font**: it is not under `data/fonts/provenance/macos-system/Library/Fonts/`, but stored at `FontServices.framework/.../Reserved/PingFangUI.ttc` (60 MB, 32 faces, 47,102 glyphs, variable weight).
> 3. **Application-specific and hidden framework fonts**: `ApplicationSupport/` (53 files) holds **full fonts** used by built-in apps such as Pages / Keynote / Numbers or for legacy document compatibility; another 13 framework/app directories store specialized fonts such as `SF Mono` for Terminal, Apple Cash, boot animations, card-scanning OCR, and more.

---

## Table of Contents

- [1. Directory Structure Overview](#1-directory-structure-overview)
- [2. Font Categories & Brief Descriptions](#2-font-categories--brief-descriptions)
  - [1. Apple Official System & UI Fonts](#1-apple-official-system--ui-fonts)
  - [2. Chinese Fonts (Simplified, Traditional, Hong Kong & Macau Standards)](#2-chinese-fonts-simplified-traditional-hong-kong--macau-standards)
  - [3. Japanese Fonts](#3-japanese-fonts)
  - [4. Korean Fonts](#4-korean-fonts)
  - [5. Latin Sans-Serif](#5-latin-sans-serif)
  - [6. Latin Serif & Slab Serif](#6-latin-serif--slab-serif)
  - [7. Monospace & Coding](#7-monospace--coding)
  - [8. Script, Handwriting & Display](#8-script-handwriting--display)
  - [9. Middle Eastern, Semitic & Caucasian Scripts (Arabic, Persian/Urdu, Hebrew, Armenian, Georgian)](#9-middle-eastern-semitic--caucasian-scripts-arabic-persianurdu-hebrew-armenian-georgian)
  - [10. South Asian Scripts (Indic Scripts & Tibetan)](#10-south-asian-scripts-indic-scripts--tibetan)
  - [11. Southeast Asian Scripts (Thai, Myanmar, Khmer, Lao, Vietnamese Chữ Nôm)](#11-southeast-asian-scripts-thai-myanmar-khmer-lao-vietnamese-chữ-nôm)
  - [12. World Ethnic, Indigenous & Historical Scripts (Including Complete 102-Font Noto Collection)](#12-world-ethnic-indigenous--historical-scripts-including-complete-102-font-noto-collection)
  - [13. Symbols, Math, Emoji, Braille & Decorative Fonts](#13-symbols-math-emoji-braille--decorative-fonts)
  - [14. Private System Frameworks & Special-Purpose Hidden Fonts](#14-private-system-frameworks--special-purpose-hidden-fonts)

---

## 1. Directory Structure Overview

| # | Directory Path (relative to repo root) | File Count | Status | Primary Purpose |
|---:|---|---:|---|---|
| 1 | `data/fonts/provenance/macos-system/Library/Fonts/` | 80 | Full system fonts | macOS core UI, full SF family, classic Latin, core CJK fonts, Emoji, and core multilingual fonts |
| 2 | `data/fonts/provenance/macos-system/Library/Fonts/Supplemental/` | 289 | Full supplemental fonts | Classic Latin, Microsoft core fonts, STIX math fonts (32), Noto minority/historical scripts (102), etc. |
| 3 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/` | 1 | Full variable font | `PingFangUI.ttc`, system-level PingFang Chinese/Japanese UI and body core font |
| 4 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/ApplicationSupport/` | 53 | Full support fonts | Dedicated fonts called by Apple iWork (Pages/Keynote/Numbers) and legacy document compatibility |
| 5 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/Subsets/` | 176 | **Preview subset stubs** | Contains only a small number of glyphs for Font Book name previews; full fonts must be downloaded on demand via Font Book |
| 6 | `data/fonts/provenance/macos-system/Applications/Utilities/Terminal.app/Contents/Resources/Fonts/` | 14 | Full fonts | SF Mono bundled with Terminal.app (12 static weights + 2 Terminal variable fonts) |
| 7 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/PassKitUIFoundation.framework/Versions/A/Resources/` | 6 | Full/specialized fonts | Apple Cash card face and Apple Pay UI fonts |
| 8 | `data/fonts/provenance/macos-system/Library/Frameworks/Ruby.framework/Versions/2.6/usr/lib/ruby/2.6.0/rdoc/generator/template/darkfish/fonts/` | 6 | Full open-source fonts | Lato and Source Code Pro bundled with the Ruby RDoc Darkfish documentation template |
| 9 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/Slideshows.framework/Versions/A/Resources/Content/Fonts/` | 3 | Full fonts | Built-in fonts for Photos slideshow themes |
| 10 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/CoreRecognition.framework/Versions/A/Resources/Fonts/` | 2 | Specialized fonts | Camera gift-card / bank-card OCR and card-number masking fonts |
| 11 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/AgentCanvasUICore.framework/Versions/A/Resources/` | 1 | Full variable font | `ADTGaramond.ttf` (2026 Apple custom variable Garamond) |
| 12 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/SetupAssistantSupportUI.framework/Versions/A/Resources/` | 1 | Specialized vector font | `MacintoshSkeletal.otf` (boot "hello / 你好" handwritten animation skeletal font) |
| 13 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/AppleMediaServicesUI.framework/Versions/A/Resources/` | 1 | Specialized subset font | `AGC.otf` (Apple Gift Card amount numerals font) |
| 14 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/DeviceRegulatoryInfo.framework/Versions/A/Resources/` | 1 | Specialized subset font | `HYCuSong-CAICT.ttf` (China CAICT regulatory network-access license display) |
| 15 | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/VoiceShortcutClient.framework/Versions/A/Resources/` | 1 | Specialized icon font | `WorkflowGlyphs.ttf` (Shortcuts icon glyphs) |
| 16 | `data/fonts/provenance/macos-system/Library/Frameworks/MapKit.framework/Versions/A/Resources/` | 1 | Specialized subset font | `pcf.otf` (Apple Maps road sign / traffic sign character subset) |
| 17 | `data/fonts/provenance/macos-system/Library/Frameworks/MediaToolbox.framework/Versions/A/Resources/` | 1 | Specialized symbol font | `SFSymbolsNeededByCoreMedia-Semibold.ttf` (5 SF Symbols required by media playback controls) |
| 18 | `data/fonts/provenance/macos-system/Library/QuickLook/iWork.qlgenerator/Contents/Frameworks/TSText.framework/Versions/A/Resources/` | 1 | Specialized symbol font | `invisible_glyphs.ttf` (invisible control/digit placeholders in iWork Quick Look) |
| 19 | `data/fonts/provenance/macos-system/iOSSupport/data/fonts/provenance/macos-system/Library/PrivateFrameworks/UIKitCore.framework/Versions/A/Resources/` | 1 | Specialized variable font | `SFProRoundedStatusBar.ttf` (Mac Catalyst / iOS status bar rounded numerals and clock) |
| **Total** | **19 directories** | **639** | — | — |

> Note: The filename `Bodoni Ornaments.ttf` exists in both `Supplemental/` and `ApplicationSupport/` (the other 637 filenames are globally unique).

---

## 2. Font Categories & Brief Descriptions

Source directories below use the following shorthand tags:
- `[Core]` = `data/fonts/provenance/macos-system/Library/Fonts/`
- `[Supp]` = `data/fonts/provenance/macos-system/Library/Fonts/Supplemental/`
- `[Reserved]` = `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/`
- `[AppSup]` = `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/ApplicationSupport/`
- `[Subset]` = `data/fonts/provenance/macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/Subsets/`
- `[Terminal]` = `data/fonts/provenance/macos-system/Applications/Utilities/Terminal.app/Contents/Resources/Fonts/`
- Other framework fonts are labeled with full or shortened paths.

---

### 1. Apple Official System & UI Fonts

Original or deeply customized Apple system-level UI, digital clock, and core interface fonts (mostly hidden family names `.SF*` or invoked internally by the system).

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **San Francisco Pro (SF NS)** | `[Core]` `SFNS.ttf`, `SFNSItalic.ttf` | Full · Variable | macOS's current primary system UI font (neo-grotesque/humanist sans-serif), supporting variable axes such as weight and optical size. |
| **SF Pro Rounded (SF NS Rounded)** | `[Core]` `SFNSRounded.ttf` | Full · Variable | Rounded variant of San Francisco; soft and modern, commonly used for icon labels, large headings, and friendly UI elements. |
| **SF NS Mono** | `[Core]` `SFNSMono.ttf`, `SFNSMonoItalic.ttf` | Full · Variable | Monospaced version of the SF family, used in Xcode, system logs, and monospaced numeric/data UI layouts. |
| **SF Compact / Rounded** | `[Core]` `SFCompact.ttf`, `SFCompactItalic.ttf`, `SFCompactRounded.ttf` | Full · Variable | Compact edition of San Francisco optimized for small, high-density screens like watchOS, narrowing apertures/counters to improve legibility at small sizes. |
| **SF Camera** | `[Core]` `SFCamera.ttf` | Full · Variable | Dedicated sans-serif for the camera interface and viewfinder, emphasizing high contrast and readability against complex backgrounds. |
| **New York** | `[Core]` `NewYork.ttf`, `NewYorkItalic.ttf` | Full · Variable | Modern transitional serif designed by Apple, paired with SF Pro for long-form reading (e.g., Apple Books and news typography). |
| **ADT Numeric / SF Numeric** | `[Core]` `ADTNumeric.ttc` | Full · Variable | Contains 12 internal numeric families (`.SF Numeric`, `.New York Numeric`, `.SF Rail Numeric`, `.ADT Slab Numeric`, etc.) used for large lock-screen clocks and watch-face numerals. |
| **Lucida Grande** | `[Core]` `LucidaGrande.ttc` | Full (4 faces) | Designed by Kris Holmes and Charles Bigelow; the classic Mac OS X 10.0–10.9 system UI font with generous spacing and crisp clarity. |
| **Geneva** | `[Core]` `Geneva.ttf` | Full | Classic sans-serif system font designed by Susan Kare for the original Macintosh; one of the core fonts of early macOS Finder and UI. |
| **Helvetica / Helvetica Neue** | `[Core]` `Helvetica.ttc`, `HelveticaNeue.ttc` | Full (6 / 14 faces) | Legendary Swiss International Typographic Style sans-serif designed by Max Miedinger and Eduard Hoffmann; served as the system UI font in OS X Yosemite / El Capitan. |

---

### 2. Chinese Fonts (Simplified, Traditional, Hong Kong & Macau Standards)

#### 2.1 Full Usable Chinese Fonts

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **PingFang (`苹方`, PingFang SC / TC / HK / MO)** | `[Reserved]` `PingFangUI.ttc` | Full · Variable | Apple's default Chinese sans-serif UI font since 2015 (32 faces, 47,102 glyphs), covering Simplified Chinese, Traditional Chinese (Taiwan), Hong Kong, Macau, plus Japanese/Watch variants. |
| **Hiragino Sans GB (`冬青黑体简体中文`)** | `[Core]` `Hiragino Sans GB.ttc` | Full (4 faces) | Designed by SCREEN / JIYUKOBO of Japan; the earliest high-quality modern Simplified Chinese gothic built into macOS (W3/W6), with generous counters and refined typesetting widely loved by designers. |
| **Heiti SC / TC (`华文黑体`)** | `[Core]` `STHeiti Light.ttc`, `STHeiti Medium.ttc` | Full | Produced by Changzhou SinoType; Apple's default Chinese sans-serif before PingFang, containing Light/Medium weights for both Simplified and Traditional Chinese with over 50,000 glyphs. |
| **Songti SC / TC / STSong (`华文宋体`)** | `[Supp]` `Songti.ttc` | Full (7 faces) | Classic Chinese serif (Songti) font with multiple Simplified and Traditional weights, commonly used for official documents, publishing, and traditional Chinese body text. |
| **Lantinghei TC Extralight (`兰亭黑-繁`)** | `[AppSup]` `LantingheiTC-Extralight.ttf` | Full (18,709 glyphs) | Modern slender gothic co-developed by FounderType and Apple; a complete Traditional Chinese Extralight face directly usable by iWork and other apps. |
| **GB18030 Bitmap (`GB18030 点阵字库`)** | `[Supp]` `NISC18030.ttf` | Full (27,542 glyphs) | Embedded bitmap font covering the full mandatory Chinese national standard GB18030 character set, ensuring baseline fallback display of rare and obscure Chinese characters. |

#### 2.2 Chinese Font Preview Subsets (`Subsets/`, Full Versions Require Network Download)

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Hiragino Sans TC (`冬青黑体繁体中文`)** | `[Subset]` `Hiragino Sans TC.ttc` | Preview subset (12 glyphs) | Traditional Chinese gothic by SCREEN / JIYUKOBO with modern, balanced strokes. |
| **Lantinghei SC / TC (`兰亭黑`)** | `[Subset]` `Lantinghei.ttc` | Preview subset (14 glyphs) | Derived from Founder Lantinghei; modern gothic style formerly used extensively in Keynote presentation themes. |
| **Yuanti SC / TC (`圆体`)** | `[Subset]` `Yuanti.ttc` | Preview subset (25 glyphs) | Rounded gothic in DynaComware/Apple collaboration style with friendly rounded stroke terminals, suited for headings and playful/children's designs. |
| **Kaiti SC / TC / STKaiti (`楷体`)** | `[Subset]` `Kaiti.ttc` | Preview subset (25 glyphs) | Classic Chinese regular script (Kaishu), dignified and graceful, widely used for quotations, classical poetry, and educational materials. |
| **BiauKaiHK / BiauKaiTC (`标楷体`)** | `[Subset]` `BiauKai.ttc` | Preview subset (13 glyphs) | Hong Kong and Taiwan standard educational regular script designed by DynaComware and Apple. |
| **Xingkai SC / TC (`行楷`)** | `[Subset]` `Xingkai.ttc` | Preview subset (25 glyphs) | Calligraphic typeface combining Kaishu structure with the flowing strokes of running script (Xingshu), commonly used in Chinese-style headings and posters. |
| **Libian SC / TC (`隶变`)** | `[Subset]` `Libian.ttc` | Preview subset (25 glyphs) | Stylized clerical script (Lishu) variant with a modern graphic-design decorative feel, suited for ad headings and packaging. |
| **Baoli SC / TC (`报隶`)** | `[Subset]` `Baoli.ttc` | Preview subset (25 glyphs) | Traditional heavy clerical script derived from early newspaper headlines, archaic and stately. |
| **Weibei SC / TC (`魏碑`)** | `[Subset]` `WeibeiSC-Bold.otf`, `WeibeiTC-Bold.otf` | Preview subset (13 / 12 glyphs) | Designed by Arphic Technology; fuses the chiseled edge of Northern Wei stele carvings with a heavy bold structure for striking visual impact. |
| **Hannotate SC / TC (`手札体`)** | `[Subset]` `Hannotate.ttc` | Preview subset (25 glyphs) | Handwritten note-style font designed by DynaComware; natural, casual, and lively. |
| **Hanzipen SC / TC (`翩翩体`)** | `[Subset]` `Hanzipen.ttc` | Preview subset (25 glyphs) | Breezy ballpoint-pen handwriting font designed by DynaComware; light and playful, suited for greeting cards and casual copy. |
| **Wawati SC / TC (`娃娃体`)** | `[Subset]` `WawaSC-Regular.otf`, `WawaTC-Regular.otf` | Preview subset (14 / 12 glyphs) | Classic cute cartoon novelty font from DynaComware with childlike, playful strokes. |
| **Yuppy SC / TC (`雅痞`)** | `[Subset]` `YuppySC-Regular.otf`, `YuppyTC-Regular.otf` | Preview subset (14 / 12 glyphs) | Urban chic handwritten-style gothic from Monotype with lively, bouncing glyph forms. |
| **LingWai SC / TC (`凌慧体`)** | `[Subset]` `LingWaiSC-Medium.otf`, `LingWaiTC-Medium.otf` | Preview subset (14 / 12 glyphs) | Casual handwriting font blending brush-calligraphy spirit with clean modern aesthetics. |
| **SimSong (`简宋`)** | `[Subset]` `SimSong.ttc` | Preview subset (14 glyphs) | Traditional Songti (Regular / Bold) from DynaComware, crisp and formal. |
| **Early SinoType Classic Fonts** | `[Subset]` `华文仿宋.ttf`, `华文黑体.ttf`, `华文细黑.ttf`, `Hei.ttf`, `Kai.ttf` | Preview subset (14 glyphs) | Legacy compatibility files preserved from early macOS versions: STFangsong, STHeiti, STXihei, and early Simplified Heiti/Kaiti. |
| **Early Traditional Chinese Standard Fonts** | `[Subset]` `儷黑 Pro.ttf`, `儷宋 Pro.ttf`, `Apple LiGothic Medium.ttf`, `Apple LiSung Light.ttf` | Preview subset (12 glyphs) | Default Traditional Chinese (Taiwan) sans-serif (LiHei Pro / Apple LiGothic) and serif/Ming (LiSong Pro / Apple LiSung) from early OS X. |

---

### 3. Japanese Fonts

#### 3.1 Full Usable Japanese Fonts

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Hiragino Sans / Kaku Gothic (`冬青黑体`) W0–W9** | `[Core]` `ヒラギノ角ゴシック W0.ttc`, `ヒラギノ角ゴシック W1.ttc`, `ヒラギノ角ゴシック W2.ttc`, `ヒラギノ角ゴシック W3.ttc`, `ヒラギノ角ゴシック W4.ttc`, `ヒラギノ角ゴシック W5.ttc`, `ヒラギノ角ゴシック W6.ttc`, `ヒラギノ角ゴシック W7.ttc`, `ヒラギノ角ゴシック W8.ttc`, `ヒラギノ角ゴシック W9.ttc` | Full (10 files) | Flagship Japanese sans-serif co-created by SCREEN and JIYUKOBO, spanning all 10 weights from W0 (hairline) to W9 (ultra-black); the industry standard for macOS Japanese UI and graphic design in Japan. |
| **Hiragino Mincho ProN (`冬青明朝`)** | `[Core]` `ヒラギノ明朝 ProN.ttc` | Full | High-quality Japanese serif (Mincho) with graceful, sharp kana; alongside Hiragino Sans, widely used in books and premium visual design. |
| **Hiragino Maru Gothic ProN W4 (`冬青圆体`)** | `[Core]` `ヒラギノ丸ゴ ProN W4.ttc` | Full | Rounded sans-serif member of the Hiragino family (W4 weight), combining modern geometry with soft approachability. |
| **Aqua Kana (`.Aqua かな`)** | `[Core]` `AquaKana.ttc` | Full (20,815 glyphs) | Dedicated kana fallback/UI font crafted by JIYUKOBO for macOS's low-level Japanese typesetting. |

#### 3.2 Japanese Font Preview Subsets (`Subsets/`)

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **YuGothic (`游黑体`)** | `[Subset]` `Yu Gothic Bold.otf`, `Yu Gothic Medium.otf` | Preview subset (9 glyphs) | Directed by Osamu Toriumi at JIYUKOBO; modern standard Japanese gothic adopted by both macOS and Windows, suited for long-form screen reading. |
| **YuMincho / +36p Kana (`游明朝体`)** | `[Subset]` `YuMincho.ttc` | Preview subset (17 glyphs) | Modern Mincho designed by JIYUKOBO specifically for extended literary text; slightly reduced kana size increases inter-line breathing room. |
| **YuKyokasho / Yoko (`游教科书体`)** | `[Subset]` `Kyokasho.ttc` | Preview subset (17 glyphs) | Japanese textbook script by JIYUKOBO (including a horizontal-setting variant), faithfully reflecting proper handwritten stroke order and terminals. |
| **Toppan Bunkyu Gothic / Mincho / Midashi (`凸版文久`)** | `[Subset]` `ToppanBunkyuGothicPr6N.ttc`, `ToppanBunkyuMidashiGothicStdN-ExtraBold.otf`, `ToppanBunkyuMinchoPr6N-Regular.otf`, `ToppanBunkyuMidashiMinchoStdN-ExtraBold.otf` | Preview subset (9 glyphs) | Next-generation publishing font family commissioned by Toppan Printing from JIYUKOBO, covering both body text and extra-bold headline (`見出し`) variants. |
| **Tsukushi A/B Maru Gothic (`筑紫 A/B 丸ゴシック`)** | `[Subset]` `TsukushiAMaruGothic.ttc`, `TsukushiBMaruGothic.ttc` | Preview subset (9 glyphs) | Masterpiece by Fontworks (Shigenobu Fujita); variant A takes a classic soft approach while variant B carries vintage movable-type charm with highly distinctive kana. |
| **Klee (`クレー`)** | `[Subset]` `Klee.ttc` | Preview subset (9 glyphs) | Released by Fontworks; blends neat pen handwriting with textbook-script traits, ideal for journals, subtitles, and casual body copy. |
| **BIZ UD Gothic / Mincho** | `[Subset]` `BIZ_UDGothic_stub.ttc`, `BIZ_UDMincho-regular_stub.ttf` | Preview subset (9 glyphs) | Business document fonts developed by Morisawa on Universal Design (UD) principles, maximizing legibility of kanji and numerals. |
| **Osaka / Osaka Mono** | `[Subset]` `Osaka.ttf`, `OsakaMono.ttf` | Preview subset (9 glyphs) | Classic Mac OS 9-era Japanese gothic and monospace fonts (including the nostalgic monospaced coding edition beloved by Japanese programmers). |

---

### 4. Korean Fonts

#### 4.1 Full Usable Korean Fonts

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Apple SD Gothic Neo** | `[Core]` `AppleSDGothicNeo.ttc` | Full (18 faces) | Designed by Sandoll (Korea); modern Korean sans-serif primary system font with 9 symmetric UI weights (Thin through Heavy). |
| **AppleGothic** | `[Supp]` `AppleGothic.ttf` | Full (19,810 glyphs) | Early classic Mac OS X default Korean sans-serif gothic, retained for legacy document compatibility. |
| **AppleMyungjo** | `[Supp]` `AppleMyungjo.ttf` | Full (19,745 glyphs) | Classic Mac Korean Myeongjo (serif) font, retained for traditional publishing and formal document compatibility. |

#### 4.2 Korean Font Preview Subsets (`Subsets/`)

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Baedal Minjok Series (BM Fonts, `外卖的民族`)** | `[Subset]` `BMDoHyeon-Regular.otf`, `BMHanna11yrs-Regular.otf`, `BMHannaAir-Regular.otf`, `BMHannaPro-Regular.otf`, `BMJua-Regular.otf`, `BMKirangHaerang-Regular.otf`, `BMYeongSung-Regular.otf` | Preview subset (13–14 glyphs) | Popular free-for-commercial-use headline font collection co-released by Korea's Woowa Brothers and Sandoll (DoHyeon, Hanna 11yrs/Air/Pro, Jua, KirangHaerang, YeongSung), ubiquitous in Korean posters and variety-show captions. |
| **Nanum Series (`나눔글꼴`)** | `[Subset]` `NanumGothic.ttc`, `NanumMyeongjo.ttc`, `NanumScript.ttc` | Preview subset (13 glyphs) | Korea's flagship open-source font family released by NHN (Naver), comprising Nanum Gothic, Nanum Myeongjo, and Brush/Pen Script. |
| **Traditional & Headline Korean Compatibility Fonts** | `[Subset]` `Gungseouche.ttf`, `HeadlineA.ttf`, `PCmyoungjo.ttf`, `Pilgiche.ttf` | Preview subset (13 glyphs) | Traditional palace brush script (`GungSeo`), heavy headline gothic (`HeadLineA`), classic PC Myeongjo (`PCMyungjo`), and handwritten note script (`PilGi`). |

---

### 5. Latin Sans-Serif

#### 5.1 Full Sans-Serif Fonts in Core & Supplemental Directories

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Avenir / Avenir Next / Condensed** | `[Core]` `Avenir.ttc`, `Avenir Next.ttc`, `Avenir Next Condensed.ttc` | Full (12 faces each) | Masterwork by Adrian Frutiger (Next edition co-refined by Akira Kobayashi); balances geometric elegance with humanist warmth, a staple of Apple Maps, Pages, and modern corporate design. |
| **Optima** | `[Core]` `Optima.ttc` | Full (5 faces) | Distinctive sans-serif by Hermann Zapf infused with the stroke-width modulation of classical Roman inscriptions (a sans-serif with serif poise), refined and regal. |
| **Arial Family** | `[Supp]` `Arial.ttf`, `Arial Bold.ttf`, `Arial Italic.ttf`, `Arial Bold Italic.ttf`, `Arial Black.ttf`, `Arial Narrow.ttf`, `Arial Narrow Bold.ttf`, `Arial Narrow Italic.ttf`, `Arial Narrow Bold Italic.ttf`, `Arial Rounded Bold.ttf`, `Arial Unicode.ttf` | Full | Designed by Robin Nicholas and Patricia Saunders for Monotype; cornerstone of cross-platform compatibility. Note: `Arial Unicode.ttf` contains 50,377 glyphs and was once the broadest-coverage Unicode pan-script font in history. |
| **Futura** | `[Supp]` `Futura.ttc` | Full (5 faces) | Paul Renner's 1927 Bauhaus-influenced geometric sans-serif landmark built from pure circles and sharp triangles, unmistakably modern and futuristic. |
| **Gill Sans** | `[Supp]` `GillSans.ttc` | Full (9 faces) | Classic 1928 humanist sans-serif by Eric Gill, historically iconic for the London Underground and BBC. |
| **DIN Alternate / Condensed** | `[Supp]` `DIN Alternate Bold.ttf`, `DIN Condensed Bold.ttf` | Full | Cool, industrial sans-serif rooted in the German DIN 1451 standard; especially suited for numerical tables, sports posters, and tight display headlines. |
| **Impact** | `[Supp]` `Impact.ttf` | Full | Designed by Geoffrey Lee in 1965 with extremely narrow counters and heavy strokes for maximum headline punch (also famous for internet memes). |
| **PT Sans / Caption / Narrow** | `[Supp]` `PTSans.ttc` | Full (8 faces) | Acclaimed open-source humanist sans-serif by ParaType for the multilingual Russian Federation, co-optimized for both Cyrillic and Latin. |
| **Seravek** | `[Supp]` `Seravek.ttc` | Full (10 faces) | Designed by Eric Olson (Process Type Foundry); a restrained, low-contrast modern sans-serif for UI and editorial typography (one of Apple Books' built-in options). |
| **Skia** | `[Supp]` `Skia.ttf` | Full · Variable | One of the first variable (Multiple Master) sans-serif fonts, developed by Matthew Carter for Apple QuickDraw GX and inspired by ancient Greek inscriptions. |
| **Tahoma / Verdana** | `[Supp]` `Tahoma.ttf`, `Tahoma Bold.ttf`, `Verdana.ttf`, `Verdana Bold.ttf`, `Verdana Italic.ttf`, `Verdana Bold Italic.ttf` | Full | High-legibility screen reading classics created by Matthew Carter for Microsoft, featuring large x-height and open spacing; bedrock fonts of the Web 1.0 era. |
| **Trebuchet MS** | `[Supp]` `Trebuchet MS.ttf`, `Trebuchet MS Bold.ttf`, `Trebuchet MS Italic.ttf`, `Trebuchet MS Bold Italic.ttf` | Full | Humanist sans-serif designed by Vincent Connare for Microsoft in 1996 with slightly playful terminal details. |
| **Microsoft Sans Serif** | `[Supp]` `Microsoft Sans Serif.ttf` | Full (3,053 glyphs) | Traditional system sans-serif supplied by Microsoft for cross-platform document compatibility (with extended multilingual character coverage). |

#### 5.2 Full Sans-Serif Fonts Bundled in Apps & Frameworks

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Druk / Text / Wide** | `[AppSup]` `Druk.ttc` | Full (1,178 glyphs) | Signature work by Commercial Type (Berton Hasebe); extremely condensed or extremely wide display sans-serif family favored by fashion magazines and premium Keynote templates. |
| **Carlito** | `[AppSup]` `Carlito.ttc` | Full (4 faces) | Designed by Łukasz Dziedzic; an open-source humanist sans-serif metric-compatible with Microsoft Calibri, preserving layout fidelity when importing Office documents. |
| **Century Gothic** | `[AppSup]` `CenturyGothic.ttc` | Full (4 faces) | Monotype geometric display and headline sans-serif with circular letterforms; similar in spirit to Futura but with a larger x-height. |
| **Tw Cen MT (Twentieth Century)** | `[AppSup]` `TwentiethCentury.ttc` | Full (4 faces) | Classic American geometric sans-serif designed by Sol Hess, commonly used in modern business presentations. |
| **Stone Sans / Sem** | `[AppSup]` `Stone Sans.ttc` | Full (4 faces) | Versatile family designed by Sumner Stone (ITC) combining humanist warmth with sans-serif clarity (includes semi-serif Sem variant). |
| **Forgotten Futurist** | `[AppSup]` `ForgottenFuturist.ttc` | Full (4 faces) | Clean futuristic sans-serif by Ray Larabie (Typodermic), commonly used in tech-themed Keynote templates. |
| **Scheme** | `[AppSup]` `SchemeBold.otf` | Full | Modern geometric bold sans-serif by Ray Larabie with slightly rounded, mechanical corners. |
| **Asphalt** | `[AppSup]` `AsphaltMedium.otf` | Full | Compact, sturdy display sans-serif by Gareth Hague (Alias) with a contemporary street-signage character. |
| **Journal Sans New** | `[AppSup]` `JournalSansInline.otf` | Full (2,047 glyphs) | Designed by ParaType (with an inline engraved effect), adding decorative linework while retaining editorial sans-serif structure. |
| **Coolvetica** | `Slideshows.framework/.../Fonts/Coolvetica.ttf` | Full | Tight, rounded sans-serif by Ray Larabie inspired by 1970s American retro headlines (resembling tightly tracked Helvetica). |
| **Proxima Nova (Bold)** | `Slideshows.framework/.../Fonts/Proxima Nova Bold.ttf` | Full | Modern geometric-humanist hybrid sans-serif by Mark Simonson that has dominated web UI and media design for over a decade. |
| **Lato (Light / Regular)** | `Ruby.framework/.../darkfish/fonts/` `Lato-Light.ttf`, `Lato-LightItalic.ttf`, `Lato-Regular.ttf`, `Lato-RegularItalic.ttf` | Full | Warm humanist sans-serif designed by Łukasz Dziedzic, bundled with the Ruby RDoc template. |
| **Source Sans 3 (Italic)** | `PassKitUIFoundation.framework/.../SourceSans3-Italic.ttf` | Full | Celebrated open-source UI sans-serif italic designed by Paul D. Hunt at Adobe, used for secondary text in PassKit UI. |

#### 5.3 Latin Sans-Serif Preview Subsets (`Subsets/`)

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Founders Grotesk Family** | `[Subset]` `FoundersGrotesk.ttc`, `FoundersGroteskCondensed.ttc`, `FoundersGroteskText.ttc` | Preview subset (15 glyphs) | Masterwork by Klim Type Foundry (Kris Sowersby, New Zealand), paying homage to late 19th-century Anglo-American grotesques with both historical texture and contemporary sharpness. |
| **Graphik / Graphik Compact** | `[Subset]` `Graphik.ttc`, `GraphikCompact.ttc` | Preview subset (15 glyphs) | Designed by Commercial Type (Christian Schwartz); minimalist, versatile Swiss-style modern sans-serif widely used in brand identity and UI. |
| **Proxima Nova** | `[Subset]` `ProximaNova.ttc` | Preview subset (15 glyphs) | Full-family edition of Mark Simonson's widely popular all-purpose modern sans-serif. |

---

### 6. Latin Serif & Slab Serif

#### 6.1 Full Serif Fonts in Core & Supplemental Directories

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Palatino** | `[Core]` `Palatino.ttc` | Full (4 faces) | Graceful old-style serif designed by Hermann Zapf in 1949 inspired by Renaissance humanist book hands; a classic choice for long-form typesetting. |
| **Times / Times New Roman** | `[Core]` `Times.ttc`; `[Supp]` `Times New Roman.ttf`, `Times New Roman Bold.ttf`, `Times New Roman Italic.ttf`, `Times New Roman Bold Italic.ttf` | Full | The most famous newspaper serif in history, directed by Stanley Morison for Britain's *The Times*; `Times.ttc` is Apple's classic edition and the latter is the Microsoft/Monotype standard edition. |
| **Baskerville** | `[Supp]` `Baskerville.ttc` | Full (6 faces) | Pinnacle of 18th-century transitional serif design by John Baskerville of England; refined and dignified, widely seen in luxury publishing and branding. |
| **Georgia** | `[Supp]` `Georgia.ttf`, `Georgia Bold.ttf`, `Georgia Italic.ttf`, `Georgia Bold Italic.ttf` | Full | Transitional serif crafted by Matthew Carter specifically for Microsoft screen reading; generous x-height and sturdy serifs yield superb web readability. |
| **Didot / Bodoni 72** | `[Supp]` `Didot.ttc`, `Bodoni 72.ttc`, `Bodoni 72 OS.ttc`, `Bodoni 72 Smallcaps Book.ttf` | Full | The two flagship late-18th-century Modern / Didone serifs, with extreme stroke contrast and flat hairline serifs; iconic in fashion magazines (such as *Vogue*). |
| **Big Caslon** | `[Supp]` `BigCaslon.ttf` | Full | Display-heading revival by Matthew Carter based on William Caslon's types, rich with historical and literary atmosphere. |
| **Hoefler Text** | `[Supp]` `Hoefler Text.ttc` | Full (4 faces) | Versatile classic old-style serif designed by Jonathan Hoefler for Apple with rich ligatures and small caps; a signature font of early Apple systems. |
| **Cochin** | `[Supp]` `Cochin.ttc` | Full (4 faces) | Refined serif rooted in 18th-century French copperplate engraving, with tall ascenders, small x-height, and vintage elegance. |
| **Charter** | `[Supp]` `Charter.ttc` | Full (6 faces) | Sturdy serif designed by Matthew Carter in 1987 for early low-resolution laser printers; still performs remarkably well for long-form screen reading today. |
| **Iowan Old Style** | `[Supp]` `Iowan Old Style.ttc` | Full (4 faces) | Designed by John Downer (Bitstream); a built-in Apple Books classic body serif with open counters and crisp structure. |
| **Athelas** | `[Supp]` `Athelas.ttc` | Full (4 faces) | Designed by TypeTogether; a warm, graceful modern old-style serif built specifically for literary works and extended reading. |
| **Marion** | `[Supp]` `Marion.ttc` | Full (3 faces) | Modern serif by Ray Larabie with crisp, slightly chiseled accents. |
| **PT Serif / Caption** | `[Supp]` `PTSerif.ttc`, `PTSerifCaption.ttc` | Full (4 / 2 faces) | Multilingual serif companion to PT Sans from ParaType (Caption is tuned for very small point sizes). |
| **Rockwell** | `[Supp]` `Rockwell.ttc` | Full (4 faces) | 1934 Monotype geometric slab serif classic with strong monolinear strokes, frequently used for posters and bold display headings. |
| **Superclarendon** | `[Supp]` `SuperClarendon.ttc` | Full (12 faces) | Expansive modern Clarendon slab-serif family by Ray Larabie featuring bracketed serifs and 6 weights, blending vintage and modern character. |
| **American Typewriter** | `[Supp]` `AmericanTypewriter.ttc` | Full (6 faces) | Famous 1974 ITC proportional (non-monospaced) typewriter-style serif, famously used in the "I ♥ NY" logo. |
| **Kefa III** | `[Supp]` `KefaIII.ttf` | Full · Variable | Variable slab serif redesigned by Black[Foundry] (Jérémie Hornus, Gaëtan Baehr), fusing Latin calligraphic warmth with Ethiopic letterform traits (replaces legacy `Kefa.ttc`). |

#### 6.2 Full Serif Fonts Bundled in Apps & Frameworks

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Garamond** | `[AppSup]` `Garamond.ttc` | Full (4 faces) | Classic old-style serif honoring 16th-century French punchcutter Claude Garamond; literary, graceful, and one of the most celebrated book types ever made. |
| **Book Antiqua** | `[AppSup]` `BookAntiqua.ttc` | Full (4 faces) | Document-compatibility serif developed by Monotype based on Hermann Zapf's Palatino, common in Word and Pages. |
| **Bookman Old Style** | `[AppSup]` `BookmanOldStyle.ttc` | Full (4 faces) | Revival of a late-19th-century Scottish serif; wide, generous letterforms with strong readability. |
| **Century Schoolbook** | `[AppSup]` `CenturySchoolbook.ttc` | Full (4 faces) | High-legibility serif designed by Morris Fuller Benton in 1919 for U.S. elementary school textbooks; also used for U.S. Supreme Court opinions. |
| **Bodoni SvtyTwo (ITC TT)** | `[AppSup]` `Bodoni SvtyTwo.ttc`, `Bodoni SvtyTwo OS.ttc`, `Bodoni SvtyTwo SC Book.ttf` | Full | ITC edition of the Bodoni 72 family (standard, oldstyle figures, and small caps), used by iWork. |
| **Fakt Slab Stencil Pro** | `[AppSup]` `FaktSlabStencilPro-medium.otf` | Full (2,548 glyphs) | Designed by OurType (Thomas Thiemich), combining slab serifs with stencil cutouts for a strong industrial-design aesthetic. |
| **The Hand Serif** | `[AppSup]` `TheHandSerif-semibold.otf` | Full (1,805 glyphs) | Artisanal slab serif by Julien Saurin & Fanny Coulez with warm, irregular hand-carved strokes. |
| **Balega** | `[AppSup]` `BalegaRegular.otf` | Full | Expressive display typeface designed by Jürgen Weltin for Linotype featuring sharp wedge serifs. |
| **ADT Garamond** | `AgentCanvasUICore.framework/.../ADTGaramond.ttf` | Full · Variable | Custom 2026 Apple Inc. internal variable Garamond serif (covering Light through Black weights), used for rendering in the AgentCanvasUICore framework. |

#### 6.3 Latin Serif & Slab Serif Preview Subsets (`Subsets/`)

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Canela / Deck / Text** | `[Subset]` `Canela.ttc`, `CanelaDeck.ttc`, `CanelaText.ttc` | Preview subset (15 glyphs) | Designed by Commercial Type (Miguel Reyes); an elegant "nearly serifless" display and text family poised delicately between sans-serif and ultra-fine serif. |
| **Domaine Display** | `[Subset]` `DomaineDisplay.ttc` | Preview subset (15 glyphs) | Signature release by Klim Type Foundry (Kris Sowersby); luxury magazine headline serif blending contemporary polish with classic curves. |
| **Publico Headline / Text** | `[Subset]` `PublicoHeadline.ttc`, `PublicoText.ttc` | Preview subset (15 glyphs) | Crisp modern editorial news serif designed by Commercial Type for the *Público* newspaper. |
| **Produkt** | `[Subset]` `Produkt.ttc` | Preview subset (92 glyphs) | Tough, rounded geometric slab-serif family designed by Commercial Type (Christian Schwartz). |
| **Brill** | `[Subset]` `Brill-Roman.ttf`, `Brill-Italic.ttf` | Preview subset (28 glyphs · Variable) | High-end scholarly serif commissioned from Tiro Typeworks (John Hudson) by Brill Academic Publishers, packed with classical studies, Ancient Greek, Latin Extended phonetics, and linguistic symbols. |
| **Kefa** | `[Subset]` `Kefa.ttc` | Preview subset (82 glyphs) | Legacy compatibility subset for the first-generation Kefa slab serif designed by Jérémie Hornus. |
| **Katari** | `[Subset]` `Katari.ttc` | Preview subset (15 glyphs) | Casual serif family by Erin McLaughlin with handwritten warmth and playful charm (8 faces). |

---

### 7. Monospace & Coding

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **SF Mono** | `[Terminal]` `SF-Mono-Light.otf`, `SF-Mono-LightItalic.otf`, `SF-Mono-Regular.otf`, `SF-Mono-RegularItalic.otf`, `SF-Mono-Medium.otf`, `SF-Mono-MediumItalic.otf`, `SF-Mono-Semibold.otf`, `SF-Mono-SemiboldItalic.otf`, `SF-Mono-Bold.otf`, `SF-Mono-BoldItalic.otf`, `SF-Mono-Heavy.otf`, `SF-Mono-HeavyItalic.otf` | Full (12 files) | Official monospaced version of Apple San Francisco; 6 weights with italics, bundled inside Terminal.app and the default code font in Xcode. |
| **SF Mono Terminal** | `[Terminal]` `SFMono-Terminal.ttf`, `SFMonoItalic-Terminal.ttf` | Full · Variable | Variable font edition packaged specifically for macOS Terminal.app, supporting dynamic weight adjustment and an expanded terminal symbol set (1,640 glyphs). |
| **Menlo** | `[Core]` `Menlo.ttc` | Full (4 faces) | Customized by Bitstream (Jim Lyles) from DejaVu Sans Mono for Apple; the default terminal and coding font in Mac OS X 10.6–10.11, with extensive symbol coverage. |
| **Monaco** | `[Core]` `Monaco.ttf` | Full | Designed by Susan Kare and Kris Holmes; the classic coding font of the original Mac, famed for its distinctive parentheses and unmistakable zero/O differentiation. |
| **Courier** | `[Core]` `Courier.ttc` | Full (4 faces) | Pioneering monospaced typeface designed by Howard Kettler in 1955 for IBM typewriters; Apple's classic system-bundled edition. |
| **Courier New** | `[Supp]` `Courier New.ttf`, `Courier New Bold.ttf`, `Courier New Italic.ttf`, `Courier New Bold Italic.ttf` | Full | Slightly lighter cross-platform edition of Courier by Monotype (standard for screenplays and official documents). |
| **Andale Mono** | `[Supp]` `Andale Mono.ttf` | Full | Designed by Steve Matteson for Monotype; a high-differentiation monospace crafted for terminal emulation and source code. |
| **PT Mono** | `[Supp]` `PTMono.ttc` | Full (2 faces) | Monospaced member of ParaType's open-source PT family; compact proportions well-suited to tabular data and financial forms. |
| **Source Code Pro** | `Ruby.framework/.../darkfish/fonts/SourceCodePro-Regular.ttf`, `SourceCodePro-Bold.ttf` | Full | Wildly popular open-source coding monospace designed by Paul D. Hunt at Adobe, embedded in the Ruby RDoc template. |
| **Spot Mono** | `[Subset]` `SpotMono.ttc` | Preview subset (15 glyphs) | Characterful modern monospace by Schick Toikka featuring rounded geometry and subtle stroke modulation. |

---

### 8. Script, Handwriting & Display

#### 8.1 Full Script & Display Fonts in Core & Supplemental Directories

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Zapfino** | `[Supp]` `Zapfino.ttf` | Full | Landmark digital calligraphic script co-developed by Hermann Zapf and Apple, featuring extraordinarily rich contextual ligatures and swash alternates. |
| **Snell Roundhand** | `[Supp]` `SnellRoundhand.ttc` | Full (3 faces) | Classic copperplate script designed by Matthew Carter in 1966 and named after 17th-century writing master Charles Snell; common on formal invitations and certificates. |
| **Apple Chancery** | `[Supp]` `Apple Chancery.ttf` | Full | Renaissance italic calligraphic script (Chancery Cursive) designed by Kris Holmes in 1994 for Apple QuickDraw GX, elegant and rich in ligatures. |
| **Brush Script MT** | `[Supp]` `Brush Script.ttf` | Full | Classic connected brush script designed by Robert E. Smith in 1942, radiating 1950s American retro signage nostalgia. |
| **Bradley Hand** | `[Supp]` `Bradley Hand Bold.ttf` | Full | Graceful, casual felt-tip handwriting font designed by Richard Bradley. |
| **SignPainter** | `[Supp]` `SignPainter.ttc` | Full (2 faces) | American hand-painted storefront signwriter script (HouseScript) by House Industries, brimming with vintage commercial energy. |
| **Marker Felt** | `[Core]` `MarkerFelt.ttc` | Full (2 faces) | Medium-width felt-marker handwriting font; served for years as the default font in early iOS Notes. |
| **Noteworthy** | `[Core]` `Noteworthy.ttc` | Full (2 faces) | Neater, cleaner handwriting font introduced in iOS/macOS Notes as the successor to Marker Felt. |
| **Chalkboard / SE / Chalkduster** | `[Supp]` `Chalkboard.ttc`, `ChalkboardSE.ttc`, `Chalkduster.ttf` | Full | The first two are friendly cartoon sans-serif handwriting fonts (often used as alternatives to Comic Sans); `Chalkduster` is a textured blackboard display face with authentic chalk dust grain. |
| **Comic Sans MS** | `[Supp]` `Comic Sans MS.ttf`, `Comic Sans MS Bold.ttf` | Full | Comic-bubble handwriting font designed by Vincent Connare for Microsoft in 1994; essential for cross-platform document compatibility. |
| **Copperplate** | `[Supp]` `Copperplate.ttc` | Full (3 faces) | Classic all-caps inscription typeface (with tiny wedge serifs) designed by Frederic Goudy in 1901; common on law-firm stationery, business cards, and award certificates. |
| **Papyrus** | `[Supp]` `Papyrus.ttc` | Full (2 faces) | Rough-edged handwritten display font designed by Chris Costello evoking papyrus texture (famous from the *Avatar* poster). |
| **Herculanum** | `[Supp]` `Herculanum.ttf` | Full | Ancient-style display font designed by Adrian Frutiger, inspired by fresco handwriting discovered in the ruins of Roman Herculaneum near Pompeii. |
| **Luminari** | `[Supp]` `Luminari.ttf` | Full | Fantasy-vintage display font by Canada Type (Philip Bouwsma) blending medieval Uncial calligraphy with modern display styling. |
| **Trattatello** | `[Supp]` `Trattatello.ttf` | Full | Italian Renaissance manuscript/cursive-inspired typeface by James Grieshaber, full of antique parchment charm. |
| **Phosphate** | `[Supp]` `Phosphate.ttc` | Full (2 faces: Inline / Solid) | 1970s geometric Art Deco all-caps headline font by International Typefounders, frequently featured in Apple video and poster templates. |
| **Academy Engraved LET** | `[Supp]` `Academy Engraved LET Fonts.ttf` | Full | Classic Letraset engraved-shadow Roman display face suited for luxury invitations and crests. |
| **Party LET** | `[Supp]` `PartyLET-plain.ttf` | Full | Cheerful, whimsical decorative display font by Letraset, commonly used for party posters and birthday cards. |
| **Savoye LET** | `[Supp]` `Savoye LET.ttc` | Full (2 faces) | Tall, slender, graceful vertical connected script by Letraset. |

#### 8.2 Full Script & Display Fonts Bundled in Apps & Frameworks

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Hopper Script** | `[AppSup]` `Hopper Script.ttf`; `Slideshows.framework/.../HopperScript.ttf` | Full | Graceful handwriting font co-developed by P22 and Apple based on the actual handwriting of painter Edward Hopper (identical content in both directories). |
| **Dear Joe Four** | `[AppSup]` `DearJoe.ttc` | Full (830 glyphs) | Modern pen handwriting font by JOEBOB graphics (JJW van der Ham) with authentic natural feel and rich alternate glyphs. |
| **SchoolHouse Cursive B / Printed A** | `[AppSup]` `SchoolHouse Cursive B.ttf`, `SchoolHouse Printed A.ttf` | Full | Standard American elementary-school handwriting models for cursive and block printing. |
| **Bank Gothic** | `[AppSup]` `BankGothic.ttc` | Full (2 faces) | Boxy, sci-fi/financial all-caps sans-serif headline font designed by Morris Fuller Benton in the 1930s. |
| **Blair Medium (ITC)** | `[AppSup]` `Blair Medium.ttf` | Full | Wide geometric all-caps decorative sans-serif, common in modern luxury branding and minimalist headlines. |
| **Capitals** | `[AppSup]` `Capitals.ttf` | Full | Classic all-caps (with caps/small-caps) high-contrast serif headline font designed by Kris Holmes & Charles Bigelow for Apple. |
| **Bebas Neue** | `[AppSup]` `BebasNeue.otf` | Full | Wildly popular condensed all-caps display sans-serif by Ryoichi Tsunekawa; a perennial favorite for posters and film covers. |
| **Blackmoor LET** | `[AppSup]` `Blackmoor LET Fonts.ttf` | Full | Classic Letraset blackletter display font evoking solemn medieval European heritage. |
| **Bordeaux Roman Bold LET** | `[AppSup]` `Bordeaux Roman Bold LET Fonts.ttf` | Full | High-contrast curved Art Deco Roman display face by Letraset. |
| **Braganza** | `[AppSup]` `Braganza.ttf` | Full (1,267 glyphs) | Ornate vintage engraved display typeface carried forward from Apple's iLife / iDVD era. |
| **Jazz LET** | `[AppSup]` `Jazz LET Fonts.ttf` | Full | Dynamic hand-drawn, diagonally cut display font by Letraset evoking vintage jazz posters. |
| **Mona Lisa Solid ITC TT** | `[AppSup]` `Mona Lisa Solid ITC TT.ttf` | Full | Ultra-condensed, dramatic all-caps typeface inspired by 1920s Art Deco posters. |
| **Portago ITC TT** | `[AppSup]` `PortagoITC TT.ttf` | Full | Rugged headline serif from ITC featuring weathered edges and industrial stencil cuts. |
| **Princetown LET** | `[AppSup]` `Princetown LET Fonts.ttf` | Full | Classic double-outlined collegiate athletic-apparel / varsity sweatshirt all-caps font. |
| **Santa Fe LET** | `[AppSup]` `Santa Fe LET Fonts.ttf` | Full | Decorative italic display font with Southwestern flair and lively dry-brush energy. |
| **Synchro LET** | `[AppSup]` `Synchro LET Fonts.ttf` | Full | Pixel-inspired retro-tech display font evoking early computer punch cards and digital readouts. |

#### 8.3 Script & Display Preview Subsets (`Subsets/`)

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Dash** | `[Subset]` `Dash.ttc` | Preview subset (54 glyphs) | Designed by Typotheque (Petra Dočekalová); a modern educational connected handwriting font modeling four distinct writing speeds (includes Practice / Regular). |
| **Quotes Caps / Script** | `[Subset]` `QuotesCaps-Regular.otf`, `QuotesScript-Regular.otf` | Preview subset (15 glyphs) | Retro hand-lettered signboard capitals paired with bold connected brush script from Argentina's Sudtipos. |
| **Sauber Script** | `[Subset]` `SauberScript.ttc` | Preview subset (17 glyphs) | Designed by Typejockeys (Michael Hochleitner); crisp connected script reminiscent of 1950s vintage brand logos. |

---

### 9. Middle Eastern, Semitic & Caucasian Scripts (Arabic, Persian/Urdu, Hebrew, Armenian, Georgian)

#### 9.1 Arabic, Persian & Urdu

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **SF Arabic / Rounded** | `[Core]` `SFArabic.ttf`, `SFArabicRounded.ttf` | Full · Variable | Official modern Arabic UI font designed by Apple (including a rounded variant), seamlessly matching the height and rhythm of SF Pro Latin. |
| **Geeza Pro** | `[Core]` `GeezaPro.ttc` | Full (7 faces) | Long-standing core Arabic serif/Naskh font on macOS, serving both system UI and body reading. |
| **DecoType Nastaleeq Urdu UI** | `[Core]` `DecoTypeNastaleeqUrdu.ttc` | Full (53,137 glyphs) | High-complexity smart typesetting font engineered by Mirjam Somers / DecoType, dedicated to traditional cascading Persian Nastaliq calligraphy for Urdu. |
| **Noto Nastaliq Urdu** | `[Core]` `NotoNastaliq.ttc` | Full (1,138 glyphs) | Cross-platform Urdu Nastaliq calligraphic font developed by Monotype for Google's Noto family. |
| **macOS Supplemental Arabic Fonts** | `[Supp]` `Al Nile.ttc`, `Al Tarikh.ttc`, `AlBayan.ttc`, `Baghdad.ttc`, `Beirut.ttc`, `Damascus.ttc`, `DecoTypeNaskh.ttc`, `Diwan Kufi.ttc`, `Diwan Thuluth.ttf`, `Farah.ttc`, `Farisi.ttf`, `KufiStandardGK.ttc`, `Mishafi.ttf`, `Mishafi Gold.ttf`, `Muna.ttc`, `Nadeem.ttc`, `Sana.ttc`, `Waseem.ttc` | Full (18 files) | Spans Arabic calligraphic traditions including Naskh body styles (`Al Bayan`, `Damascus`, `DecoTypeNaskh`), Kufic (`Diwan Kufi`, `KufiStandardGK`, `Sana`), Thuluth (`Diwan Thuluth`), Persian style (`Farisi`), and ornamental Quranic manuscript styles (`Mishafi` / `Mishafi Gold`). |
| **iWork Application Support Arabic Fonts** | `[AppSup]` `AlFirat.ttc`, `AlKhalil.ttc`, `AlRafidain.ttc`, `AlRafidainAlFanni.ttc`, `Algiers.ttc`, `Basra.ttc`, `Dijla.ttc`, `KoufiAbjadi.ttc`, `Laimoon.ttc`, `Nisan.ttc`, `Raya.ttc`, `Somer.ttc`, `Yaziji.ttc`, `Zawra.ttc` | Full (14 files) | 14 classic Arabic fonts included by Apple for iWork and Middle Eastern document compatibility, mostly named after regional rivers, cities, and months (e.g., Euphrates `AlFirat`, Tigris `Dijla`). |
| **Myriad Arabic** | `[Subset]` `MyriadArabic.ttc` | Preview subset (26 glyphs) | Arabic extension of Adobe's classic humanist sans-serif Myriad (Robert Slimbach / Carol Twombly). |
| **Kigelia Arabic** | `[Subset]` `KigeliaArabic.ttc` | Preview subset (45 glyphs) | Designed by Jamra Patel; companion font tailored for African languages written in Arabic script (Ajami). |
| **Baloo Bhaijaan** | `[Subset]` `BalooBhaijaanUrdu-Regular.ttf` | Preview subset (41 glyphs) | Plump, rounded, playful Arabic and Urdu display font from Ek Type. |

#### 9.2 Hebrew, Armenian & Georgian

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **SF Hebrew / Rounded** | `[Core]` `SFHebrew.ttf`, `SFHebrewRounded.ttf` | Full · Variable | Official modern Hebrew system UI sans-serif font designed by Apple (including a rounded variant). |
| **Arial Hebrew** | `[Core]` `ArialHB.ttc` | Full (9 faces) | Includes variants such as `Arial Hebrew` and `Arial Hebrew Scholar`; long-time core Hebrew font on macOS. |
| **Supplemental Hebrew Fonts** | `[Supp]` `Corsiva.ttc`, `NewPeninimMT.ttc`, `Raanana.ttc` | Full (3 files) | Provides calligraphic italic `Corsiva Hebrew`, classic sans-serif `New Peninim MT`, and serif-styled `Raanana`. |
| **SF Armenian / Rounded** | `[Core]` `SFArmenian.ttf`, `SFArmenianRounded.ttf` | Full · Variable | Official modern Armenian UI font from Apple. |
| **Noto Sans Armenian** | `[Core]` `NotoSansArmenian.ttc` | Full | System-bundled Armenian sans-serif font designed by Monotype. |
| **Mshtakan** | `[Supp]` `Mshtakan.ttc` | Full (4 faces) | Traditional Armenian serif font designed by noted linguist/type designer Michael Everson. |
| **SF Georgian / Rounded** | `[Core]` `SFGeorgian.ttf`, `SFGeorgianRounded.ttf` | Full · Variable | Official modern Georgian UI font from Apple. |

---

### 10. South Asian Scripts (Indic Scripts & Tibetan)

#### 10.1 Full Usable South Asian & Tibetan Fonts

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **SF India (9 Indic System Families)** | `[Core]` `SFIndia.ttc` | Full · Variable | System variable font integrated by Apple in 2025; a single file bundling 9 Indic system UI fonts: `.SF Bangla`, `.SF Devanagari`, `.SF Gujarati`, `.SF Gurmukhi`, `.SF Kannada`, `.SF Malayalam`, `.SF Odia`, `.SF Tamil`, and `.SF Telugu`. |
| **Kohinoor Series** | `[Core]` `Kohinoor.ttc`, `KohinoorBangla.ttc`, `KohinoorGujarati.ttc`, `KohinoorTelugu.ttc` | Full (5 faces each) | Designed by Indian Type Foundry (Satya Rajpurohit et al.); modern, highly readable multi-weight Indic flagships covering Devanagari, Bengali, Gujarati, and Telugu. |
| **Mukta Mahee** | `[Core]` `MuktaMahee.ttc` | Full (7 faces) | High-quality open-source font designed by Ek Type; the system-bundled edition focuses on Gurmukhi (Punjabi). |
| **Noto Sans Kannada / Oriya** | `[Core]` `NotoSansKannada.ttc`, `NotoSansOriya.ttc` | Full | Designed by Monotype; core system sans-serif fonts for Kannada and Odia (Oriya). |
| **MN / Sangam MN Series** | `[Supp]` `Bangla MN.ttc`, `Bangla Sangam MN.ttc`, `Devanagari Sangam MN.ttc`, `Gujarati Sangam MN.ttc`, `Gurmukhi MN.ttc`, `Gurmukhi Sangam MN.ttc`, `InaiMathi-MN.ttc`, `Kannada MN.ttc`, `Kannada Sangam MN.ttc`, `Malayalam MN.ttc`, `Malayalam Sangam MN.ttc`, `Oriya MN.ttc`, `Oriya Sangam MN.ttc`, `Sinhala MN.ttc`, `Sinhala Sangam MN.ttc`, `Tamil MN.ttc`, `Tamil Sangam MN.ttc`, `Telugu MN.ttc`, `Telugu Sangam MN.ttc` | Full (19 files) | Classic dual series created by Murasu Systems (Muthu Nedumaran, Malaysia), covering nearly all major scripts of India and Sri Lanka (Sinhala); `MN` leans traditional/serif while `Sangam MN` is modern sans-serif; `InaiMathi` is a modern Tamil sans-serif; `Tamil Sangam MN.ttc` also includes Grantha. |
| **ITF / MT Devanagari, Gujarati & Gurmukhi** | `[Supp]` `DevanagariMT.ttc`, `GujaratiMT.ttc`, `Gurmukhi.ttf`, `ITFDevanagari.ttc`, `Shree714.ttc` | Full (5 files) | Early Monotype classics (MT series), ITF Devanagari for Hindi/Marathi, and the classic Shree Devanagari 714. |
| **Tibetan (Kailasa / Kokonor)** | `[Supp]` `Kailasa.ttc`, `Kokonor.ttf` | Full (2 files) | Classic headed Tibetan (Uchen) printing fonts designed by Steve Hartwell and Jiro Nomura, named after Mount Kailash (`Kailasa`) and Qinghai Lake (`Kokonor`). |

#### 10.2 South Asian Script Preview Subsets (`Subsets/`)

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **October Series (28 files)** | `[Subset]` `OctoberIndia.otf` (variable), `October{Devanagari,Gujarati,Gurmukhi,Kannada,MeeteiMayek,Odia,OlChiki,Tamil,Telugu}.ttc` (9 regular files), `OctoberCondensed*.ttc` (9 condensed files), `OctoberCompressed*.ttc` (9 compressed files) | Preview subset (12–166 glyphs) | Large industrial rounded multiscript family by Typotheque (Peter Biľak et al.), engineered for road signage and high legibility across 9 major and minority Indic scripts. |
| **November Series** | `[Subset]` `NovemberIndia.otf`, `NovemberBanglaTraditional.ttf` | Preview subset (variable) | High-clarity pan-Indic font family designed by Typotheque for wayfinding systems and long-form reading. |
| **Tiro Classical Publishing Series (8 files)** | `[Subset]` `TiroBangla.ttc`, `TiroGurmukhi.ttc`, `TiroHindi.ttc`, `TiroKannada.ttc`, `TiroMarathi.ttc`, `TiroSanskrit.ttc`, `TiroTamil.ttc`, `TiroTelugu.ttc` | Preview subset (12–29 glyphs) | Top-tier traditional publishing serif style designed by Tiro Typeworks (John Hudson, Fiona Ross et al.), especially suited for Sanskrit, Hindi, and poetry typesetting. |
| **Baloo 2 Rounded Display Family (9 files)** | `[Subset]` `Baloo-Devanagari.ttc`, `BalooBhai-Gujarati.ttc`, `BalooBhainaOdia.ttc`, `BalooChettanMalayalam.ttc`, `BalooDaBanga.ttc`, `BalooPaajiGurmukhi.ttc`, `BalooTammaKannada.ttc`, `BalooTammuduTelugu.ttc`, `BalooThambiTamil.ttc` | Preview subset (12–16 glyphs) | Ultra-rounded display family by Ek Type combining regional Indic script warmth with bold poster presence. |
| **Sama Series (6 files)** | `[Subset]` `SamaDevanagari.ttc`, `SamaGujarati.ttc`, `SamaGurmukhi.ttc`, `SamaKannada.ttc`, `SamaMalayalam.ttc`, `SamaTamil.ttc` | Preview subset (12–16 glyphs) | High-contrast multiscript headline display series by Ek Type blending traditional calligraphy with modern rhythm. |
| **Mukta Open-Source Family** | `[Subset]` `Mukta-Devanagari.ttc`, `MuktaMalar-Tamil.ttc`, `MuktaVaani-Gujarati.ttc` | Preview subset (13–15 glyphs) | Modern open-source multiscript sans-serif family by Ek Type (covering Devanagari, Tamil, and Gujarati). |
| **Lava Series** | `[Subset]` `LavaDevanagari.ttc`, `LavaKannada.ttc`, `LavaTelugu.ttc` | Preview subset (15–16 glyphs) | Serif fonts developed by Typotheque specifically for long-form magazine reading (Devanagari, Kannada, Telugu). |
| **Arima / Akaya Series** | `[Subset]` `ArimaKoshi.ttc`, `ArimaMadurai.ttc`, `AkayaKannada.ttf`, `AkayaTelivigala.ttf` | Preview subset (13–16 glyphs) | Arima is a soft display face developed by NDISCOVER (Malayalam/Tamil); Akaya provides light, playful hand-drawn Kannada and Telugu faces. |
| **Other South Asian Specialized Fonts** | `[Subset]` `AdelleSans.ttc`, `AnnaiMN.ttf`, `CambayDevanagari.ttc`, `GotuDevanagari-Regular.ttf`, `Hubballi.otf`, `JainiDevanagari-Regular.ttf`, `JainiPurvaDevanagari-Regular.ttf`, `Kavivanar.ttf`, `LahoreGurmukhi.ttc`, `Maku-Devanagari.ttc`, `Modak-Devanagari.ttf`, `NotoSerifKannada.ttc`, `PadyakkeExpandedOne.otf`, `Shobhika-Devanagari.ttc`, `TamilSangam-MN.ttc` | Preview subset (12–60 glyphs) | Includes TypeTogether `Adelle Sans` Devanagari, IIT Bombay academic font `Shobhika`, Jain-manuscript-based `Jaini`, rounded Devanagari `Modak`, monolinear modern `Gotu`, expanded display `Padyakke Expanded One`, handwritten `Hubballi` and `Maku`, `Lahore Gurmukhi`, and modern Tamil fonts `Annai MN` and `Kavivanar`. |

<details>
<summary>Expand: Complete list of all 28 October preview subset filenames</summary>

- `OctoberIndia.otf`
- `OctoberDevanagari.ttc`, `OctoberGujarati.ttc`, `OctoberGurmukhi.ttc`, `OctoberKannada.ttc`, `OctoberMeeteiMayek.ttc`, `OctoberOdia.ttc`, `OctoberOlChiki.ttc`, `OctoberTamil.ttc`, `OctoberTelugu.ttc`
- `OctoberCondensedDevanagari.ttc`, `OctoberCondensedGujarati.ttc`, `OctoberCondensedGurmukhi.ttc`, `OctoberCondensedKannada.ttc`, `OctoberCondensedMeeteiMayek.ttc`, `OctoberCondensedOdia.ttc`, `OctoberCondensedOlChiki.ttc`, `OctoberCondensedTamil.ttc`, `OctoberCondensedTelugu.ttc`
- `OctoberCompressedDevanagari.ttc`, `OctoberCompressedGujarati.ttc`, `OctoberCompressedGurmukhi.ttc`, `OctoberCompressedKannada.ttc`, `OctoberCompressedMeeteiMayek.ttc`, `OctoberCompressedOdia.ttc`, `OctoberCompressedOlChiki.ttc`, `OctoberCompressedTamil.ttc`, `OctoberCompressedTelugu.ttc`

</details>

---

### 11. Southeast Asian Scripts (Thai, Myanmar, Khmer, Lao, Vietnamese Chữ Nôm)

#### 11.1 Full Usable Southeast Asian Fonts

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Thonburi / Thonburi UI** | `[Core]` `ThonburiUI.ttc`; `[Supp]` `Thonburi.ttc` | Full | macOS's default traditional looped Thai UI and body font. |
| **Sukhumvit Set** | `[Supp]` `SukhumvitSet.ttc` | Full (6 faces) | Modern loopless Thai sans-serif designed by Anuthin Wongsunkakon, resembling Latin sans-serifs; extremely popular in Thai advertising and UI design. |
| **Classic macOS Thai Fonts** | `[Supp]` `Ayuthaya.ttf`, `Krungthep.ttf`, `Sathu.ttf`, `Silom.ttf` | Full (4 files) | Classic Thai fonts named after ancient capitals and places in Thailand (corresponding to modern monospace, traditional newspaper, rounded, and heavy display styles, respectively). |
| **Myanmar (Burmese)** | `[Core]` `NotoSansMyanmar.ttc`, `NotoSerifMyanmar.ttc`; `[Supp]` `Myanmar MN.ttc`, `Myanmar Sangam MN.ttc` | Full (4 files) | Core system-bundled Noto sans/serif pair (including Zawgyi-compatible family names) plus Murasu's supplemental MN / Sangam MN fonts. |
| **Khmer** | `[Supp]` `Khmer MN.ttc`, `Khmer Sangam MN.ttf` | Full (2 files) | Classic Cambodian Khmer pair designed by Murasu Systems (ornamental serif-style MN and modern sans-serif Sangam MN). |
| **Lao** | `[Supp]` `Lao MN.ttc`, `Lao Sangam MN.ttf` | Full (2 files) | Core Lao pair designed by Murasu Systems for formal publishing and screen UI, respectively. |

#### 11.2 Southeast Asian Script Preview Subsets (`Subsets/`)

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Cadson Demak Modern Thai Font Group (13 files)** | `[Subset]` `Baijam.ttc`, `ChakraPetch.ttc`, `Charm.ttc`, `Charmonman.ttc`, `FahKwang.ttc`, `K2D.ttc`, `Kodchasan.ttc`, `KoHo.ttc`, `Krub.ttc`, `Mali.ttc`, `Niramit.ttc`, `Sarabun.ttc`, `Srisakdi.ttc` | Preview subset (10 glyphs) | Modern bilingual Thai + Latin families co-produced by top Thai foundry Cadson Demak and Katatrad, spanning classic administrative (`Sarabun`), futuristic mecha (`Chakra Petch`), handwritten (`Mali` / `Charm`), and elegant display (`Charmonman` / `Srisakdi`). |
| **PSL Ornanong Pro** | `[Subset]` `Ornanong.ttc` | Preview subset (10 glyphs) | Classic modern geometric Thai font by acclaimed Thai designer Phanlop Thongsuk. |
| **Vietnamese Chữ Nôm (`越南喃字`)** | `[Subset]` `NomNaTong.otf` | Preview subset (31 glyphs) | Standard Song/Ming-style historical Vietnamese Han-Nôm typeface compiled by the Vietnamese Nôm Preservation Foundation (VNPF Nom Na Group) for academic research and historical document typesetting. |

---

### 12. World Ethnic, Indigenous & Historical Scripts (Including Complete 102-Font Noto Collection)

#### 12.1 Apple System, Indigenous & Pan-African Multiscript Fonts

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Galvji** | `[Supp]` `Galvji.ttc` | Full (4 faces) | Modern sans-serif designed by Apple and Michael Everson, built specifically for system support of **Cherokee**. |
| **Plantagenet Cherokee** | `[Supp]` `PlantagenetCherokee.ttf` | Full | Traditional Cherokee serif designed by Tiro Typeworks (Ross Mills). |
| **Euphemia UCAS** | `[Supp]` `EuphemiaCAS.ttc` | Full (3 faces) | Modern sans-serif designed by Tiro Typeworks (Ross Mills) for **Unified Canadian Aboriginal Syllabics** (Inuktitut, Cree, Ojibwe, etc.). |
| **Kigelia** | `[Subset]` `Kigelia.ttc` | Preview subset (96 glyphs) | Multi-year pan-African writing system project by Jamra Patel (Mark Jamra, Neil Patel), supporting Latin, Ge'ez (Ethiopic), Adlam, N'Ko, Tifinagh, Vai, Osmanya, and more. |

#### 12.2 Complete Google Noto Minority & Historical Script Collection (`Supplemental/`, 102 Full Font Files)

Apple bundles 102 single-weight core Google Noto fonts under `data/fonts/provenance/macos-system/Library/Fonts/Supplemental/` so macOS can natively display nearly every active minority script and archaeological historical script in the world (each entry is a full font file):

##### A. East, Central & North Asian Ethnic & Historical Scripts (11 files)
| Filename | Font Name | Glyphs | Script & Description |
|---|---|---:|---|
| `NotoSansMongolian-Regular.ttf` | Noto Sans Mongolian | 1,598 | **Traditional Mongolian** (including Todo, Sibe, Manchu, and other vertical joined-script characters). |
| `NotoSansPhagsPa-Regular.ttf` | Noto Sans PhagsPa | 381 | **ʼPhags-pa**, historical unified phonetic script promulgated during Kublai Khan's Yuan dynasty. |
| `NotoSansYi-Regular.ttf` | Noto Sans Yi | 1,252 | **Standardized Liangshan Yi**, active syllabary of the Yi people in southwest China. |
| `NotoSansMiao-Regular.ttf` | Noto Sans Miao | 365 | **Pollard Miao (`老苗文`)**, historical script used by Miao, Lisu, and other peoples of southwest China. |
| `NotoSansLisu-Regular.ttf` | Noto Sans Lisu | 59 | **Old Lisu (Fraser alphabet)**, all-caps-derived alphabet used by the Lisu people in Yunnan and northern Myanmar. |
| `NotoSansNewTaiLue-Regular.ttf` | Noto Sans New Tai Lue | 95 | **New Tai Lue**, current standardized script for Dai in Xishuangbanna. |
| `NotoSansTaiLe-Regular.ttf` | Noto Sans Tai Le | 71 | **Tai Le (Dehong Dai)**, script used by Dai communities in Dehong, Yunnan. |
| `NotoSansTaiTham-Regular.ttf` | Noto Sans Tai Tham | 232 | **Old Tai Lue / Lanna**, traditional Dai script of Xishuangbanna and Buddhist manuscript script of northern Thailand. |
| `NotoSansTaiViet-Regular.ttf` | Noto Sans Tai Viet | 83 | **Tai Viet**, script used by Tai Dam communities in northwestern Vietnam and Laos. |
| `NotoSansPahawhHmong-Regular.ttf` | Noto Sans Pahawh Hmong | 135 | **Pahawh Hmong**, semi-syllabary used by Hmong communities in Laos and Southeast Asia. |
| `NotoSerifNyiakengPuachueHmong-Regular.ttf` | Noto Serif Hmong Nyiakeng | 76 | **Nyiakeng Puachue Hmong**, modern alphabet used by Hmong communities in Southeast Asia and the West. |

##### B. South Asian & Himalayan Scripts & Historical Scripts (27)
| Filename | Font Name | Glyphs | Script & Description |
|---|---|---:|---|
| `NotoSansBhaiksuki-Regular.ttf` | Noto Sans Bhaiksuki | 858 | **Bhaiksuki**, 11th–12th century Brahmi-derived Buddhist manuscript script used in eastern India and Nepal. |
| `NotoSansChakma-Regular.ttf` | Noto Sans Chakma | 212 | **Chakma**, script used by Chakma communities in the Chittagong Hill Tracts of Bangladesh and northeastern India. |
| `NotoSansGunjalaGondi-Regular.otf` | Noto Sans Gunjala Gondi | 254 | **Gunjala Gondi**, historical script used by Gondi communities in Telangana, India. |
| `NotoSansHanifiRohingya-Regular.ttf` | Noto Sans Hanifi Rohingya | 169 | **Hanifi Rohingya**, right-to-left script created in the 1980s for the Rohingya language. |
| `NotoSansKaithi-Regular.ttf` | Noto Sans Kaithi | 311 | **Kaithi**, historical administrative manuscript script widely used across Bihar and Uttar Pradesh in northern India (16th–20th centuries). |
| `NotoSansKharoshthi-Regular.ttf` | Noto Sans Kharoshthi | 140 | **Kharoshthi**, ancient right-to-left script used across Gandhara and the southern Silk Road (including the Niya ruins in Xinjiang). |
| `NotoSansKhojki-Regular.ttf` | Noto Sans Khojki | 177 | **Khojki**, script used in Ismaili religious literature in Sindh and surrounding South Asia. |
| `NotoSansKhudawadi-Regular.ttf` | Noto Sans Khudawadi | 110 | **Khudawadi**, traditional Sindhi commercial and accounting script. |
| `NotoSansLepcha-Regular.ttf` | Noto Sans Lepcha | 141 | **Lepcha**, script used by Lepcha communities in Sikkim, Bhutan, and Darjeeling. |
| `NotoSansLimbu-Regular.ttf` | Noto Sans Limbu | 79 | **Limbu**, script used by Limbu communities in eastern Nepal, Sikkim, and northeastern India. |
| `NotoSansMahajani-Regular.ttf` | Noto Sans Mahajani | 69 | **Mahajani**, traditional cursive mercantile script used for ledgers and bills of exchange in northern India. |
| `NotoSansMarchen-Regular.ttf` | Noto Sans Marchen | 748 | **Marchen**, historical script used in ancient Zhang-Zhung Bön texts of Tibet. |
| `NotoSansMasaramGondi-Regular.otf` | Noto Sans Masaram Gondi | 187 | **Masaram Gondi**, modern invented script used by Gondi communities in central India. |
| `NotoSansMeeteiMayek-Regular.ttf` | Noto Sans Meetei Mayek | 96 | **Meetei Mayek (Manipuri)**, revived traditional script of the Meitei people in Manipur, India. |
| `NotoSansModi-Regular.ttf` | Noto Sans Modi | 209 | **Modi**, historical shorthand script used to write Marathi prior to the 20th century. |
| `NotoSansMro-Regular.ttf` | Noto Sans Mro | 48 | **Mro**, alphabet used by Mro communities in Bangladesh and Myanmar. |
| `NotoSansMultani-Regular.ttf` | Noto Sans Multani | 53 | **Multani**, historical commercial script of the Multan region in southern Punjab, Pakistan. |
| `NotoSansNagMundari-Regular.ttf` | Noto Sans Nag Mundari | 66 | **Nag Mundari**, modern script used for the Mundari language in Jharkhand, India. |
| `NotoSansNewa-Regular.ttf` | Noto Sans Newa | 605 | **Newa (Prachalit Nepal)**, traditional religious and literary script of the Newar people in Nepal's Kathmandu Valley. |
| `NotoSansOlChiki-Regular.ttf` | Noto Sans Ol Chiki | 53 | **Ol Chiki (Santali)**, official script of the Santali language in India and Bangladesh. |
| `NotoSansSaurashtra-Regular.ttf` | Noto Sans Saurashtra | 96 | **Saurashtra**, script used by the Saurashtra community in Tamil Nadu, southern India. |
| `NotoSansSharada-Regular.ttf` | Noto Sans Sharada | 215 | **Sharada**, 8th–12th century Brahmi-derived script of Kashmir and northwestern India. |
| `NotoSansSiddham-Regular.otf` | Noto Sans Siddham | 505 | **Siddham**, ancient Sanskrit script transmitted along with esoteric Buddhism to China, Japan, and Korea from the Northern and Southern Dynasties through the Tang dynasty. |
| `NotoSansSoraSompeng-Regular.ttf` | Noto Sans Sora Sompeng | 42 | **Sora Sompeng**, invented alphabet used for the Sora language in Odisha, India. |
| `NotoSansSunuwar-Regular.otf` | Noto Sans Sunuwar | 85 | **Sunuwar**, script used for the Sunuwar language in eastern Nepal and Sikkim. |
| `NotoSansSylotiNagri-Regular.ttf` | Noto Sans Syloti Nagri | 87 | **Syloti Nagri**, historical script of the Sylhet region in northeastern Bangladesh. |
| `NotoSansTakri-Regular.ttf` | Noto Sans Takri | 96 | **Takri**, historical script of the western Himalayan foothills and Punjab hills used for Dogri and related languages. |
| `NotoSansThaana-Regular.ttf` | Noto Sans Thaana | 90 | **Thaana**, right-to-left script of Dhivehi, the official language of the Maldives. |
| `NotoSansTirhuta-Regular.ttf` | Noto Sans Tirhuta | 262 | **Tirhuta**, traditional literary script of Maithili in Bihar (India) and Nepal. |
| `NotoSansWancho-Regular.ttf` | Noto Sans Wancho | 95 | **Wancho**, modern alphabet used for the Wancho language in Arunachal Pradesh, India. |
| `NotoSansWarangCiti-Regular.ttf` | Noto Sans Warang Citi | 181 | **Warang Citi**, script used for the Ho language in eastern India. |
| `NotoSerifAhom-Regular.ttf` | Noto Serif Ahom | 76 | **Ahom**, historical document script of the ancient Ahom Kingdom in Assam, India. |

*(Note: The table above lists 32 South Asian and neighboring files, including `Thaana` for Maldivian and several Himalayan / Northeast Indian scripts; by strict linguistic grouping, 27 belong to native South Asian / Indo-Aryan / Dravidian / Munda scripts and the other 5 to Himalayan Tibeto-Burman / Tai scripts.)*

##### C. Southeast Asian & Pacific Island Scripts (10)
| Filename | Font Name | Glyphs | Script & Description |
|---|---|---:|---|
| `NotoSansBatak-Regular.ttf` | Noto Sans Batak | 91 | **Batak**, traditional script of the Batak peoples of northern Sumatra, Indonesia. |
| `NotoSansBuginese-Regular.ttf` | Noto Sans Buginese | 41 | **Buginese (Lontara)**, traditional script of Buginese and Makassarese in South Sulawesi, Indonesia. |
| `NotoSansBuhid-Regular.ttf` | Noto Sans Buhid | 44 | **Buhid**, ancient Brahmi-derived bamboo-incised script preserved by the Buhid people of Mindoro, Philippines. |
| `NotoSansCham-Regular.ttf` | Noto Sans Cham | 132 | **Cham**, traditional script of the Cham people in south-central Vietnam and Cambodia. |
| `NotoSansHanunoo-Regular.ttf` | Noto Sans Hanunoo | 48 | **Hanunoo**, script still inscribed on bamboo today by indigenous communities on Mindoro, Philippines. |
| `NotoSansJavanese-Regular.otf` | Noto Sans Javanese | 405 | **Javanese (Aksara Jawa)**, graceful traditional curved calligraphic script of Java, Indonesia. |
| `NotoSansKayahLi-Regular.ttf` | Noto Sans Kayah Li | 60 | **Kayah Li**, modern alphabet used by Karenni communities in Kayah State (Myanmar) and northern Thailand. |
| `NotoSansPauCinHau-Regular.ttf` | Noto Sans Pau Cin Hau | 62 | **Pau Cin Hau**, historical script used by Zomi communities in Chin State, Myanmar. |
| `NotoSansRejang-Regular.ttf` | Noto Sans Rejang | 46 | **Rejang**, traditional script of the Rejang people in southwestern Sumatra, Indonesia. |
| `NotoSansSundanese-Regular.ttf` | Noto Sans Sundanese | 89 | **Sundanese (Aksara Sunda)**, standardized traditional script of Sundanese in West Java, Indonesia. |
| `NotoSansTagalog-Regular.ttf` | Noto Sans Tagalog | 35 | **Baybayin (Tagalog)**, ancient script widely used on Luzon in the Philippines prior to Spanish colonization. |
| `NotoSansTagbanwa-Regular.ttf` | Noto Sans Tagbanwa | 29 | **Tagbanwa**, traditional Brahmi-derived script used by indigenous people on Palawan, Philippines. |
| `NotoSerifBalinese-Regular.ttf` | Noto Serif Balinese | 217 | **Balinese (Aksara Bali)**, ornate traditional script used for palm-leaf religious manuscripts in Bali, Indonesia. |

##### D. African Scripts (8)
| Filename | Font Name | Glyphs | Script & Description |
|---|---|---:|---|
| `NotoSansAdlam-Regular.ttf` | Noto Sans Adlam | 361 | **Adlam**, modern right-to-left cursive alphabet created for Fulfulde (Fula) in Guinea. |
| `NotoSansBamum-Regular.ttf` | Noto Sans Bamum | 662 | **Bamum**, syllabary created in the late 19th century by Sultan Ibrahim Njoya of the Bamum Kingdom in Cameroon. |
| `NotoSansBassaVah-Regular.ttf` | Noto Sans Bassa Vah | 45 | **Bassa Vah**, historical alphabet used for the Bassa language in Liberia. |
| `NotoSansCoptic-Regular.ttf` | Noto Sans Coptic | 224 | **Coptic**, late-Egyptian alphabet preserved in Coptic Christian liturgy. |
| `NotoSansEgyptianHieroglyphs-Regular.ttf` | Noto Sans Egyptian Hieroglyphs | 1,079 | **Egyptian Hieroglyphs**, covering the full Gardiner standard hieroglyphic sign list. |
| `NotoSansMendeKikakui-Regular.ttf` | Noto Sans Mende Kikakui | 228 | **Mende Kikakui**, historical right-to-left syllabary for the Mende language in Sierra Leone. |
| `NotoSansMeroitic-Regular.ttf` | Noto Sans Meroitic | 133 | **Meroitic**, ancient hieroglyphic and cursive script of the Kingdom of Meroë in Nubia (modern Sudan). |
| `NotoSansNKo-Regular.ttf` | Noto Sans NKo | 184 | **N'Ko**, standardized right-to-left alphabet shared across Manding languages in West Africa. |
| `NotoSansOsmanya-Regular.ttf` | Noto Sans Osmanya | 45 | **Osmanya**, 20th-century alphabet created for the Somali language. |
| `NotoSansTifinagh-Regular.otf` | Noto Sans Tifinagh | 161 | **Tifinagh**, ancient geometric alphabet used for Berber/Amazigh languages in North Africa. |
| `NotoSansVai-Regular.ttf` | Noto Sans Vai | 305 | **Vai**, indigenous syllabary used for the Vai language in Liberia and Sierra Leone. |

##### E. Ancient Near Eastern, Central Asian & European Historical Scripts (29)
| Filename | Font Name | Glyphs | Script & Description |
|---|---|---:|---|
| `NotoSansAvestan-Regular.ttf` | Noto Sans Avestan | 76 | **Avestan**, dedicated right-to-left alphabet for the ancient Persian Zoroastrian scripture *Avesta*. |
| `NotoSansCarian-Regular.ttf` | Noto Sans Carian | 54 | **Carian**, historical alphabet of ancient Caria in southwestern Anatolia. |
| `NotoSansCaucasianAlbanian-Regular.ttf` | Noto Sans Caucasian Albanian | 181 | **Caucasian Albanian**, ancient Christian alphabet of historic Azerbaijan and Dagestan. |
| `NotoSansCuneiform-Regular.ttf` | Noto Sans Cuneiform | 1,239 | **Cuneiform (Sumero-Akkadian)**, one of humanity's earliest writing systems, including the full wedge-shaped sign repertoire. |
| `NotoSansCypriot-Regular.ttf` | Noto Sans Cypriot | 60 | **Cypriot Syllabary**, ancient Iron Age syllabary used to write Greek on Cyprus. |
| `NotoSansElbasan-Regular.ttf` | Noto Sans Elbasan | 79 | **Elbasan**, independent 18th-century alphabet once used for Albanian. |
| `NotoSansGlagolitic-Regular.ttf` | Noto Sans Glagolitic | 142 | **Glagolitic**, the earliest Slavic alphabet, created in the 9th century by Saints Cyril and Methodius. |
| `NotoSansGothic-Regular.ttf` | Noto Sans Gothic | 40 | **Gothic**, alphabet created in the 4th century by Bishop Ulfilas to translate the Bible into East Germanic Gothic. |
| `NotoSansHatran-Regular.ttf` | Noto Sans Hatran | 32 | **Hatran**, Aramaic inscription script of ancient Hatra in northern Iraq. |
| `NotoSansImperialAramaic-Regular.ttf` | Noto Sans Imperial Aramaic | 36 | **Imperial Aramaic**, official administrative lingua-franca script of the Persian Achaemenid Empire. |
| `NotoSansInscriptionalPahlavi-Regular.ttf` | Noto Sans Inscriptional Pahlavi | 35 | **Inscriptional Pahlavi**, early Sasanian Persian monumental stone inscription script. |
| `NotoSansInscriptionalParthian-Regular.ttf` | Noto Sans Inscriptional Parthian | 46 | **Inscriptional Parthian**, stone inscription script of the Parthian Empire and early Sasanian era in Iran. |
| `NotoSansLinearA-Regular.ttf` | Noto Sans Linear A | 346 | **Linear A**, still-undeciphered ancient script of the Minoan civilization on Crete. |
| `NotoSansLinearB-Regular.ttf` | Noto Sans Linear B | 273 | **Linear B**, Mycenaean syllabary used to record the earliest attested form of Greek. |
| `NotoSansLycian-Regular.ttf` | Noto Sans Lycian | 34 | **Lycian**, inscription script of ancient Lycia in southern Anatolia. |
| `NotoSansLydian-Regular.ttf` | Noto Sans Lydian | 32 | **Lydian**, inscription script of the ancient Kingdom of Lydia in western Anatolia. |
| `NotoSansMandaic-Regular.ttf` | Noto Sans Mandaic | 132 | **Mandaic**, cursive Aramaic-derived alphabet used by Mandaeans in southern Iraq and Iran. |
| `NotoSansManichaean-Regular.ttf` | Noto Sans Manichaean | 153 | **Manichaean**, graceful cursive alphabet used in ancient Manichaean texts across Central Asia (including Turpan, Xinjiang). |
| `NotoSansNabataean-Regular.ttf` | Noto Sans Nabataean | 45 | **Nabataean**, script of the Nabataean Kingdom of Petra and direct ancestor of the modern Arabic alphabet. |
| `NotoSansOldHungarian-Regular.ttf` | Noto Sans Old Hungarian | 360 | **Old Hungarian Runes (Székely-Hungarian Rovás)**, medieval Hungarian script historically carved into wood. |
| `NotoSansOldItalic-Regular.ttf` | Noto Sans Old Italic | 65 | **Old Italic**, family of alphabets used by Etruscan, Oscan, and other ancient Italic peoples prior to Latin. |
| `NotoSansOldNorthArabian-Regular.ttf` | Noto Sans Old North Arabian | 37 | **Old North Arabian**, pre-Islamic oasis inscription script of the northern Arabian Peninsula. |
| `NotoSansOldPermic-Regular.ttf` | Noto Sans Old Permic | 56 | **Old Permic (Abur)**, 14th-century historical alphabet used for the Komi language. |
| `NotoSansOldPersian-Regular.ttf` | Noto Sans Old Persian | 55 | **Old Persian Cuneiform**, phonetic cuneiform script used in Darius the Great's Behistun Inscription. |
| `NotoSansOldSouthArabian-Regular.ttf` | Noto Sans Old South Arabian | 37 | **Old South Arabian (Musnad)**, highly symmetrical geometric inscription script used by kingdoms such as Sheba in ancient Yemen. |
| `NotoSansOldTurkic-Regular.ttf` | Noto Sans Old Turkic | 78 | **Old Turkic (Orkhon Runes)**, angular carved script used in inscriptions of the Göktürk and Uyghur Khaganates. |
| `NotoSansPalmyrene-Regular.ttf` | Noto Sans Palmyrene | 57 | **Palmyrene**, decorative Aramaic script found in inscriptions of ancient Palmyra in the Syrian desert. |
| `NotoSansPhoenician-Regular.ttf` | Noto Sans Phoenician | 34 | **Phoenician**, common ancestor of Mediterranean alphabets and ultimate source of Greek and Latin letters. |
| `NotoSansPsalterPahlavi-Regular.ttf` | Noto Sans Psalter Pahlavi | 98 | **Psalter Pahlavi**, cursive script found in Middle Persian Christian psalm manuscripts from Central Asia. |
| `NotoSansSamaritan-Regular.ttf` | Noto Sans Samaritan | 68 | **Samaritan**, ancient branch of the Hebrew alphabet still used today by Samaritans to preserve the Pentateuch. |
| `NotoSansSyriac-Regular.ttf` | Noto Sans Syriac | 288 | **Syriac**, classic right-to-left script used by Church of the East and Nestorian manuscripts across the Middle East and Silk Road. |
| `NotoSansUgaritic-Regular.ttf` | Noto Sans Ugaritic | 36 | **Ugaritic Cuneiform**, early alphabetic cuneiform created in the 14th century BCE in coastal Ugarit, Syria. |
| `NotoSerifYezidi-Regular.otf` | Noto Serif Yezidi | 56 | **Yezidi**, historically revived liturgical script of the Yezidi community in northern Iraq. |

##### F. Indigenous Americas & Shorthand Scripts (2 files)
| Filename | Font Name | Glyphs | Script & Description |
|---|---|---:|---|
| `NotoSansOsage-Regular.ttf` | Noto Sans Osage | 82 | **Osage**, modern indigenous alphabet created in 2006 for the Osage Nation in Oklahoma, USA. |
| `NotoSansDuployan-Regular.ttf` | Noto Sans Duployan | 158 | **Duployan Shorthand**, geometric shorthand notation invented in 19th-century France and widely adapted for multilingual stenography in North America. |

*(Check: A–F above total 11 + 32 + 13 + 11 + 33 + 2 = **102** Noto files.)*

---

### 13. Symbols, Math, Emoji, Braille & Decorative Fonts

| Font Family / Name | File(s) | Status | Description |
|---|---|---|---|
| **Apple Color Emoji** | `[Core]` `Apple Color Emoji.ttc` | Full (187 MB) | Apple's iconic high-resolution color bitmap (`sbix`) emoji font, supporting all standard Unicode emoji plus skin-tone and gender ZWJ combinations. |
| **Apple Symbols** | `[Core]` `Apple Symbols.ttf` | Full (4,400 glyphs) | Core Apple fallback font for mathematical operators, arrows, geometric shapes, technical signs, music/chess glyphs, and other Unicode symbols. |
| **CJK Symbols Fallback** | `[Core]` `CJKSymbolsFallback.ttc` | Full · Variable (10 faces) | Dedicated system fallback font normalizing punctuation positioning (e.g., corner brackets, fullwidth ideographic comma, wave dash) across Chinese, Japanese, Korean, Hong Kong, Macau, and Watch environments. |
| **Keyboard** | `[Core]` `Keyboard.ttf` | Full (211 glyphs) | Keycap icon font used specifically for menu-bar keyboard shortcuts (e.g., `⌘`, `⌥`, `⇧`, `⌃`, `⎋`). |
| **Symbol / Zapf Dingbats** | `[Core]` `Symbol.ttf`, `ZapfDingbats.ttf` | Full | Traditional PostScript Greek-letter/math symbol font and Hermann Zapf's classic arrow, star, and checkmark dingbat ornament font. |
| **LastResort** | `[Core]` `LastResort.otf` | Full | Final fallback system font used when no font on the system covers a Unicode code point, rendering a block-icon replacement box. |
| **Apple Braille (5 dot styles)** | `[Core]` `Apple Braille.ttf`, `Apple Braille Outline 6 Dot.ttf`, `Apple Braille Outline 8 Dot.ttf`, `Apple Braille Pinpoint 6 Dot.ttf`, `Apple Braille Pinpoint 8 Dot.ttf` | Full (5 files) | 6-dot and 8-dot solid, outline, and pinpoint Braille fonts dedicated to accessibility (VoiceOver) and Braille typesetting. |
| **Microsoft & Legacy Desktop Symbol Fonts** | `[Supp]` `Webdings.ttf`, `Wingdings.ttf`, `Wingdings 2.ttf`, `Wingdings 3.ttf` | Full (4 files) | Classic pictorial icon and arrow sets designed by Kris Holmes, Charles Bigelow, Vincent Connare, et al., kept for cross-platform Office document compatibility. |
| **Bodoni / Hoefler / Type Embellishments Ornaments** | `[Supp]` `Bodoni Ornaments.ttf`, `Hoefler Text Ornaments.ttf`; `[AppSup]` `Bodoni Ornaments.ttf`, `Type Embellishments One LET.ttf` | Full (4 files) | Classic book borders, fleurons, and vintage ornamental motifs (note: `Bodoni Ornaments.ttf` appears in both directories). |
| **STIX Math & Scientific Publishing Fonts (v1: 29 files + STIX Two: 3 files)** | `[Supp]` `STIXTwoMath.otf`, `STIXTwoText.ttf`, `STIXTwoText-Italic.ttf`, plus 29 v1 `STIX*.otf` files | Full (32 files) | Gold-standard scientific publishing font suite co-funded by AMS, IEEE, Elsevier, and partners; `STIX Two` includes a modern OpenType `MATH` table for complex formula rendering in Pages, LaTeX, and browsers. |

<details>
<summary>Expand: Complete list of all 29 STIX v1 files ([Supp])</summary>

- **STIXGeneral (4)**: `STIXGeneral.otf`, `STIXGeneralBol.otf`, `STIXGeneralItalic.otf`, `STIXGeneralBolIta.otf`
- **STIXNonUnicode (4)**: `STIXNonUni.otf`, `STIXNonUniBol.otf`, `STIXNonUniIta.otf`, `STIXNonUniBolIta.otf`
- **STIXVariants (2)**: `STIXVar.otf`, `STIXVarBol.otf`
- **STIXIntegrals (10)**: `STIXIntDReg.otf`, `STIXIntDBol.otf`, `STIXIntSmReg.otf`, `STIXIntSmBol.otf`, `STIXIntUpReg.otf`, `STIXIntUpBol.otf`, `STIXIntUpDReg.otf`, `STIXIntUpDBol.otf`, `STIXIntUpSmReg.otf`, `STIXIntUpSmBol.otf`
- **STIXSizeSymbols (9)**: `STIXSizOneSymReg.otf`, `STIXSizOneSymBol.otf`, `STIXSizTwoSymReg.otf`, `STIXSizTwoSymBol.otf`, `STIXSizThreeSymReg.otf`, `STIXSizThreeSymBol.otf`, `STIXSizFourSymReg.otf`, `STIXSizFourSymBol.otf`, `STIXSizFiveSymReg.otf`

</details>

---

### 14. Private System Frameworks & Special-Purpose Hidden Fonts

macOS embeds many highly specialized fonts inside private system frameworks, Catalyst support libraries, and built-in utilities; users normally cannot see them directly in Font Book (Terminal's `SF Mono` and several general-purpose fonts from Ruby/Slideshows are already cataloged above under their style categories; this table summarizes the remaining engineering and special-purpose hidden fonts):

| Filename | Full Relative Path | Family / Glyphs | Actual System Purpose |
|---|---|---|---|
| `MacintoshSkeletal.otf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/SetupAssistantSupportUI.framework/Versions/A/Resources/MacintoshSkeletal.otf` | `Macintosh Skeletal` (1,829) | **macOS boot "hello / 你好" handwritten animation font**: stores single-line centerline vector strokes dynamically thickened and traced stroke-by-stroke by the rendering engine for multilingual welcome animations. |
| `ADTGaramond.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/AgentCanvasUICore.framework/Versions/A/Resources/ADTGaramond.ttf` | `ADT Garamond` (946 · variable) | 2026 Apple built-in variable Garamond font used for rich-text and typographic rendering in the private `AgentCanvasUICore` framework. |
| `SFCash-Plain.otf`, `SFCash-Chiseled.otf`, `SF-Cash-Text-Condensed-Regular.otf`, `SF-Cash-Text-Condensed-Medium.otf`, `SF-Cash-Text-Condensed-Semibold.otf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/PassKitUIFoundation.framework/Versions/A/Resources/` | `SF Cash` / `SF Cash Text Condensed` (5 files) | **Apple Cash & Wallet UI fonts**: `Chiseled` and `Plain` render amount numerals and currency symbols with metallic sculpted reflections on virtual cards. |
| `AGC.otf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/AppleMediaServicesUI.framework/Versions/A/Resources/AGC.otf` | `AGC` (14) | **Apple Gift Card dedicated numeral font**: contains only 14 characters (` $,-.0123456789`) used exclusively to draw gift card face-value amounts. |
| `Scancardium_2.0.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/CoreRecognition.framework/Versions/A/Resources/Fonts/Scancardium_2.0.ttf` | `Scancardium` (41) | **Camera card OCR recognition font**: feature-engineered font optimized for fast camera recognition of physical gift-card redemption codes and embossed bank-card digits. |
| `Spendcardium.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/CoreRecognition.framework/Versions/A/Resources/Fonts/Spendcardium.ttf` | `Spendcardium` (144) | Companion to `Scancardium`, used to securely enter, display, or mask sensitive bank-card digits inside payment and scanning interfaces. |
| `HYCuSong-CAICT.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/DeviceRegulatoryInfo.framework/Versions/A/Resources/HYCuSong-CAICT.ttf` | `HYCuSong-CAICT` (65) | **China MIIT/CAICT regulatory certification display subset**: Hanyi CuSong license (contains space, `-`, digits, and A-Za-z), used under Settings → Regulatory to render CAICT-compliant certification IDs. |
| `pcf.otf` | `data/fonts/provenance/macos-system/Library/Frameworks/MapKit.framework/Versions/A/Resources/pcf.otf` | `PCF` (36) | **Apple Maps road-sign / transit-sign subset**: contains only 33 designated characters (digits, select uppercase letters, and accented Latin letters) used by MapKit for specific sign rendering. |
| `SFSymbolsNeededByCoreMedia-Semibold.ttf` | `data/fonts/provenance/macos-system/Library/Frameworks/MediaToolbox.framework/Versions/A/Resources/SFSymbolsNeededByCoreMedia-Semibold.ttf` | `SF Symbols CM` (9) | **CoreMedia stripped-down playback icon font**: extracts only the 5 Private Use Area SF Symbols icons required by media player controls (6 code points including space). |
| `SFProRoundedStatusBar.ttf` | `data/fonts/provenance/macos-system/iOSSupport/data/fonts/provenance/macos-system/Library/PrivateFrameworks/UIKitCore.framework/Versions/A/Resources/SFProRoundedStatusBar.ttf` | `SF Pro Rounded Status Bar` (96 · variable) | **Catalyst / iOS support-layer status-bar font**: renders the rounded clock and numerals in the top status bar when running iOS/iPadOS app frameworks on macOS. |
| `WorkflowGlyphs.ttf` | `data/fonts/provenance/macos-system/Library/PrivateFrameworks/VoiceShortcutClient.framework/Versions/A/Resources/WorkflowGlyphs.ttf` | `Workflow Glyphs` (419) | **Shortcuts app dedicated icon font**: inherited from the original Workflow app, storing vector icons for shortcut actions, categories, and automations. |
| `invisible_glyphs.ttf` | `data/fonts/provenance/macos-system/Library/QuickLook/iWork.qlgenerator/Contents/Frameworks/TSText.framework/Versions/A/Resources/invisible_glyphs.ttf` | `.Invis` (14) | **iWork Quick Look invisible-character font**: contains only space, non-breaking space, and digits `0-9`, used to represent invisible formatting markers in document previews. |

---

*This document was compiled from actual OpenType header parsing and official sources covering all 639 font files under `data/fonts/provenance/macos-system/`. All original font files remain untouched in their original directory layout.*
