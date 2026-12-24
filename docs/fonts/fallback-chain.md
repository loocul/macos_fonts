# macOS 27 (`26B7131`) CoreText Default Font Fallback Chain Reference

**English** | [简体中文](fallback-chain.zh-CN.md)

This document is compiled from the official **macOS 27 (Build `26B7131`)** system image.

Because modern macOS has removed loose on-disk `DefaultFontFallbacks.plist` and `CTPresetFallbacks.plist` files, these results were **losslessly reconstructed** by decoding the `dyld_shared_cache` inside `26B7131__MacOS/AssetData/payloadv2/image_patches/cryptex-system-arm64e.x1` with `liblzraven`, and reading the constant dictionaries directly from the `__TEXT.__cstring` and `__AUTH_CONST` (`__cfstring` / `__objc_dictobj` / `__objc_arrayobj`) sections of the `CoreText.framework/Versions/A/CoreText` Mach-O binary.

- Raw system default fallback dictionary (10 top-level categories): [DefaultFontFallbacks.json](../../data/coretext/DefaultFontFallbacks.json)
- Raw preset face cascade table (87 faces): [CTPresetFallbacks.json](../../data/coretext/CTPresetFallbacks.json)

---

## 1. Apple Virtual Placeholder Font Names → Actual Font Files

`CoreText`'s internal fallback tables make heavy use of **virtual placeholder PostScript names** starting with `.Apple*` or `.TimesFB`, which `CoreText` maps dynamically at runtime to concrete font files according to OS version and language characteristics (verified against `CoreText` `__cstring` and the font snapshot):

| CoreText Placeholder Name | Actual Family / PostScript Name | Actual Font File in Snapshot |
|---|---|---|
| `.AppleSimplifiedChineseFont-*` | `.PingFangSC-*` / `PingFangSC-*` (PingFang SC) | `FontServices.framework/.../Reserved/PingFangUI.ttc` |
| `.AppleTraditionalChineseFont-*` | `.PingFangTC-*` / `PingFangTC-*` (PingFang TC) | `FontServices.framework/.../Reserved/PingFangUI.ttc` |
| `.AppleHongKongChineseFont-*` | `.PingFangHK-*` / `PingFangHK-*` (PingFang HK) | `FontServices.framework/.../Reserved/PingFangUI.ttc` |
| `.AppleMacaoChineseFont-*` | `.PingFangMO-*` / `PingFangMO-*` (PingFang MO) | `FontServices.framework/.../Reserved/PingFangUI.ttc` |
| `.AppleJapaneseFont-*` | `.HiraKakuInterface-*` / `HiraginoSans-*` (Hiragino Sans) | `data/fonts/provenance/macos-system/Library/Fonts/ヒラギノ角ゴシック W0–W9.ttc` |
| `.AppleKoreanFont-*` | `.AppleSDGothicNeoI-*` / `AppleSDGothicNeo-*` | `data/fonts/provenance/macos-system/Library/Fonts/AppleSDGothicNeo.ttc` |
| `.AppleArabicFont-*` | `.SFArabic-*` (or legacy `GeezaPro`) | `data/fonts/provenance/macos-system/Library/Fonts/SFArabic.ttf` |
| `.AppleUrduFont-*` | `.NotoNastaliqUrduUI` / `.DecoTypeNastaleeqUrduUI` | `data/fonts/provenance/macos-system/Library/Fonts/NotoNastaliq.ttc` / `DecoTypeNastaleeqUrdu.ttc` |
| `.AppleThaiFont-*` | `.ThonburiUI` (optionally `SukhumvitSet`) | `data/fonts/provenance/macos-system/Library/Fonts/ThonburiUI.ttc` |
| `.AppleIndicFont-*` | `.SFDevanagari`, `.SFBangla`, `.SFGujarati`, `.SFGurmukhi`, `.SFKannada`, `.SFMalayalam`, `.SFOdia`, `.SFTamil`, `.SFTelugu` | `data/fonts/provenance/macos-system/Library/Fonts/SFIndia.ttc` (introduced in macOS 26, retained in `26B7131`) |
| `.TimesFB` | `Times` (`Times-Roman` serif fallback) | `data/fonts/provenance/macos-system/Library/Fonts/Times.ttc` |
| `.AppleSymbolsFB` | `AppleSymbols` | `data/fonts/provenance/macos-system/Library/Fonts/Apple Symbols.ttf` |
| `.AppleColorEmojiUI` | `AppleColorEmoji` | `data/fonts/provenance/macos-system/Library/Fonts/Apple Color Emoji.ttc` |
| `.AppleSystemFallback-*` | `.SFNS-*` (primary system UI font) | `data/fonts/provenance/macos-system/Library/Fonts/SFNS.ttf` / `SFNSItalic.ttf` |

