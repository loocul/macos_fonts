# 189.4 PPI HiDPI: FreeType and Fontconfig Benchmarks

**English** | [简体中文](hidpi-benchmarks.zh-CN.md)

> Scope: Empirical Fontconfig and FreeType results on Fedora 45 / `freetype-2.14.3` at 189.4 PPI, along with the corresponding macOS reference parameters.

## 1. Environment Variable Diagnostics

| Environment Variable Configuration | Host Measurement | Conclusion & Recommendation |
|---|---|---|
| `QT_NO_SYNTHESIZED_BOLD="1"` | **Recognized** by `libQt6Gui.so.6` (`qt6-qtbase-6.12.1`; not by Qt5); prevents variable fonts (that already include native Bold) from getting synthetic bold stacked on top, which causes blurry text (QTBUG-112136) | **Recommended to keep** |
| `FREETYPE_PROPERTIES` paired with `hintnone` | `freetype-2.14.3` (measured at 20px): `SFNS`/`PingFangUI`/`MapleMono` **+0.0% (completely ineffective)**; only CFF `SF-Mono.otf` **+13.4%**, causing mismatched TTF/OTF stroke weights on the same screen | **Do not copy under `hintnone`** |
| Aggressive internet curve `500,400,1000,400,2500,400,4000,0` (with `hintslight`) | Measured at 20px–34px: `PingFangUI` jumps **+23%~28%**, `MapleMono` jumps **+26.7%**, causing muddy CJK glyphs and distorted Nerd Font icons under Linux sRGB blending | **Too aggressive; not recommended as-is** |
| Mild HiDPI curve `500,200,1000,160,2500,140,4000,0` (with `hintslight`) | Measured at 22px–34px (corresponding to 8.5–13pt at 189.4 PPI): `SFNS` +2.7%~4.6%, `PingFangUI` +5.0%~8.6%, `SF-Mono` +3.7%~8.8%, keeping TTF/OTF gains aligned | Best mild curve if light darkening is enabled |

## 2. Subtle Differences in `autohint` and `hinting`/`hintstyle`

1. **`autohint` must stay `false`**:
   - Under `hintslight` (`FT_LOAD_TARGET_LIGHT`), FreeType already **automatically** routes TrueType (`.ttf`/`.ttc`) through the `autofitter` (`autohint=false` and `true` are pixel-for-pixel identical), so `autofitter:no-stem-darkening=0` still applies;
   - Conversely, setting `autohint=true` (`FT_LOAD_FORCE_AUTOHINT`) for OpenType CFF (`.otf`) **forcibly kicks out Adobe's native CFF engine**, downgrading to the generic autofitter and making `cff:*` parameters ineffective.
2. **`hinting=true hintstyle=hintnone` vs `hinting=false hintstyle=hintnone`**:
   - In the `FcPatternGetBool` logic of Cairo / Qt / Skia / Firefox, both resolve to `FT_LOAD_NO_HINTING`; however, older or minimal apps may check only one of the two, and the system default `/etc/fonts/conf.d/10-hinting-slight.conf` injects `hintslight`. The safest approach is therefore to **explicitly set both `hinting=false` + `hintstyle=hintnone`** (or both `hinting=true` + `hintstyle=hintslight` when enabling `hintslight`).

## 3. FreeType Stem Darkening Benchmark Under `hintnone`

The data below was measured directly on `freetype-2.14.3-3.fc45.x86_64`. For the matching Fontconfig setup, see [Fontconfig Configuration](../../configs/fontconfig/README.md).

| Font (Format) | `hintnone` + `FREETYPE_PROPERTIES` stem darkening | `hintslight` + aggressive curve (`400`) | Issue |
| :--- | :---: | :---: | :--- |
| `SFNS.ttf` (TTF) | **+0.0%** (bypassed) | +13.6% (20px) | Autofitter does not run under `FT_LOAD_NO_HINTING` |
| `PingFangUI.ttc` (TTF) | **+0.0%** (bypassed) | +25.3% (20px) | Autofitter does not run under `hintnone`; `400` curve is too thick under `hintslight` |
| `MapleMono-NF-CN-Regular.ttf` (TTF) | **+0.0%** (bypassed) | +26.7% (20px) | Same as above |
| `SF-Mono-Regular.otf` (CFF) | **+13.4%** (active) | +13.3% (20px) | CFF engine still darkens under `hintnone`, inconsistent with TTF |

Additional conclusions:

- At 189.4 PPI, 10–13 pt UI/body text is roughly 26–34 physical pixels; by this size range, FreeType's default `(500,400,1000,275,1333,275,2333,0)` curve has attenuated heavily (`2333` = 2.333 px stem width).
- Switching to `hintslight` adds vertical pixel-grid snapping and forces FreeType through the autofitter, breaking unhinted glyph geometry.
- The renderer therefore uses `LD_PRELOAD` to apply macOS-derived outline dilation directly on the `FT_LOAD_NO_HINTING` path; see [Renderer Specification](../../renderer/docs/spec.md) and [Reverse-Engineering Findings](../../renderer/docs/re-findings.md).
