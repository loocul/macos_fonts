# macOS 27 Font OpenType Audit: Variable Fonts, Private Axes, and Private SFNT Tables

**English** | [简体中文](opentype-audit.zh-CN.md)

> Scope: Structured inventory of outline formats, variable font axes, private/AAT SFNT tables, and `SFIndia.ttc` across the 639-font system snapshot.

## 1. Outline Format Overview (Original System 639 vs Runtime 640)

| Outline Type | Original Snapshot (`macos-system/`, 639) | Runtime Catalog (`catalog/`, 640) | Notes |
|---|---:|---:|---|
| TrueType (`glyf`) | 445 | 454 | Primary desktop and system UI fonts (including the replaced non-`hvgl` variable `PingFangUI.ttc`) |
| OpenType CFF (`CFF `) | 189 | 183 | `SF-Mono-*.otf`, `STIX*`, `ToppanBunkyu*`, Japanese script/rounded OTFs, etc. |
| OpenType `CFF2` Variable | 3 | 3 | `SFIndia.ttc` (9 faces), `NovemberIndia.otf`, `OctoberIndia.otf` |
| Apple private `hvgl` | **1** | **0** | Original `PingFangUI.ttc` (replaced/removed from runtime) |
| Bitmap-only (`bdat`/`bloc`, no outlines) | **1** | **0** | `NISC18030.ttf` (excluded from runtime) |

## 2. Inventory of All 39 Original Variable Fonts (`fvar`)

The five standard registered OpenType axes are: `wght` (weight), `wdth` (width), `opsz` (optical size), `ital` (italic), and `slnt` (slant).

### A. 13 Apple Variable Fonts Containing Non-Standard Private Axes (5 Private Axes Total)

| Filename (Original Snapshot) | Faces | Private Axis `[min : def : max]` | `HIDDEN` | Co-present Standard Axes `[min : def : max]` |
|---|---:|---|---:|---|
| `SFNS.ttf` | 1 | `GRAD [400 : 400 : 1000]` | Yes | `wdth [30:100:150]`, `opsz [17:28:96]`, `wght [1:400:1000]` |
| `SFNSItalic.ttf` | 1 | `YAXS [400 : 400 : 1000]` | Yes | `opsz [17:28:28]`, `wght [1:400:1000]` |
| `SFNSRounded.ttf` | 1 | `GRAD [400 : 400 : 1000]` | Yes | `wght [1:400:1000]` |
| `SFNSMono.ttf` | 1 | `YAXS [294.67 : 294.67 : 900]` | Yes | `wght [294.67:294.67:900]` |
| `SFNSMonoItalic.ttf` | 1 | `YAXS [294.67 : 294.67 : 900]` | Yes | `wght [294.67:294.67:900]` |
| `SFMono-Terminal.ttf` | 1 | `YAXS [294.67 : 294.67 : 900]` | Yes | `wght [294.67:294.67:900]` |
| `SFMonoItalic-Terminal.ttf` | 1 | `YAXS [294.67 : 294.67 : 900]` | Yes | `wght [294.67:294.67:900]` |
| `SFCompact.ttf` | 1 | `GRAD [400 : 400 : 1000]` | Yes | `opsz [19:19:20]`, `wght [1:1000:1000]` |
| `SFCompactItalic.ttf` | 1 | `GRAD [400 : 400 : 1000]` | Yes | `opsz [19:19:19]`, `wght [1:1000:1000]` |
| `NewYork.ttf` | 1 | `GRAD [0 : 0 : 1]` | Yes | `opsz [12:256:256]`, `wght [400:400:1000]` |
| `NewYorkItalic.ttf` | 1 | `GRAD [0 : 0 : 1]` | Yes | `opsz [12:256:256]`, `wght [400:400:1000]` |
| `ADTNumeric.ttc` | 12 | `GRAD [400:400:1000]` (hidden), `HGHT [100:100:500]` (**public**), `SOFT [0:70:100]` (**public**) | See left | `wdth [30:100:150]`, `wght [1:400:1000]`, `opsz [12:256:256]` |
| **Original** `PingFangUI.ttc` (`hvgl=True`) | 32 | `WDTH [1 : 500 : 1000]`, `HGHT [1 : 500 : 1000]` | Both Yes | `wght [100:501:900]` |

