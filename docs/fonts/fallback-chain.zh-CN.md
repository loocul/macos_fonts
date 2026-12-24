# macOS 27 (`26B7131`) CoreText 默认字体回退链参考

[English](fallback-chain.md) | **简体中文**

本文档整理自 **macOS 27 (Build `26B7131`)** 官方系统镜像。

由于现代 macOS 已移除磁盘上的松散 `DefaultFontFallbacks.plist` 与 `CTPresetFallbacks.plist`，本结果是通过 `liblzraven` 解码 `26B7131__MacOS/AssetData/payloadv2/image_patches/cryptex-system-arm64e.x1` 中的 `dyld_shared_cache`，并直接从 `CoreText.framework/Versions/A/CoreText` Mach-O 二进制的 `__TEXT.__cstring` 与 `__AUTH_CONST`（`__cfstring` / `__objc_dictobj` / `__objc_arrayobj`）常量字典**无损还原**得到。

- 原始系统默认回退字典（10 大类）：[DefaultFontFallbacks.json](../../data/coretext/DefaultFontFallbacks.json)
- 原始预置字面级联表（87 个字面）：[CTPresetFallbacks.json](../../data/coretext/CTPresetFallbacks.json)

---

## 一、Apple 虚拟占位字体名 → 实际字体文件映射

在 `CoreText` 内部回退表中，大量使用了以 `.Apple*` 或 `.TimesFB` 开头的**虚拟占位 PostScript 名**，运行时由 `CoreText` 根据版本与语言特性动态映射到具体字体文件（结合 `CoreText` `__cstring` 与字体快照核实）：

| CoreText 占位符名称 | 实际对应家族 / PostScript 名 | 快照中实际字体文件 |
|---|---|---|
| `.AppleSimplifiedChineseFont-*` | `.PingFangSC-*` / `PingFangSC-*`（苹方-简） | `FontServices.framework/.../Reserved/PingFangUI.ttc` |
| `.AppleTraditionalChineseFont-*` | `.PingFangTC-*` / `PingFangTC-*`（苹方-繁） | `FontServices.framework/.../Reserved/PingFangUI.ttc` |
| `.AppleHongKongChineseFont-*` | `.PingFangHK-*` / `PingFangHK-*`（苹方-港） | `FontServices.framework/.../Reserved/PingFangUI.ttc` |
| `.AppleMacaoChineseFont-*` | `.PingFangMO-*` / `PingFangMO-*`（苹方-澳） | `FontServices.framework/.../Reserved/PingFangUI.ttc` |
| `.AppleJapaneseFont-*` | `.HiraKakuInterface-*` / `HiraginoSans-*`（冬青角黑） | `data/fonts/provenance/macos-system/Library/Fonts/ヒラギノ角ゴシック W0–W9.ttc` |
| `.AppleKoreanFont-*` | `.AppleSDGothicNeoI-*` / `AppleSDGothicNeo-*` | `data/fonts/provenance/macos-system/Library/Fonts/AppleSDGothicNeo.ttc` |
| `.AppleArabicFont-*` | `.SFArabic-*`（或传统 `GeezaPro`） | `data/fonts/provenance/macos-system/Library/Fonts/SFArabic.ttf` |
| `.AppleUrduFont-*` | `.NotoNastaliqUrduUI` / `.DecoTypeNastaleeqUrduUI` | `data/fonts/provenance/macos-system/Library/Fonts/NotoNastaliq.ttc` / `DecoTypeNastaleeqUrdu.ttc` |
| `.AppleThaiFont-*` | `.ThonburiUI`（可选 `SukhumvitSet`） | `data/fonts/provenance/macos-system/Library/Fonts/ThonburiUI.ttc` |
| `.AppleIndicFont-*` | `.SFDevanagari`、`.SFBangla`、`.SFGujarati`、`.SFGurmukhi`、`.SFKannada`、`.SFMalayalam`、`.SFOdia`、`.SFTamil`、`.SFTelugu` | `data/fonts/provenance/macos-system/Library/Fonts/SFIndia.ttc`（macOS 26 引入，`26B7131` 沿用） |
| `.TimesFB` | `Times`（`Times-Roman` 衬线回退） | `data/fonts/provenance/macos-system/Library/Fonts/Times.ttc` |
| `.AppleSymbolsFB` | `AppleSymbols` | `data/fonts/provenance/macos-system/Library/Fonts/Apple Symbols.ttf` |
| `.AppleColorEmojiUI` | `AppleColorEmoji` | `data/fonts/provenance/macos-system/Library/Fonts/Apple Color Emoji.ttc` |
| `.AppleSystemFallback-*` | `.SFNS-*`（系统界面主字体） | `data/fonts/provenance/macos-system/Library/Fonts/SFNS.ttf` / `SFNSItalic.ttf` |