---

## 2. Global Default Fallback Chains (`DefaultFontFallbacks.json`)

`DefaultFontFallbacks` contains **10 top-level keys**: `default`, `sans-serif`, `serif`, `monospace`, `ui-monospace`, `ui-rounded`, `ui-serif`, `cursive`, `fantasy`, and the shared tail `common`.

> **Note**: Dictionary entries such as `{ "zh-Hans": ..., "ja": ..., ... }` indicate **dynamic branching by current system/text language**; non-current language branches remain available further down as secondary fallbacks during matching. At runtime, many standard lists also append `common` and `.AppleColorEmojiUI`.

### 1. System UI Default (`default`) and `SF Pro` (`.SFNS-Regular`)

```text
1.  .AppleSystemFallback-Regular      (system UI default .SFNS-Regular)
2.  .SFGeorgian-Regular               (Georgian)
3.  HelveticaNeue                     (classic Latin UI compatibility)
4.  .AppleSymbolsFB                   (Apple Symbols)
5.  [language dispatch]:
      - zh-Hans: .AppleSimplifiedChineseFont-Regular  (PingFang SC)
      - zh-Hant: .AppleTraditionalChineseFont-Regular (PingFang TC)
      - zh-HK  : .AppleHongKongChineseFont-Regular    (PingFang HK)
      - zh-MO  : .AppleMacaoChineseFont-Regular       (PingFang MO)
      - ja     : .AppleJapaneseFont-Regular           (Hiragino Sans UI)
      - ko     : .AppleKoreanFont-Regular             (Apple SD Gothic Neo)
      - ar     : .AppleArabicFont-Regular             (.SF Arabic)
      - ur     : .AppleUrduFont-Regular               (Nastaliq Urdu)
      - my     : NotoSansMyanmar-Regular              (Myanmar)
      - my-Qaag: NotoSansZawgyi-Regular               (Myanmar Zawgyi)
6.  .SFHebrew-Regular                 (Hebrew)
7.  .AppleThaiFont-Regular            (.ThonburiUI)
8.  .AppleIndicFont-Regular           (9 Indic UI fonts in SFIndia.ttc)
9.  KohinoorDevanagari-Regular        (Devanagari supplement)
10. Kokonor                           (Tibetan)
11. KohinoorBangla-Regular            (Bangla)
12. KohinoorGujarati-Regular          (Gujarati)
13. MuktaMahee-Regular                (Gurmukhi)
14. NotoSansKannada-Regular           (Kannada)
15. KhmerSangamMN                     (Khmer)
16. LaoSangamMN                       (Lao)
17. MalayalamSangamMN                 (Malayalam)
18. NotoSansOriya                     (Odia)
19. SinhalaSangamMN                   (Sinhala)
20. .SFArmenian-Regular               (Armenian)
21. .LucidaGrandeUI                   (legacy UI symbol/extension fallback)
--- (in CTPresetFallbacks, .SFNS-Regular also appends the following common + Emoji) ---
22. TamilSangamMN                     (Tamil)
23. KohinoorTelugu-Regular            (Telugu)
24. NotoSansArmenian-Regular          (Armenian supplement)
25. EuphemiaUCAS                      (Canadian Aboriginal Syllabics)
26. Helvetica                         (Latin supplement)
27. Menlo-Regular                     (monospace and terminal symbols)
28. AppleSymbols                      (full symbol table)
29. STIXTwoMath-Regular               (math formula symbols)
30. Galvji                            (Cherokee)
31. KefaIII-Regular                   (Ethiopic/Latin slab serif)
32. .AppleColorEmojiUI                (color Emoji)
```