- **Semantics of the 5 private axes**:
  - `GRAD` (Grade): Fine visual weight adjustment without altering advance widths or line breaks (dark-mode compensation, accessibility bold, and `G1–G4` steps in `ADTNumeric`);
  - `YAXS`: Internal vertical/structural proportion compensation axis in italic and monospaced SF families;
  - `HGHT`: Glyph box height adjustment axis in adaptive lock-screen numerals (`ADTNumeric.ttc`) and original `PingFangUI`;
  - `SOFT`: Present only in `.New York Soft Numeric` (4 faces) within `ADTNumeric.ttc`, adjusting numeral corner roundness;
  - `WDTH` (uppercase): Proprietary hidden width axis in original `PingFangUI.ttc` (the standard axis is lowercase `wdth`).
- **Note on the runtime replacement `PingFangUI.ttc`**: `data/fonts/catalog/01_Apple_UI/PingFang_Variable/PingFangUI.ttc` is an externally extracted and converted non-`hvgl` build (`PingFangUI.tahoe.26.4.1.wght.wdth.ttc`) containing 5 faces (`PingFang UI SC/TC/HK/MO/JA`), using only standard `glyf`/`gvar` outlines and standard axes **`wght [100:500:900]` and `wdth [80:100:120]`**, which Linux FreeType reads cleanly.

### B. Remaining 26 Variable Fonts with Standard Axes Only (Complete List)

| Category | Filename | Standard Axes `[min : def : max]` |
|---|---|---|
| Apple UI / Latin | `ADTGaramond.ttf` | `wght [270:410:1000]`, `opsz [17:40:225]` |
| Apple UI / Latin | `SFProRoundedStatusBar.ttf` | `wght [1:400:1000]`, `wdth [60:100:100]` |
| Apple UI / Latin | `SFCompactRounded.ttf`, `SFCamera.ttf` | `wght [1:400:1000]` |
| Apple UI / World Scripts | `SFArabic.ttf`, `SFArabicRounded.ttf` | `wght [1:400:1000]`, `opsz [17:28:80]` |
| Apple UI / World Scripts | `SFArmenian.ttf`, `SFGeorgian.ttf`, `SFHebrew.ttf`, `SFIndia.ttc` (9 faces, `CFF2`) | `wght [1:400:1000]`, `opsz [17:28:28]` |
| Apple UI / World Scripts | `SFArmenianRounded.ttf`, `SFGeorgianRounded.ttf`, `SFHebrewRounded.ttf` | `wght [1:400:1000]` |
| Apple UI / World Scripts | `ThonburiUI.ttc` (2 faces) | `wght [300:400:700]` |
| Apple CoreText | `CJKSymbolsFallback.ttc` (10 faces) | `wght [250:542:900]`, `opsz [19:20:20]` |
| Classic Variable Pioneer | `Skia.ttf` | `wght [0.48:1.0:3.2]`, `wdth [0.62:1.0:1.3]` (legacy ratio values, not CSS 100–900) |
| Math / Minor Scripts / Subsets | `STIXTwoText.ttf`, `STIXTwoText-Italic.ttf`, `Brill-Roman.ttf`*, `Brill-Italic.ttf`* | `wght [400:400:700]` |
| Math / Minor Scripts / Subsets | `KefaIII.ttf` | `wght [300:400:800]` |
| Math / Minor Scripts / Subsets | `NotoSansNagMundari-Regular.ttf` | `wght [400:400:700]` |
| Math / Minor Scripts / Subsets | `NotoSansSyriac-Regular.ttf` | `wght [100:400:900]` |
| Downloadable Indic Fonts* | `NovemberBanglaTraditional.ttf`*, `NovemberIndia.otf`* (`CFF2`), `OctoberIndia.otf`* (`CFF2`) | `wdth [67:100:100]`, `wght [1:400:900]` |