---

## 二、全局默认回退链（`DefaultFontFallbacks.json`）

`DefaultFontFallbacks` 共包含 **10 个顶层键**：`default`、`sans-serif`、`serif`、`monospace`、`ui-monospace`、`ui-rounded`、`ui-serif`、`cursive`、`fantasy` 与共享公共尾部 `common`。

> **注意**：列表中的字典对象 `{ "zh-Hans": ..., "ja": ..., ... }` 表示**按当前系统语言/文本语言动态分流**；非当前语言分支在匹配时会作为后备继续向下查找。实际执行时，许多标准列表末尾还会接上 `common` 与 `.AppleColorEmojiUI`。

### 1. 系统界面默认（`default`）与 `SF Pro`（`.SFNS-Regular`）

```text
1.  .AppleSystemFallback-Regular      (系统界面默认 .SFNS-Regular)
2.  .SFGeorgian-Regular               (格鲁吉亚文)
3.  HelveticaNeue                     (经典西文 UI 兼容)
4.  .AppleSymbolsFB                   (Apple Symbols 符号)
5.  [按语言分流]:
      - zh-Hans: .AppleSimplifiedChineseFont-Regular  (苹方-简)
      - zh-Hant: .AppleTraditionalChineseFont-Regular (苹方-繁)
      - zh-HK  : .AppleHongKongChineseFont-Regular    (苹方-港)
      - zh-MO  : .AppleMacaoChineseFont-Regular       (苹方-澳)
      - ja     : .AppleJapaneseFont-Regular           (冬青角黑 UI)
      - ko     : .AppleKoreanFont-Regular             (Apple SD Gothic Neo)
      - ar     : .AppleArabicFont-Regular             (.SF Arabic)
      - ur     : .AppleUrduFont-Regular               (Nastaliq Urdu)
      - my     : NotoSansMyanmar-Regular              (缅甸文)
      - my-Qaag: NotoSansZawgyi-Regular               (缅甸文 Zawgyi)
6.  .SFHebrew-Regular                 (希伯来文)
7.  .AppleThaiFont-Regular            (.ThonburiUI)
8.  .AppleIndicFont-Regular           (SFIndia.ttc 9 大印度 UI 字体)
9.  KohinoorDevanagari-Regular        (天城文补充)
10. Kokonor                           (藏文)
11. KohinoorBangla-Regular            (孟加拉文)
12. KohinoorGujarati-Regular          (古吉拉特文)
13. MuktaMahee-Regular                (古尔穆基文)
14. NotoSansKannada-Regular           (卡纳达文)
15. KhmerSangamMN                     (高棉文)
16. LaoSangamMN                       (老挝文)
17. MalayalamSangamMN                 (马拉雅拉姆文)
18. NotoSansOriya                     (奥里亚文)
19. SinhalaSangamMN                   (僧伽罗文)
20. .SFArmenian-Regular               (亚美尼亚文)
21. .LucidaGrandeUI                   (旧版 UI 符号/扩展兜底)
--- (.SFNS-Regular 在 CTPresetFallbacks 中还会紧接以下 common + Emoji) ---
22. TamilSangamMN                     (泰米尔文)
23. KohinoorTelugu-Regular            (泰卢固文)
24. NotoSansArmenian-Regular          (亚美尼亚文补充)
25. EuphemiaUCAS                      (加拿大原住民音节文字)
26. Helvetica                         (西文补充)
27. Menlo-Regular                     (等宽与终端符号)
28. AppleSymbols                      (完整符号表)
29. STIXTwoMath-Regular               (数学公式符号)
30. Galvji                            (切罗基文)
31. KefaIII-Regular                   (埃塞俄比亚/拉丁粗衬线)
32. .AppleColorEmojiUI                (彩色 Emoji)
```