---

### 2. Web / Generic Sans-Serif (`sans-serif`)

Standard fallback order on macOS for CSS `font-family: sans-serif`:

```text
1. Helvetica
2. LucidaGrande
3. .AppleSymbolsFB
4. [language dispatch]:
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
5. Thonburi -> KohinoorDevanagari-Regular -> Kailasa (Tibetan)
   -> KohinoorBangla-Regular -> KohinoorGujarati-Regular -> MuktaMahee-Regular
   -> NotoSansKannada-Regular -> KhmerSangamMN -> LaoSangamMN
   -> MalayalamSangamMN -> NotoSansOriya -> SinhalaSangamMN
```

---

### 3. Monospace (`monospace` / `ui-monospace` / `.SFNSMono-Regular`)

Fallback chains used by terminals and code editors on macOS (showing `monospace` and `.SFNSMono-Regular`):

- **`monospace`**:
  `Menlo-Regular` → `Monaco` → `.AppleSymbolsFB` → `CourierNewPSMT` → `Helvetica` → `LucidaGrande` → `[language dispatch]` → `Ayuthaya` (Thai monospace) → `KohinoorDevanagari-Regular` → `Kailasa` → remaining Indic/Southeast Asian fonts
  - Language dispatch: `zh-Hans` uses `PingFangSC-Regular` → `PingFangTC-Regular`; `ja` uses `HiraginoSans-W3` → `HiraginoSansGB-W3`; `ko` uses `AppleSDGothicNeo-Regular`.
- **`.SFNSMono-Regular` (system UI monospace)**:
  `Menlo-Regular` → `Monaco` → `.AppleSymbolsFB` → `CourierNewPSMT` → `Helvetica` → `[.AppleArabicFont / .AppleJapaneseFont / .AppleSimplifiedChineseFont and other UI fonts]` → `.SFHebrew-Regular` → `Ayuthaya` → `.AppleIndicFont-Regular` → remaining South/Southeast Asian fonts → `LucidaGrande` → `common` → `.AppleColorEmojiUI`.

---

### 4. Serif (`serif` / `ui-serif` / `.NewYork-Regular`)

```text
1. .TimesFB (Times-Roman)
2. .AppleSymbolsFB
3. LucidaGrande (present only in standard serif)
4. [ar: GeezaPro / .AppleArabicFont-Regular, ur: NotoNastaliqUrdu / .AppleUrduFont-Regular]
5. Kokonor (Tibetan serif)
6. [language dispatch]:
     - zh-Hans: STSongti-SC-Regular  (Songti SC)
     - zh-Hant / zh-HK / zh-MO: STSongti-TC-Regular (Songti TC)
     - ja     : HiraMinProN-W3       (Hiragino Mincho W3)
     - ko     : AppleMyungjo         (Apple Myungjo)
     - my     : NotoSerifMyanmar-Regular
     - my-Qaag: NotoSansZawgyi-Regular
7. Thonburi -> ITFDevanagari-Book -> KohinoorBangla-Regular -> KohinoorGujarati-Regular
   -> MuktaMahee-Regular -> KannadaMN -> KhmerMN -> LaoMN -> MalayalamMN -> OriyaMN -> SinhalaMN
   (ui-serif and .NewYork-Regular also include .SF* UI fonts, the common tail, and Emoji)
```

---

### 5. Rounded UI (`ui-rounded` / `.SFNSRounded-Regular`), `cursive`, and `fantasy`