> Note: The 5 files marked `*` are name-only preview stubs under `Subsets/` in the original system snapshot and have been replaced in `catalog/` with full fonts fetched from Apple's CDN (`catalog/` contains 33 variable font files in total: adding variable `PingFangUI.ttc` and full `November*`/`October*`/`Brill*`, while removing non-desktop fonts such as `SFCompact*`/`SFCamera`/`ADTNumeric`/`SFProRoundedStatusBar`).

## 3. Inventory of All 34 Non-Standard / Apple Private / AAT SFNT Tables (639-File Scan)

The 34 measured table tags outside standard OpenType are grouped as follows:

1. **Apple private / special glyph tables directly affecting Linux compatibility**:
   - `hvgl` + `cidg` (1: original `PingFangUI.ttc`): Hierarchical Variable Glyphs, unparseable by Linux FreeType < 2.15.
   - `sbix` + `bgcl` + `cntr` (1: `Apple Color Emoji.ttc`): Apple embedded PNG bitmap color Emoji; if Fontconfig globally sets `embeddedbitmap=false`, it must explicitly re-enable `embeddedbitmap=true` for this font or Emoji will not render.
   - `COLR` (1: `SFCash-Chiseled.otf`): Vector color font exclusive to Apple Pay/Cash (the only built-in `COLR` font in the system).
   - `bdat` / `bloc` / `bhed` (6: `NISC18030.ttf` has only these pure bitmap tables with no vector outlines; the other 5 are `Geneva.ttf`, `Monaco.ttf`, `AppleMyungjo.ttf`, `Cochin.ttc`, and `Courier New.ttf` with embedded crisp small-size bitmaps).
   - `cmap format 13` (1: `LastResort.otf`): Contains only 7 replacement-box glyphs yet maps nearly every Unicode code point; without Fontconfig handling it truncates `fc-match -s` fallback chains.
   - `strk` (1: `MacintoshSkeletal.otf`): Boot "hello" single-stroke skeleton animation font with no normal closed filled outlines.
   - `CFF2` (3: `SFIndia.ttc`, `NovemberIndia.otf`, `OctoberIndia.otf`): Modern `CFF2` variable outlines; rendered normally by FreeType + HarfBuzz.
2. **Apple AAT layout extension tables** (16 tags; on Linux, modern HarfBuzz supports core `morx`/`kerx`/`trak`/`feat`/`ankr`, while some legacy tables such as `just`/`opbd`/`Zapf` are only fully utilized by CoreText):
   - `morx` (127), `feat` (119), `prop` (59), `Zapf` (50), `just` (45), `trak` (37), `bsln` (28), `ltag` (25), `fdsc` (18), `kerx` (18), `ankr` (13), `fmtx` (5), `lcar` (2), `opbd` (2), `xref` (2), `clas` (1: `Skia.ttf`).
3. **Tooling / legacy private tags** (6 groups):
   - `FFTM` (33: FontForge timestamps, `STIX*`), `fond` (33: Classic Mac FOND legacy table), `TSIV` (6), `MTfn` (3: Monotype), `BUSG`/`SOPG` (1: `Futura.ttc`), `CVTM`/`TPNM` (1: `AppleMyungjo.ttf`), `LCCL`/`LCCN` (1: `Type Embellishments One LET.ttf`).

## 4. `SFIndia.ttc` Deep-Dive Conclusions

`SFIndia.ttc` (2.16 MB, `© 2025 Apple Inc.`, `CFF2`) is Apple's newly introduced unified multi-Indic UI variable font collection, containing 9 faces whose family names start with `.`, each carrying `wght [1:400:1000]` + `opsz [17:28:28]` and a full set of 9 named instances:

