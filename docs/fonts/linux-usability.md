# Linux Font Usability Tiers, CoreText Private Layer Decisions, and Runtime Catalog

**English** | [简体中文](linux-usability.zh-CN.md)

> Scope: Classifies the original 639 system fonts for Linux / Fontconfig usability, decides which CoreText private fonts to keep or drop, and documents the layout of the runtime font catalog `data/fonts/catalog/`.

## 1. Three-Tier Linux Usability Audit of the Original 639 Fonts

1. **Unused / Completely Unusable (213)**: `Subsets/` preview stubs (176), the original `hvgl` `PingFangUI.ttc` (1), macOS private-framework and internal-only fonts (23, such as `MacintoshSkeletal.otf`, `AGC.otf`, `HYCuSong-CAICT.ttf`, `pcf.otf`, `WorkflowGlyphs.ttf`, PassKit/CoreRecognition, etc.), watchOS `.SF Compact*` and numeric-only fonts (12), and the bitmap-only `NISC18030.ttf` (1).
2. **Primary Practical Workhorses (157)**: `SF Pro` / `New York` / `SF Mono`, core CJK fonts, classic Latin fonts, Microsoft-compatible fonts, open-source `Source Code Pro` / `Lato`, `STIX Two`, and `Apple Color Emoji`.
3. **Optional Supplements / Historical Compatibility (269)**: `ApplicationSupport/` (53) and display/script fonts (21), modern minority/regional scripts (90), Noto historical and minority scripts (102), Braille (5), etc.

## 2. Retention Strategy for the CoreText Private Fallback Layer

| Private Font | Decision | Rationale & Configuration Strategy |
|---|---|---|
| `LastResort.otf` | **Keep, sink to bottom** | Should not be blocked; displays boxed Unicode block indicators when all fonts lack a glyph. Must be paired with `05-scan-lastresort.conf` to clear its language tags and lower its priority so it stays at the end of `fc-match -s` |
| `CJKSymbolsFallback.ttc` | **Keep** | Native CoreText CJK punctuation/symbol supplement layer (10-face variable font) |
| `ThonburiUI.ttc` | **Keep** | Modern variable-weight Thai UI layer (superior to static `Thonburi.ttc`) |
| `DecoTypeNastaleeqUrdu.ttc` | **Keep (language-scoped)** | Prioritized only under `ur` (Urdu) rules so it does not affect other Arabic text |
| `AquaKana.ttc` | **Remove (moved to conflict quarantine)** | Legacy kana matching layer; modern systems already have `Hiragino Sans` |

## 3. Runtime Directory Layout (`data/fonts/catalog/`, 640 Standalone Copies)

To keep the workspace portable without external symlinks, a zero-symlink standalone copy layout is used:
- `01_Apple_UI/` (25): `SF_Latin` (10), `SF_Scripts` (10), `PingFang_Variable` (1: converted variable `PingFangUI.ttc`), `PingFang_Static` (1: static `PingFang.ttc`), `CoreText_Special` (3: `CJKSymbolsFallback.ttc`, `DecoTypeNastaleeqUrdu.ttc`, `LastResort.otf`)
- `02_CJK/` (80): `Chinese` (36, including 6 `LXGW WenKai` files plus CDN-fetched `Kaiti`/`Yuanti`/`Lantinghei`), `Japanese` (27), `Korean` (17)
- `03_Latin/` (191): `Sans` (60), `Serif` (49), `Mono` (40, including 16 `MapleMono-NF-CN` files + 12 static `SF-Mono-*.otf` files), `Display_Script` (42)
- `04_World_Scripts/` (186): `MiddleEast_Caucasian` (43), `SouthAsia_Tibetan` (110), `SoutheastAsia` (29), `Indigenous_African` (4)
- `05_Historical_Noto/` (102): full set of 102 Noto minority/historical script fonts
- `06_Symbols_Math_Emoji/` (48): `Emoji` (1), `Math_STIX` (32), `Symbols_Dingbats` (10), `Braille` (5)
- `99_Disabled_Conflicts/` (8): `AquaKana.ttc` and duplicate/legacy placeholder conflict files (globally rejected by `00-rejects.conf`)
