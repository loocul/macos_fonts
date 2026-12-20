# Layer 3 Compositing Design (`QuartzCore` / Metal & Linux Toolkits)

> **Scope**: Canonical design reference for Layer 3 (gamma-aware foreground/background blending) in the [4-layer architecture](../../../docs/rendering/four-layer-model.md). Raw symbol addresses, disassembly constants, and LUT byte tables live in [renderer re-findings](../re-findings.md) (RE-2 and RE-9). Ready-to-use Linux application presets live in [Layer 3 presets](../../../configs/layer3/README.md).

---

## 1. Boundary & Architectural Rule

Layer 3 belongs strictly to the compositor / toolkit / terminal shader, **never** inside `libft_macsmooth.so`:

1. `libft_macsmooth.so` hooks `FT_Load_Glyph` / `FT_Render_Glyph` (Layers 1–2) and outputs linear 8-bit grayscale alpha coverage (`0..255`). At glyph-load time, FreeType has neither foreground color, background color, nor framebuffer transfer curve.
2. Mutating coverage inside FreeType (`pow(a, gamma)` unconditionally) would darken both white-on-black and black-on-white asymmetrically and break callers (like Kitty, Ghostty, or Firefox WebRender) that already perform linear or gamma-aware compositing.

---

## 2. How macOS 27 Implements Layer 3

Reverse-engineering of `CoreGraphics` (RE-2) and `QuartzCore` / `default.metallib` (RE-9) establishes three distinct Layer 3 paths on macOS 27:

| Surface / Path | Component | Curve / Formula | Practical Effect |
| :--- | :--- | :--- | :--- |
| **1. CPU bitmap / backing store** | `CoreGraphics` (`_argb32_mark_constdeep`, RE-2) | Power `gamma = 2.0` (`sRGB -> gamma 2.0 linear -> alpha blend -> sqrt` back to `sRGB`) | Lightens black-on-white low/mid coverage smoothly and darkens white-on-black slightly less aggressively than linear blending over pure black. |
| **2. GPU 8-bit unshadowed atlas + Metal linear buffer** | `QuartzCore` (`buffer_image_blit_frag_lph` + `GammaLUTs`, RE-9 §1, §3) | IEC 61966-2-1 piecewise `to_linear` / `to_srgb` (`128 KiB` extended `half` LUT) when `fc_has_gamma_luts` is enabled | Standard physically linear blending in linear `sRGB` / extended Display P3 space; no `gamma = 2.0` text-specific shader exists in `default.metallib`. |
| **3. GPU 16-bit Font-Smoothed `Mosaic` atlas** | `QuartzCore` (`CA::CG::draw_glyph_bitmaps`, RE-9 §2) | Foreground luminance `floor((3*R + 4*G + B) / 8)` selects one of 3 32-entry coverage maps (`g = 1.666`) | `luma < 85` uses `1 - (1 - a)^(1/1.666)` (`black_on_white_map`); `luma > 170` uses `1 - (1 - a)^1.666` (`white_on_black_map`, preventing white-on-black haloing); midtones (`85..170`) use `identity_map`. |

---

## 3. Linux Toolkit Layer 3 Matrix (Fedora 45)

Audit findings from RE-9 §4 determine how each Linux consumer pairs with `libft_macsmooth.so`:

| Consumer | Native Layer 3 Support | Verified Status on Fedora 45 | Action in `configs/layer3/` |
| :--- | :--- | :--- | :--- |
| **Firefox (`WebRender`)** | `gamma_lut.rs` (`freetype.gamma`, `freetype.enhanced_contrast`) | Fully configurable at runtime via `user.js` (`about:config`). | [firefox-user.js](../../../configs/layer3/firefox-user.js): `gamma = 2000`, `enhanced_contrast = 0`. |
| **Kitty** | Native IEC `srgb2linear`/`linear2srgb` + `text_composition_strategy` | Linux default `platform` = `1.0 0` (pure IEC linear, zero extra contrast darkening). | [kitty.conf](../../../configs/layer3/kitty.conf): pin `text_composition_strategy 1.0 0` (avoid `1.7 30` double-darkening). |
| **Ghostty** | GPU shader `alpha-blending` | Supports `linear-corrected` and `linear` in config. | [ghostty.conf](../../../configs/layer3/ghostty.conf): `alpha-blending = linear-corrected` (or `linear` if thinner stems are preferred). |
| **GTK4 / GSK (`libgtk-4.so.1`)** | GPU `srgb_eotf`/`srgb_oetf` present in shaders, disabled for SDR text | SDR text blends in `srgb`; runtime knob `gtk-hint-font-metrics = 0` prevents metric rounding. | [gtk4-settings.ini](../../../configs/layer3/gtk4-settings.ini): `gtk-hint-font-metrics=0`. |
| **Qt6 (`libQt6Gui.so.6`)** | `FontSmoothingGamma = 1.7` + `QRasterPaintEngine::alphaPenBlt` | Hard-gated in `QFontEngineFT::init` to `CFF` fonts **without** `no-stem-darkening`; skipped for all TTF fonts (`SFNS.ttf`, `NewYork.ttf`, `PingFangUI.ttc`, `Menlo.ttc`). | Documented upstream limitation; no config knob exists without patching `qtbase`. |

---

## 4. Anti-Double-Darkening Pairing (Layer 2 + Layer 3)

Because `libft_macsmooth.so` already applies macOS-matched horizontal dilation (`~8 px` / `~11 px` ramp) and vertical `_vKernel` widening (`+10.9%` thin-bar ink in RE-7), Layer 3 must **not** stack aggressive extra contrast boosts on top:

- **Dark text on light backgrounds (`MACSMOOTH_THEME=light`, or auto-detected bright polarity)**:
  - Layer 2 widens stems moderately; Layer 3 linear / `gamma = 2.0` blending naturally softens jagged diagonals without muddy thickening.
- **Light text on dark backgrounds (`MACSMOOTH_THEME=dark`, or auto-detected dark polarity)**:
  - Naive sRGB blending (`alpha * fg + (1 - alpha) * bg`) already looks thinner/crisper than linear blending over pure black, and `libft_macsmooth.so`'s dark-polarity dilation schedule applies reduced weight for high smoothing levels.
  - Using `IEC sRGB linear` (`Kitty 1.0 0`) or `enhanced_contrast = 0` (`Firefox`) restores correct anti-aliased edge smoothness without triggering the white-stem bloating seen with Kitty's `1.7 30` or Firefox `enhanced_contrast > 0`.

Visual inspection across all four curves (`srgb_naive`, `quartzcore_lut`, `cg_gamma2`, `iec_srgb_linear`) is generated by:

```bash
python3 renderer/tests/render_compare.py --layer3
```