| Face | Family Name | Unicode Block | Primary Block Coverage | Total Glyphs |
|---:|---|---|---:|---:|
| 0 | `.SF Bangla` | `0980–09FF` | 94/96 (97.9%) | 637 |
| 1 | `.SF Devanagari` | `0900–097F` | 128/128 (100%) | 1,035 |
| 2 | `.SF Gujarati` | `0A80–0AFF` | 91/91 (100%) | 711 |
| 3 | `.SF Gurmukhi` | `0A00–0A7F` | 80/80 (100%) | 184 |
| 4 | `.SF Kannada` | `0C80–0CFF` | 90/92 (97.8%) | 602 |
| 5 | `.SF Malayalam` | `0D00–0D7F` | 118/118 (100%) | 199 |
| 6 | `.SF Odia` | `0B00–0B7F` | 91/91 (100%) | 517 |
| 7 | `.SF Tamil` | `0B80–0BFF` | 72/72 (+2 new code points) | 178 |
| 8 | `.SF Telugu` | `0C00–0C7F` | 100/101 (99.0%) | 880 |

Key properties: **zero Latin letters/digits** (ASCII contains only space `U+0020` and colon `U+003A`), so it must be mounted as a fallback behind Latin fonts; it uses standard OpenType `GSUB`/`GPOS` rather than AAT `morx`, so Linux HarfBuzz shapes it cleanly out of the box.

## 5. Linux Support Status, Hook Feasibility, and Unused-Table Classification

> This section is the single source of truth in this workspace for Linux support status and `LD_PRELOAD` hook boundaries of Apple private tables and non-standard axes; other documents link here rather than duplicating this table.

### 5.1 Support and Hook Boundaries for the 5 Non-Standard Private Axes