---

### 2. 网页/通用无衬线（`sans-serif`）

网页 CSS `font-family: sans-serif` 在 macOS 上的标准回退顺序：

```text
1. Helvetica
2. LucidaGrande
3. .AppleSymbolsFB
4. [按语言分流]:
     - zh-Hans: PingFangSC-Regular -> PingFangTC-Regular
     - zh-Hant: PingFangTC-Regular -> PingFangSC-Regular
     - zh-HK  : PingFangHK-Regular -> PingFangSC-Regular
     - zh-MO  : PingFangMO-Regular -> PingFangSC-Regular
     - ja     : HiraginoSans-W3    -> HiraginoSansGB-W3
     - ko     : AppleSDGothicNeo-Regular
     - ar     : GeezaPro
     - ur     : NotoNastaliqUrdu
     - my     : NotoSansMyanmar-Regular
     - my-Qaag: NotoSansZawgyi-Regular
5. Thonburi -> KohinoorDevanagari-Regular -> Kailasa (藏文)
   -> KohinoorBangla-Regular -> KohinoorGujarati-Regular -> MuktaMahee-Regular
   -> NotoSansKannada-Regular -> KhmerSangamMN -> LaoSangamMN
   -> MalayalamSangamMN -> NotoSansOriya -> SinhalaSangamMN
```

---

### 3. 等宽字体（`monospace` / `ui-monospace` / `.SFNSMono-Regular`）

终端与代码编辑器在 macOS 上的回退链（以 `monospace` 与 `.SFNSMono-Regular` 为例）：

- **`monospace`**：
  `Menlo-Regular` → `Monaco` → `.AppleSymbolsFB` → `CourierNewPSMT` → `Helvetica` → `LucidaGrande` → `[语言分流]` → `Ayuthaya`（泰文等宽）→ `KohinoorDevanagari-Regular` → `Kailasa` → 其余印度/东南亚字体
  - 其中语言分流：`zh-Hans` 为 `PingFangSC-Regular` → `PingFangTC-Regular`；`ja` 为 `HiraginoSans-W3` → `HiraginoSansGB-W3`；`ko` 为 `AppleSDGothicNeo-Regular`。
- **`.SFNSMono-Regular`（系统等宽 UI）**：
  `Menlo-Regular` → `Monaco` → `.AppleSymbolsFB` → `CourierNewPSMT` → `Helvetica` → `[.AppleArabicFont / .AppleJapaneseFont / .AppleSimplifiedChineseFont 等 UI 字体]` → `.SFHebrew-Regular` → `Ayuthaya` → `.AppleIndicFont-Regular` → 其余南亚/东南亚字体 → `LucidaGrande` → `common` → `.AppleColorEmojiUI`。

---

### 4. 衬线字体（`serif` / `ui-serif` / `.NewYork-Regular`）

```text
1. .TimesFB (Times-Roman)
2. .AppleSymbolsFB
3. LucidaGrande (仅标准 serif 含此项)
4. [ar: GeezaPro / .AppleArabicFont-Regular, ur: NotoNastaliqUrdu / .AppleUrduFont-Regular]
5. Kokonor (藏文衬线)
6. [按语言分流]:
     - zh-Hans: STSongti-SC-Regular  (华文宋体-简)
     - zh-Hant / zh-HK / zh-MO: STSongti-TC-Regular (华文宋体-繁)
     - ja     : HiraMinProN-W3       (冬青明朝 W3)
     - ko     : AppleMyungjo         (Apple 明朝体)
     - my     : NotoSerifMyanmar-Regular
     - my-Qaag: NotoSansZawgyi-Regular
7. Thonburi -> ITFDevanagari-Book -> KohinoorBangla-Regular -> KohinoorGujarati-Regular
   -> MuktaMahee-Regular -> KannadaMN -> KhmerMN -> LaoMN -> MalayalamMN -> OriyaMN -> SinhalaMN
   (ui-serif 与 .NewYork-Regular 还会加入 .SF* UI 字体与 common 尾部及 Emoji)
```

---

### 5. 圆体 UI（`ui-rounded` / `.SFNSRounded-Regular`）、手写体（`cursive`）与艺术体（`fantasy`）