- **`ui-rounded` / `.SFNSRounded-Regular`**:
  Starts with `.AppleSystemFallback-Regular` and `.AppleSymbolsFB`; Arabic prefers the rounded variant `.SFArabicRounded-Regular` (`ui-rounded` also uses `.SFHebrewRounded-Regular`, `.SFGeorgianRounded-Regular`, and `.SFArmenianRounded-Regular`); CJK and Indic fall back to system UI fonts such as PingFang, Hiragino, AppleSDGothicNeo, and `SFIndia.ttc`.
- **`cursive`**:
  `Apple-Chancery` → `SnellRoundhand` → `.AppleSymbolsFB` → `GeezaPro` / `NotoNastaliqUrdu` → `Kokonor` → Chinese uses **`STKaitiSC-Regular` → `STSongti-SC-Regular`** (Traditional uses `STKaitiTC` → `STSongti-TC`), Japanese/Korean use `HiraMinProN-W3` / `AppleMyungjo`, followed by Thai and the legacy `MN` fonts.
- **`fantasy`**:
  Led by `Zapfino`; the rest is nearly identical to `cursive`.

---

### 6. The 87 Preset Faces Covered by `CTPresetFallbacks.json`

`CTPresetFallbacks.json` presets weight-matched fallback chains individually for each weight of the built-in system UI font families (for example, `.SFNS-Bold` falls back specifically to `HelveticaNeue-Bold`, `.AppleSimplifiedChineseFont-Bold`, `KohinoorDevanagari-Bold`, `STIXTwoMath-Regular`, `Galvji-Bold`, and `KefaIII-Bold`):

- **`.SFNS-*`** (27 faces: Ultralight through Black including italics, plus 9 `SemiCondensed*` weights)
- **`.SFNSRounded-*`** (9 faces: Ultralight through Black)
- **`.SFNSMono-*`** (12 faces: Light through Heavy including italics)
- **`.SFCompact-*`** (18 faces: Ultralight through Black including italics)
- **`.SFCompactRounded-*`** (9 faces: Ultralight through Black)
- **`.NewYork-*`** (12 faces: Regular through Black including italics)

---

## 3. Practical Notes for Porting to Linux `fontconfig`

When adapting the official macOS fallback chains above to Linux `~/.config/fontconfig/fonts.conf`, watch for these **4 engineering differences**:

1. **`PingFang` replacement**:
   `Reserved/PingFangUI.ttc` in the snapshot uses Apple's private `hvgl` outline format, which mainstream Linux FreeType (< 2.15) cannot read. Use the older static `PingFang.ttc` (`PingFang SC` / `PingFang TC` / `PingFang HK`) or the complete `Hiragino Sans GB` included in the snapshot instead.
2. **Hidden family names for `SF Pro` / `New York`**:
   The `.SF NS` and `.New York` family names carry a leading dot `.`, so web CSS typically cannot match them directly. When using them as default system sans-serif/serif fonts, map them in `fonts.conf` by their registered family names or via `<alias>` to `.SF NS` / `.New York`.
3. **Indic (`.AppleIndicFont`) replacement**:
   The 9 faces in `SFIndia.ttc` also carry a leading dot `.` (and contain no Latin letters). Place standard Latin fallbacks ahead of them, followed by `.SF Devanagari`, etc. If you prefer non-dotted, easier-to-manage names, use `Kohinoor Devanagari` / `Kohinoor Bangla` / `Kohinoor Gujarati` / `Mukta Mahee` / `Noto Sans Kannada` / `Noto Sans Oriya`, etc. (macOS itself places them immediately after `.AppleIndicFont`).
4. **Chinese Kaiti (`STKaitiSC`)**:
   macOS's `cursive` fallback chain points to `STKaitiSC-Regular`, but `Kaiti.ttc` in the snapshot resides under `Subsets/` (a 25-glyph stub). On Linux, supply a full Kaiti font or let `Songti SC` serve as the fallback.