| Private Axis | Fonts | Linux Support Status | `LD_PRELOAD` Hook Feasibility & Conclusion |
|---|---|---|---|
| `GRAD` | `SFNS*`, `NewYork*`, `SFCompact*`, `ADTNumeric.ttc` | **Full runtime support** | Automatically driven and normalized in `libft_macsmooth.so`, handling heterogeneous design ranges (e.g., `[400..1000]` vs `[0..1]`), linked to dark/high-contrast themes, and respecting explicit caller coordinates and named instances. |
| `YAXS` | `SFNSItalic.ttf`, `SFNSMono*.ttf`, `SFMono*-Terminal.ttf` | **Full runtime support** | Zero hardcoded references across all 8 macOS 27 frameworks (`AppKit`/`CoreGraphics`/`CoreText`/`CoreUI`/`SwiftUI`/`UIFoundation`/`libFontParser`/`libhvf`); it is a pure vertical weight-compensation axis baked directly into `fvar` named instances (see [RE-10](../../renderer/docs/re-findings.md#re-10-private-variation-axes-wdth-hght-yaxs-across-8-macos-27-frameworks--linux-toolkit-audit)). Qt6 applies it natively via named instances; `libft_macsmooth.so` (`MACSMOOTH_YAXS=1`) automatically fills it via piecewise linear interpolation from the `fvar` named-instance table for Pango/Cairo/GTK4 callers that bypass named instances. |
| `WDTH` (uppercase) | Original `PingFangUI.ttc` | Offline preservation only | **0 hits** across all 8 macOS 27 frameworks (`CoreText` only maps lowercase `'wdth'`); forwarded via `libFontParser` as an `F2Dot14` index into `HVF_set_axis_value` only when a caller explicitly passes the FourCC. Preserved offline by [hvgl2ot](../../tools/hvgl2ot/docs/re-findings.md); the runtime catalog already uses the converted `PingFangUI.ttc` with standard lowercase `wdth`, so no runtime hook is needed. |
| `HGHT` | `ADTNumeric.ttc`, original `PingFangUI.ttc` | Offline preservation / no automatic driving | **0 hits** across all 8 macOS 27 frameworks (`libFontParser`'s known-axis table also omits `WDTH`/`HGHT`/`YAXS`); activates only through the generic variable-font pipeline when lock-screen UI or a caller explicitly passes the FourCC (`ADTNumeric.ttc` pairs it with `gvar`/`HVAR`/`VVAR`/`MVAR` and has been excluded from the runtime catalog; original `PingFangUI.ttc` only scales outline vertical proportion and keeps every named instance fixed at `500`). Unsuitable for low-level hooking. |
| `SOFT` | `ADTNumeric.ttc` | No automatic driving (font excluded) | Lock-screen numeral corner-roundness slider, also driven strictly by explicit UI input, and its font is excluded from the runtime catalog; unsuitable for low-level hooking. |

### 5.2 Classification and Hook Boundaries for the 34 Non-Standard / Apple Private / AAT Tables

1. **Solved or natively supported by upstream Linux**:
   - `hvgl` / `hvpm`: Compiled completely offline into `glyf+gvar` or `VARC` by [hvgl2ot](../../tools/hvgl2ot/docs/re-findings.md); a runtime hook would have to intercept `FT_Open_Face` to fabricate placeholder `glyf`/`loca` tables and would still be bypassed by Fontconfig scanning, HarfBuzz direct SFNT reads, and statically linked apps (Chrome/Firefox/Electron), so runtime hooking is explicitly ruled out (see [renderer/AGENTS.md](../../renderer/AGENTS.md)).
   - `sbix` (`Apple Color Emoji.ttc`): Decoded natively by FreeType; paired with [Fontconfig configuration](../../configs/fontconfig/README.md) enabling `embeddedbitmap=true` specifically for it, and outline dilation is skipped via `FT_HAS_COLOR` in `libft_macsmooth.so`.
   - `cmap format 13` (`LastResort.otf`): Cleared of spurious language tags and sunk to the bottom by `05-scan-lastresort.conf` so it never truncates fallback chains.
   - `CFF2` (`SFIndia.ttc`, `NovemberIndia.otf`, `OctoberIndia.otf`): Rendered natively by FreeType + HarfBuzz.
   - `morx` / `feat` / `kerx` (all 18 measured fonts are v2/v3, 0 are v4) / `ankr` (13 fonts, v0) / `trak` (37 fonts): Natively supported in Linux HarfBuzz 15 (see [renderer/docs/re-findings.md](../../renderer/docs/re-findings.md) RE-4/RE-8 for verification details). Apps dynamically linked to `libharfbuzz.so.0` that forget to call `hb_font_set_ptem` could theoretically be patched by a hook, but GTK4/Qt6 already pass `ptem`, and Firefox's statically bundled HarfBuzz cannot be intercepted via `LD_PRELOAD`.
2. **Architecturally impossible to implement completely via FreeType / HarfBuzz hooks (higher-level layout / editor / metadata layer)**:
   - Paragraph and line layout tables: `just` (45 fonts, including `TFont::GetTrackingFloor`), `opbd` (2 fonts), `bsln` (28 fonts), `lcar` (2 fonts) — require line breaking, line width, cross-run baseline alignment, or editor caret/selection context unavailable to low-level rendering hooks.
   - Query and superseded metadata tables: `Zapf` (50 fonts, glyph metadata index), `prop` (59 fonts; on Linux, bidi and mirroring properties are handled uniformly by Unicode/FriBidi/ICU/HarfBuzz), `ltag` (25 fonts, legacy language tag mapping).
3. **Apple special-purpose only (not general Linux desktop text rendering)**:
   - `strk` (`MacintoshSkeletal.otf` boot "hello" single-stroke skeleton animation), `bgcl` / `cntr` (`Apple Color Emoji.ttc` private auxiliary metadata, irrelevant to `sbix` PNG rendering), `cidg` (companion index in original `PingFangUI.ttc`, unnecessary after transcoding), `COLR` (only `SFCash-Chiseled.otf`, Apple Pay color numerals).
4. **Pure historical legacy and build-tool residue (unused in modern Linux rendering)**:
   - Classic Mac / early AAT: `fond` (33), `clas` (1: `Skia.ttf`), `fdsc` (18), `fmtx` (5), `xref` (2), `bdat` / `bloc` / `bhed` (bitmap-only `NISC18030.ttf` is excluded; embedded low-DPI bitmaps in the other 5 fonts are disabled under HiDPI via `embeddedbitmap=false` and already supported natively by FreeType, requiring no hook).
   - Tooling and vendor residue: `FFTM` (33), `TSIV` (6), `MTfn` (3), `BUSG` / `SOPG` (1), `CVTM` / `TPNM` (1), `LCCL` / `LCCN` (1).