- **`ui-rounded` / `.SFNSRounded-Regular`**：
  以 `.AppleSystemFallback-Regular`、`.AppleSymbolsFB` 开头，阿拉伯文优先使用圆角变体 `.SFArabicRounded-Regular`（`ui-rounded` 还使用 `.SFHebrewRounded-Regular`、`.SFGeorgianRounded-Regular`、`.SFArmenianRounded-Regular`），中日韩与印度文沿用苹方/冬青/AppleSDGothicNeo/`SFIndia.ttc` 等系统 UI 字体。
- **`cursive`（手写体）**：
  `Apple-Chancery` → `SnellRoundhand` → `.AppleSymbolsFB` → `GeezaPro` / `NotoNastaliqUrdu` → `Kokonor` → 中文使用 **`STKaitiSC-Regular` → `STSongti-SC-Regular`**（繁体用 `STKaitiTC` → `STSongti-TC`），日韩用 `HiraMinProN-W3` / `AppleMyungjo`，再接泰文与各传统 `MN` 字体。
- **`fantasy`（装饰/奇幻体）**：
  `Zapfino` 领衔，其余除首项外与 `cursive` 几乎一致。

---

### 6. `CTPresetFallbacks.json` 覆盖的 87 个预置字面

`CTPresetFallbacks.json` 为系统内置 UI 字体家族的每个字重单独预置了字重对齐的回退链（例如 `.SFNS-Bold` 会精确回退到 `HelveticaNeue-Bold`、`.AppleSimplifiedChineseFont-Bold`、`KohinoorDevanagari-Bold`、`STIXTwoMath-Regular`、`Galvji-Bold`、`KefaIII-Bold`）：

- **`.SFNS-*`**（27 个字面：Ultralight 至 Black 含斜体，以及 `SemiCondensed*` 9 个字重）
- **`.SFNSRounded-*`**（9 个字面：Ultralight 至 Black）
- **`.SFNSMono-*`**（12 个字面：Light 至 Heavy 含斜体）
- **`.SFCompact-*`**（18 个字面：Ultralight 至 Black 含斜体）
- **`.SFCompactRounded-*`**（9 个字面：Ultralight 至 Black）
- **`.NewYork-*`**（12 个字面：Regular 至 Black 含斜体）

---

## 三、迁移到 Linux `fontconfig` 时的实用对照建议

如果你打算参考上述 macOS 官方回退链来配置 Linux `~/.config/fontconfig/fonts.conf`，需注意以下 **4 处工程差异**：

1. **苹方（`PingFang`）替换**：
   快照中的 `Reserved/PingFangUI.ttc` 使用苹果私有 `hvgl` 轮廓格式，Linux 主流 FreeType（< 2.15）无法读取。请改用旧版静态 `PingFang.ttc`（`PingFang SC` / `PingFang TC` / `PingFang HK`）或快照中完整可用的 `Hiragino Sans GB`（冬青黑体简体）。
2. **`SF Pro` / `New York` 的隐藏家族名**：
   `.SF NS`、`.New York` 家族名带有前导点 `.`，网页 CSS 通常无法直接命中。若作为系统默认无衬线/衬线使用，建议在 `fonts.conf` 中直接按其真实注册家族名或通过 `<alias>` 映射为 `.SF NS` / `.New York`。
3. **印度文（`.AppleIndicFont`）替换**：
   `SFIndia.ttc` 内的 9 个字面同样带有前导点 `.`（且不含任何拉丁字母），可以直接把标准西文兜底放在前面、后面接 `.SF Devanagari` 等；若希望使用无前导点、易管理的字体名，对应 `Kohinoor Devanagari` / `Kohinoor Bangla` / `Kohinoor Gujarati` / `Mukta Mahee` / `Noto Sans Kannada` / `Noto Sans Oriya` 等（macOS 自身也把它们紧跟在 `.AppleIndicFont` 之后）。
4. **中文楷体（`STKaitiSC`）**：
   macOS 的 `cursive` 回退链指向 `STKaitiSC-Regular`，但快照中 `Kaiti.ttc` 位于 `Subsets/`（仅 25 字形占位）。Linux 上如需楷体回退，需使用完整版楷体或交由 `Songti SC` 兜底。
