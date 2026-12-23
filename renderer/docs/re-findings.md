# macOS 27 Font Rendering Reverse-Engineering Findings (`26B7131`, `arm64e`)

> Reverse-engineering documentation derived from IDA Pro analysis of macOS 27 (`26B7131`, `dyld_shared_cache_arm64e_x1`).
> Target Linux environment: Fedora (`x86_64`), Wayland (Niri), **189.4 PPI HiDPI** (typical UI/body sizes 10–13 pt render at 26–34 physical px).

## Contents

- [RE-1: Layer 2 Outline Dilation & Font Smoothing (`CoreGraphics`)](#re-1-layer-2-outline-dilation--font-smoothing-coregraphics)
- [RE-2: Layer 2 Rasterizer & Layer 3 Gamma / Contrast LUT Reference (`CoreGraphics`)](#re-2-layer-2-rasterizer--layer-3-gamma--contrast-lut-reference-coregraphics)
- [RE-3: Layer 1 `opsz` Optical Size Binding (`CoreText` & `libFontParser.dylib`)](#re-3-layer-1-opsz-optical-size-binding-coretext--libfontparserdylib)
- [RE-4: Layer 1 AAT `trak` Tracking (`CoreText`)](#re-4-layer-1-aat-trak-tracking-coretext)
- [RE-5: Layer 1 `'GRAD'` Optical Grade & Linux Toolkit Verification](#re-5-layer-1-grad-optical-grade--linux-toolkit-verification)
- [RE-6: CoreGraphics `_vKernel` & `AppKit` / `UIFoundation` / `CoreUI` Polarity Linkage](#re-6-coregraphics-_vkernel--appkit--uifoundation--coreui-polarity-linkage)
- [RE-7: Layer 2 Edge Cases — Quantization Table, Size Cutoff, AA Contrast Shaping & Rotated/Vertical Transforms](#re-7-layer-2-edge-cases--quantization-table-size-cutoff-aa-contrast-shaping--rotatedvertical-transforms)
- [RE-8: Layer 1 Extended CoreText Shaping & Layout Parity](#re-8-layer-1-extended-coretext-shaping--layout-parity-tracking-floor-ankrkerx-opbdjust-cross-script-metrics--baselines)
- [RE-9: Layer 3 GPU Compositing (`QuartzCore` / Metal) & Linux Toolkit Audit](#re-9-layer-3-gpu-compositing-quartzcore--metal--linux-toolkit-audit)
- [RE-10: Private Variation Axes (`WDTH`, `HGHT`, `YAXS`) Across 8 macOS 27 Frameworks & Linux Toolkit Audit](#re-10-private-variation-axes-wdth-hght-yaxs-across-8-macos-27-frameworks--linux-toolkit-audit)

---

## Target Images & Base Addresses

| Binary | In-Cache Path | Base Address | Notes |
| :--- | :--- | :--- | :--- |
| `CoreGraphics` | `/System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics` | `0x181e98000` | `libRIP.A.dylib` is merged into `CoreGraphics` in macOS 27 |
| `CoreText` | `/System/Library/Frameworks/CoreText.framework/Versions/A/CoreText` | `0x18dfe6000` | Optical size (`opsz`), AAT `trak`, `GRAD`, `kerx`/`ankr`/`bsln`, named instances |
| `libFontParser.dylib` | `/System/Library/PrivateFrameworks/FontServices.framework/libFontParser.dylib` | `0x19395d000` | Named-instance `opsz`, axis registry, `hvgl` passthrough, bitmap provider queries |
| `QuartzCore` | `/System/Library/Frameworks/QuartzCore.framework/Versions/A/QuartzCore` | `0x18dae8000` | `CA::CG` / `CA::OGL` / Metal glyph compositing & gamma LUTs |
| `AppKit` / `UIFoundation` / `CoreUI` / `SwiftUI` | macOS system frameworks | *(in `dyld_shared_cache_arm64e_x1`)* | Audited for polarity/smoothing linkage (RE-6) and `WDTH`/`HGHT`/`YAXS` references (RE-10) |
| `libhvf.dylib` | `/usr/lib/libhvf.dylib` | *(see `hvgl2ot`)* | Detailed HVF/`hvgl` reverse engineering lives in [tools/hvgl2ot/docs/re-findings.md](../../tools/hvgl2ot/docs/re-findings.md) |

---

## RE-1: Layer 2 Outline Dilation & Font Smoothing (`CoreGraphics`)

### 1. Preference Resolution & macOS 27 Defaults

| Symbol | Address | Behavior & Verified Values |
| :--- | :--- | :--- |
| `_CGFontRenderingGetFontSmoothingDisabled` | `0x181edc934` | Unconditionally returns `1` |
| `_CGFontDefaultAllowsFontSmoothing` | `0x181eb646c` | Triggers `_get_font_rendering_defaults` via `dispatch_once_f`, returns `(_allows_font_smoothing & 1) == 0` |
| `_CGFontDefaultGetSmoothingStyle` | `0x181eb6e74` | Returns `_default_smoothing_style` |
| `_allows_font_smoothing` (global) | `0x1eb30fb20` | Static initial value `0` (so `AllowsFontSmoothing` defaults to `true`) |
| `_default_smoothing_style` (global) | `0x1eb30c2c4` | Static initial value `0x30` (`48` = Medium / `AppleFontSmoothing = 2`) |
| `_default_antialiasing_style` (global) | `0x1eb30fb24` | Static initial value `0` (pure undilated AA when font smoothing bit `0x02` is off) |
| `_should_enable_lcd_styles` (global) | `0x1eb30c63d` | Static initial value `1`; overridable by `CGRIPShouldEnableLCDStyles` in `_get_defaults` (`0x181edd0f0`) |
| `_get_font_rendering_defaults` | `0x181eb64c8` | Reads `CGFontAntialiasingStyle`, `CGFontSmoothingStyle`, and `AppleFontSmoothing` defaults |

#### Preference Mapping in `_get_font_rendering_defaults` (`0x181eb64c8`)
1. **`CGFontAntialiasingStyle`** (domain property -> `_default_antialiasing_style`):
   - `0` -> `0x000`
   - `1` or `128` -> `0x080`
   - `2` or `256` -> `0x100`
   - `3` or `384` -> `0x180`
   - `5` or `1024` -> `0x400`
   - `1152` -> `0x480`
2. **`CGFontSmoothingStyle`** (domain property -> `_default_smoothing_style` + `_allows_font_smoothing = 0`):
   - `0` -> disables smoothing (`_allows_font_smoothing = 1`)
   - `1` or `16` -> `0x10`
   - `2` or `32` -> `0x20`
   - `3` or `48` -> `0x30`
   - `4` or `64` -> `0x40`
   - `5` or `112` -> `0x70`
3. **Fallback `AppleFontSmoothing`** (user defaults, when `CGFontSmoothingStyle` is unset):
   - Unset -> falls through to case `2`: `0x30` (Medium, `_allows_font_smoothing = 0`)
   - `1` -> `0x20` (Light)
   - `2` -> `0x30` (Medium)
   - `3` -> `0x40` (Strong)
   - `0` or other -> disables smoothing (`_allows_font_smoothing = 1`)

#### Context & Backing-Scale Propagation (`_ripc_DrawGlyphs`, `0x181edca98`)
- `_ripc_DrawGlyphs` multiplies the text matrix by `fontSize` and the surface backing-scale factor (`*(rip_ctx + 40)`, e.g. `2.0` on Retina) before calling `draw_glyph_bitmaps` (`0x181edd194`). Thus **all downstream dilation and quantization operate in physical raster pixels (`px`)**.
- `_CGGStateGetFontRenderingStyle` (`0x181edbb60`) & `_CGFontRenderingStyleStandardize` (`0x181edd83c`) assemble the rendering style bitfield.
- `_ripc_DrawGlyphs` clears bit 1 (`0x02`, font smoothing) when:
  - the destination layer disables font smoothing (`(*(layer + 48) + 29) & 1 == 0`),
  - the surface has alpha (`v96.hi != 0`) and `_should_enable_lcd_styles == 0`, or
  - blend mode `>= 768`.

---

### 2. Exact Outline Dilation Formula & Coefficient Tables

  - **Symbols**:
  - `_CGFontGetDilationParameters` (`0x181ee0c14`) -> `_CGFontGetDefaultDilationParameters` (`0x182124948`)
- **Constant pool**: `0x1825cfd78` .. `0x1825cfdd0` (IEEE 754 doubles widened from single-precision literals)

Given the backing-scaled glyph transform matrix `[a, b, c, d, tx, ty]`:
$$\text{scale} = \sqrt{|a \cdot d + b \cdot c|}$$
For upright unskewed text at physical pixel size $\text{ppem}$, $\text{scale} = \text{ppem}$.
*(Note: macOS computes `sqrt(fabs(a*d + b*c))` in `_CGFontGetDefaultDilationParameters` `0x182124948`, which matches upright, sheared, and 90°/180°/270° rotated/scaled text, though it drops to `0` at 45° rotation; our Linux port uses the rotation-invariant Jacobian determinant $\sqrt{|xx \cdot yy - xy \cdot yx|}$ from `FT_Set_Transform`.)*

Per-side **half-dilation** $(dx, dy)$ in physical pixels is independently clamped to $\text{cap} = (double)0.3\text{f} = 0.30000001192092896$ (`0x1825cfd78`):
$$dx = \min(c_x \cdot \text{scale},\ 0.3)$$
$$dy = \min(c_y \cdot \text{scale},\ 0.3)$$

#### Table A — Font Smoothing Active (`(style & 0x02) != 0`, selector `(style >> 4) & 7`)

| Selector | Style Mask | Preset / `AppleFontSmoothing` | $c_x$ (horizontal half-dilation) | $c_y$ (vertical half-dilation) | Const Pool Addr |
| :---: | :---: | :--- | :--- | :--- | :--- |
| `1` | `0x10` | None | `0.0` | `0.0` | — |
| `2` | `0x20` | Light (`AppleFontSmoothing = 1`) | `0.007986f` (`0.007985999807715416`) | `0.010043f` (`0.010042999871075153`) | `0x1825cfdb8`, `0x1825cfdb0` |
| `3` | `0x30` | Medium (`AppleFontSmoothing = 2`, **default**) | `0.012100f` (`0.01209999993443489`) | `0.015125f` (`0.015124999918043613`) | `0x1825cfda8`, `0x1825cfda0` |
| `4` | `0x40` | Strong (`AppleFontSmoothing = 3`) | `0.016940f` (`0.016939999535679817`) | `0.020570f` (`0.020570000633597374`) | `0x1825cfd98`, `0x1825cfd90` |
| `5` | `0x50` | Subtle / Thin preset | `0.001250f` (`0.0012499999720603228`) | `0.001800f` (`0.0017999999690800905`) | `0x1825cfdc8`, `0x1825cfdc0` |
| `6` | `0x60` | Asymmetric X-heavy preset | `0.105000f` (`0.10499999672174454`) | `0.013125f` (`0.013124999590218067`) | `0x1825cfd88`, `0x1825cfd80` |
| `7` | `0x70` | Custom (`(dx_in, dy_in)`) | `dx_in * 0.3f` | `dy_in * 0.3f` | `0x1825cfd78` |

#### Table B — Grayscale AA Dilation (`(style & 0x02) == 0`, selector `((style & 0xD80) - 0x80) >> 7`)

| `style & 0xD80` | Selector | `CGFontAntialiasingStyle` | $c_x$ | $c_y$ |
| :---: | :---: | :--- | :--- | :--- |
| `0x000` | — | `0` (**default**, bypassed before call) | `0.0` | `0.0` |
| `0x080` | `0` | `1` / `128` (Light) | `0.007986f` | `0.010043f` |
| `0x100` | `1` | `2` / `256` (Medium) | `0.010043f` | `0.012584f` (`0x1825cfdd0`) |
| `0x180` | `2` | `3` / `384` (Strong) | `0.012100f` | `0.015125f` |
| `0x400`/`0x480` | `>6` | `5` / `1024` / `1152` (Custom) | `dx_in * 0.3f` | `dy_in * 0.3f` |

> **Key observation ($c_y > c_x$)**: macOS 27 retains the exact linear-plus-cap dilation architecture and coefficients (`c_y ≈ 1.25 * c_x`) rather than decaying at large sizes.

#### Numerical Stroke Thickening at 189.4 PPI HiDPI
Because CoreGraphics shifts opposing edges by $\pm dx$ and $\pm dy$, **total stroke thickening** is $2 \cdot dx$ horizontally and $2 \cdot dy$ vertically (cap = **$0.60\text{ px}$** total = $38.4$ units in FreeType 26.6 fixed point):

| Physical Size (`px`) | Light (`1`): $2dx \times 2dy$ (`px`) | Medium (`2`, Default): $2dx \times 2dy$ (`px`) | Strong (`3`): $2dx \times 2dy$ (`px`) | Grayscale Med (`0x100`): $2dx \times 2dy$ (`px`) |
| :---: | :---: | :---: | :---: | :---: |
| `14 px` | `0.224 × 0.281` | `0.339 × 0.424` | `0.474 × 0.576` | `0.281 × 0.352` |
| `20 px` | `0.319 × 0.402` | `0.484 × 0.600` | `0.600 × 0.600` | `0.402 × 0.503` |
| `24 px` | `0.383 × 0.482` | `0.581 × 0.600` | `0.600 × 0.600` | `0.482 × 0.600` |
| `26 px` | `0.415 × 0.522` | `0.600 × 0.600` | `0.600 × 0.600` | `0.522 × 0.600` |
| `30 px` | `0.479 × 0.600` | `0.600 × 0.600` | `0.600 × 0.600` | `0.600 × 0.600` |
| `34 px` | `0.543 × 0.600` | `0.600 × 0.600` | `0.600 × 0.600` | `0.600 × 0.600` |

---

### 3. Vector Outline Space Dilation & Invariants

- **Symbols**:
  - `_CGGlyphBuilderLockBitmaps` (`0x181edde24`)
  - `CGGlyphBitmapsInfillWithPathAndDilation_8` (`0x182252f54`) -> `CGGlyphBitmapCreateWithPathAndDilation_8` (`0x182253574`)
  - `_path_iterator_orientation_create` (`0x181ee1a8c`), `_path_orientation_iterate` (`0x181ee1d54`), `_path_orientation_end` (`0x181ee227c`)
  - `_path_iterator_dilator_create` (`0x181ee19dc`), `_path_dilator_iterate` (`0x181ee2580`), `_addCube` (`0x181ee26c8`), `_addCubeMonotonicX` (`0x181ee2af0`), `_addCubeMonotonic` (`0x181ee2f18`), `_addLine` (`0x181ee3db4`), `_addClosepath` (`0x181ee3f24`), `_path_dilator_end` (`0x181ee3f8c`)
- **Execution domain**: Strictly **vector outline space (`CGPath`)** prior to scan conversion—never post-rasterization bitmap dilation.
- **Outline geometry rules** (verified via IDA decompilation):
  1. **Orientation normalization** (`_path_orientation_iterate`, `_path_orientation_end`): Accumulates total signed area over all contours via `(x1 - x0) * (y0 + y1) * 0.5` (and exact Green's theorem integral `orientation_cubic_segment` for cubics / elevated quadratics). If total signed `area > 0.0` (clockwise outer contour in TrueType convention), the entire path is reversed so outer contours are CCW (`area <= 0.0`).
  2. **Extrema splitting** (`_path_dilator_iterate` -> `_addCubeMonotonicX` -> `_addCubeMonotonic`): Quadratic Béziers (case 2) are elevated to cubics, and every cubic is split at X- and Y-derivative roots (solving the quadratic derivative using numerically stable Citardauq form with root margin `1e-10`) into X- and Y-monotonic segments.
  3. **Quadrant-shifted dilation & bevel joins** (`_addCubeMonotonic`, `_addLine`, `_addClosepath`): On a CCW-normalized outline, each monotonic segment $(x_0, y_0) \to (x_1, y_1)$ receives constant quadrant translation:
     - $s_x = (y_1 > y_0)\ ?\ +dx : (y_1 < y_0)\ ?\ -dx : 0$
     - $s_y = (x_1 > x_0)\ ?\ -dy : (x_1 < x_0)\ ?\ +dy : 0$
     - Final shift: $(s_x + 0.0,\ s_y + dy)$ — horizontally centered ($\pm dx$, $0$ X-shift bias) and vertically baseline-anchored (bottom edge anchored at $0$, top shifted by $+2\,dy$).
     - Adjacent shifted segments are connected with straight `line_to` bevels, eliminating acute-angle miter spikes.
- **Mapping to FreeType**:
  - `libft_macsmooth.so` implements the monotonic quadratic/cubic extrema-splitting dilator directly on `FT_Outline` (`MACSMOOTH_DILATOR=cg`, default), avoiding `FT_Outline_EmboldenXY`'s miter spikes (while retaining `MACSMOOTH_DILATOR=ft` for fallback/comparison). Adjacent shifted segments resolve through exact intersection points with a bevel fallback for sharp/parallel corners, which keeps inner counters self-intersection-free.
- **Script, Format & Color Exclusions**:
  - `_CGFontGetDefaultDilationParameters` has **no** CJK vs Latin branch and **no** TrueType (`glyf`) vs CFF (`CFF `) branch—all vector outline glyphs use the same formula.
  - Color / bitmap glyphs (e.g. `Apple Color Emoji`, `sbix`, `CBDT`) bypass path dilation because `_CGGlyphBuilderLockBitmaps` checks the font's bitmap provider (`_create_glyph_bitmap` at `0x181edf368` -> `FPFontCopyGlyphBitmap` at `0x1939f56c0`) and only enters path generation/dilation when no bitmap exists.
- **Advance Width Invariant**:
  - Verified in `_CGFontGetGlyphAdvances` (`0x181f41bf8`) and `TFont::GetAdvancesForGlyphsWithStyleFromCG` (`0x18e08060c`): glyph advances come exclusively from font metrics (`FPFontGetGlyphIdealAdvanceWidths` or `GetGlyphAdvancesForStyle`) and are **never modified by dilation** for either monospace or proportional fonts. Dilation expands only the glyph bitmap bounds.
  - Therefore `libft_macsmooth.so` **must leave `slot->metrics.horiAdvance`, `slot->advance.x`, and `slot->linearHoriAdvance` untouched** (with an explicit `FT_IS_FIXED_WIDTH(face)` guard as an extra safety invariant).

---

## RE-2: Layer 2 Rasterizer & Layer 3 Gamma / Contrast LUT Reference (`CoreGraphics`)

### 1. Layer 2 Rasterization Paths (`_CGGlyphBuilderLockBitmaps`, `0x181edde24`)

`_CGGlyphBuilderLockBitmaps` selects between two rasterizers based on `(style & 0x982) != 0`:

1. **8-bit Analytic Grayscale Path (`(style & 0x982) == 0`)**:
   - Dispatches to `CGGlyphBitmapsInfillWithPathAndDilation_8` (`0x182252f54`) -> `CGGlyphBitmapCreateWithPathAndDilation_8` (`0x182253574`).
   - Uses `_aa_state_t` analytic scanline coverage with 12-bit subpixel precision ($4096$ sub-units per pixel).
   - Optional coverage contrast shaping via `_CGFontGetAntialiasingModeParameters` (`0x182124b38`, returns `0.0`, `0.7`, or `0.9` depending on `(style >> 14) & 7`) when `(style & 0x1C000) != 0`.
2. **16-bit Smoothed Path (`(style & 0x982) != 0`, i.e., whenever font smoothing bit `0x02` is set)**:
   - `_CGSScanconverterGetBoundingBox` (`0x181f5f4e4`) pads horizontal bounds by $\pm 1\text{ px}$ (`x_min = floor(min_x) - 1`, `width = ceil(max_x) - floor(min_x) + 2`).
   - `_delta_create` (`0x181f5f554`) rasterizes vertical coverage deltas on a **4x horizontally oversampled** `int16` grid (`ceil(x * 4.0)`, stride `(8 * width + 34) & ~15`, left pad `+7` `int16`s = `+14` bytes), integrating vertical filter `_vKernel` (`0x1823f0f60`).
   - **Grayscale (`_create_gray_bitmap`, `0x1821df8c0`)**: Steps output pixel column `X9` by `4` subpixels (`X9 << 3` bytes) and convolves 19 taps of symmetric `int16` kernel `_mKernel` (`0x1823f2744`):
     `[0, 0, 2, -9, -31, -32, 26, 137, 258, 319, 258, 137, 26, -32, -31, -9, 2, 0, 0]` (sum = `1021`, center tap `9` aligned to pixel center `x_min + X9 + 0.5`), normalizes by `(acc + 7168) >> 14` (`7168 / 16384 = 0.4375`), clamps to `[0, 255]`, packs into RGB555, and trims empty border rows/columns via `CGGlyphGetTrimRegion`.
   - **Subpixel RGB (`_create_rgb_bitmap`, `0x181f5f124`)**: Applies separate R/G/B phase kernels (`CGSScanConvolveAndIntegrateRGB`, overridable via `CGFontUseMonochromeKernel` in `0x181f5fc6c`).
3. **Subpixel Phase Quantization (`_CGFontGetQuantizationLevelWithStyle`, `0x181edd5ec`)**:
   - Reads `_QX = 5` (`0x1eb30cad0`) / `_QY = 5` (`0x1eb30cad4`), uses the 19-entry `_scale_level` table (`0x1825b67bc`) for integer axis-aligned isotropic sizes `6..24`, and falls back to `ceil(1 / (|a| * 0.03))` / `ceil(1 / (|d| * 0.12))` or CTM inversion (`CGAffineTransformInvert`) otherwise; see RE-7 §1 for the full table and formulas.

### 2. Layer 3 Alpha Compositing & Gamma LUT Reference (**Do NOT Port to FreeType**)

| Symbol | Address | Purpose & Verified Constants |
| :--- | :--- | :--- |
| `_CGFontDefaultGetSmoothingContrast` | `0x181eb6ec8` | Returns hardcoded **`2.0`** |
| `___text_state_create_root_block_invoke` | `0x181eb6d48` | Initializes default `FontSmoothingContrast` in `GState` to **`2.0`** (`0x4000000000000000`) |
| `_gamma_table_create` | `0x181f743b8` | Builds 1025-entry 10-bit fixed-point forward LUT ($x^{\gamma}$) and inverse LUT ($x^{1/\gamma}$) for `gamma = a1` (`2.0` by default) |
| `_argb32_mark_constdeep` | `0x181fa3b9c` | Composites 16-bit smoothed glyph masks (`RGB555` / `Gray555`) using `_gamma_table_create(contrast)` when `contrast != 2.0` or when fast-path LUT is absent |
| `_argb32_mark_constmask` | `0x181f1f820` | Composites standard 8-bit masks via Porter-Duff operations without `_gamma_table_create` |

- **Compositing math in `_argb32_mark_constdeep` (`0x181fa3b9c`)**:
  For each RGB channel with foreground color $C_{\text{fg}}$, background color $C_{\text{bg}}$, and glyph coverage $\alpha$:
  $$C_{\text{out}} = \left( C_{\text{bg}}^{\gamma} + \alpha \cdot \left( C_{\text{fg}}^{\gamma} - C_{\text{bg}}^{\gamma} \right) \right)^{1/\gamma}, \qquad \gamma = \text{FontSmoothingContrast} = 2.0$$
  (Note: `gamma = 2.0` darkens light-on-dark stems subtly and prevents dark-on-light stems from looking washed out—an effect of physical-light-like blending, **not** FreeType bitmap distortion.)
- **Linux App-Level Compositor Tuning (Reference)**:
  - **Ghostty**: `alpha-blending = linear-corrected`
  - **Kitty**: `text_composition_strategy = platform` (or `2.0 0`)
  - **Firefox (`WebRender`)**: configure `gfx.font_rendering.freetype.gamma = 2000` and `gfx.font_rendering.freetype.enhanced_contrast = 0` on Linux (see RE-5, RE-9, and [configs/layer3/README.md](../../configs/layer3/README.md)) rather than altering FreeType coverage bitmaps.

---

## RE-3: Layer 1 `opsz` Optical Size Binding (`CoreText` & `libFontParser.dylib`)

| Symbol | Address | Role |
| :--- | :--- | :--- |
| `TFont::FinishConstruction` | `0x18e07c538` | Resolves `opsz` target value and builds variation dictionary |
| `TBaseFont::CopyOpticalSizeAxis` | `0x18dfedc28` | Finds axis dictionary matching `NSCTVariationAxisIdentifier` (`opsz` / `0x6F70737A`) |
| `TBaseFont::OpticalSizeValue` | `0x18e0f3124` | Reads active `opsz` value or falls back to `NSCTVariationAxisDefaultValue` |
| `TTenuousComponentFont::InitWithOpticalSize` | `0x18e0fd184` | Clamps optical size to `[min, max]` and updates variation dictionary |
| `TCGFontCache::CopyFontWithOpticalSizeVariation` | `0x18e10caf0` | Caches `CGFont` keyed by `(NSURL, opticalSize)` |
| `FPFontHasNamedInstanceWithOpticalSize` | `0x193a277dc` | Checks if font already exposes named instances encoding optical size |

### Verified `opsz` Rules (`TFont::FinishConstruction`, `0x18e07c538`)
1. **Logical Point Size Only**: Automatic `opsz` reads the **logical point size (`pt`)** stored at `*(double *)(TFont + 24)`, **never** the backing-scaled physical pixel size.
2. **Precedence Order**:
   1. Explicit `NSCTFontOpticalSizeAttribute` numeric value (`> 0.0`).
   2. String `"auto"` -> forces `*(double *)(TFont + 24)` (`logical_pt`).
   3. String `"none"` -> forces `NSCTVariationAxisDefaultValue` (disables auto `opsz`).
   4. Explicit `'opsz'` key in `NSCTFontVariationAttribute` (preserved unless `"auto"` was specified or `vabdd_f64` indicates difference / derived optical size rules apply).
   5. Non-UI font with `FPFontHasNamedInstanceWithOpticalSize() == true` -> preserves named instance without overriding `'opsz'`.
   6. Default automatic binding -> sets `'opsz'` = `logical_pt`.
3. **Transfer Curve & Default Optimization**:
   - **1:1 direct clamp** (no nonlinear curve): `opsz = clamp(logical_pt, NSCTVariationAxisMinimumValue, NSCTVariationAxisMaximumValue)`.
   - In `TTenuousComponentFont::InitWithOpticalSize` (`0x18e0fd184`), if the clamped value equals `NSCTVariationAxisDefaultValue` (or is `0.0`), CoreText removes the explicit `'opsz'` key from the variation dictionary rather than redundantly passing default coordinates.

---

## RE-4: Layer 1 AAT `trak` Tracking (`CoreText`)

| Symbol | Address | Role |
| :--- | :--- | :--- |
| `TAATTrakTable::UnscaledTrackAmountForSize` | `0x18dff7190` | Parses AAT `trak` v1.0 (`horizData` / `vertData`) and bilinearly interpolates track amount |
| `TBaseFont::GetUnscaledTrackAmount` | `0x18dff6ff8` | Reads `NSCTFontTrackAttribute` (default `0.0`) and invokes `UnscaledTrackAmountForSize` |
| `TFont::GetUnscaledTrackAmount` | `0x18dff6cdc` | Resolves effective optical size (`*(TFont + 32)`, fallback `*(TFont + 24)` logical `pt`), calls `TBaseFont` |
| `TFont::GetTrackingFloor` | `0x18e010850` | Computes minimum tracking floor delta scaled by `GetScaleFactor()` |
| `TFont::GetAdvancesForGlyphs` | `0x18e080274` | Applies unscaled track amount before matrix scaling & rounding |
| `TFont::GetAdvancesForGlyphsWithStyleFromCG` | `0x18e08060c` | Fast-path ideal advances + `a9` (`trackAmount`) before `round()` |
| `TSimpleTracking::TrackRun` | `0x18e00ea1c` | Adds `trackAmount` to glyph advances (clamped `>= 0.0`), skipping `0xFFFF` / non-advancing glyphs |

### Verified `trak` Algorithm (`0x18dff7190`, `0x18dff6cdc`, `0x18e08060c`)
1. **Input size**: Uses effective logical optical size (`*(double *)(TFont + 32)`, or logical `pt` at `*(double *)(TFont + 24)` if `opsz` is unset and font flags allow) — again **logical `pt`, never physical `px`**.
2. **`trak` table interpolation (`TAATTrakTable::UnscaledTrackAmountForSize`)**:
   - Validates `version == 0x00010000` (`*(_WORD *)data == 256` little-endian for `0x0001` BE).
   - Selects `horizData` (`offset +6`) or `vertData` (`offset +8`).
   - Clamps `pt` to `[sizeTable[0], sizeTable[nSizes - 1]]` (`Fixed` 16.16 big-endian) and finds bracketing entries.
   - Clamps track index parameter (`0.0` by default) across `trackTable` (`Fixed` 16.16) and interpolates per-size `int16` FUnit values via `std::lerp` across size and track.
   - `TFont::GetUnscaledTrackAmount` truncates the returned FUnit value to `int`.
3. **Advance application**:
   - For every non-zero glyph advance: `advance_px = scale * (ideal_advance_funit + track_funit)` (where `scale = pt * backing_scale / UPEM`), optionally rounded if pixel-aligned rounding flag `a10` is set.

### HarfBuzz 15 Parity Assessment
- HarfBuzz 15 (`libharfbuzz.so.0`) natively implements AAT `trak` in `OT::AAT::trak::apply` using the same `sizeTable` linear interpolation keyed on `hb_font_get_ptem(font)` (logical point size).
- Minor behavioral detail: HarfBuzz splits half of the per-glyph tracking into `x_offset` and full tracking into `x_advance` to center tracking within each glyph cell, whereas CoreText adds full tracking to `x_advance` directly; visually on UI runs (such as `SFNS.ttf` / `NewYork.ttf`), the inter-glyph spacing and line width are identical once `hb_font_set_ptem(font, logical_pt)` is populated.
- **Conclusion**: No custom `trak` table parser is required in Linux; ensure `hb_font_set_ptem(font, logical_pt)` is called with **logical `pt`** (not physical `px`) wherever a toolkit leaves `ptem == 0`.

---

## RE-5: Layer 1 `'GRAD'` Optical Grade & Linux Toolkit Verification

### 1. `'GRAD'` Optical Grade Axis (`CoreText` & `libFontParser.dylib`)
- **`CoreText`**: `TBaseFont::CreateVariantWithSymbolicTraits` (`0x18e027308`, referencing `'GRAD'` `CFNumber` key at `0x1e2dd6060` alongside `'wght'` and `'opsz'`) normalizes `'GRAD'` to `[0.0, 1.0]` via `(val - min) / (max - min)` (`0x18e027ae0`) so heterogeneous font `'GRAD'` scales compare uniformly.
- **`libFontParser.dylib`**: `0x193ac48f0` (string `"GRAD"` at `0x193bb619e`) registers `'GRAD'` as a standard variation axis tag.
- **Verified macOS 27 local font `'GRAD'` ranges**:
  - `SFNS.ttf`, `SFNSRounded.ttf`, `SFCompact.ttf`, `ADTNumeric.ttc`: `[400.0 .. 400.0 .. 1000.0]` (`def = min = 400.0`).
  - `NewYork.ttf`, `NewYorkItalic.ttf`: `[0.0 .. 0.0 .. 1.0]` (`def = min = 0.0`).
  - Sweeping `'GRAD'` across the full range on `SFNS.ttf` and `NewYork.ttf` increases rendered stroke ink by `+0%` to `+112%..+121%` while keeping glyph `horiAdvance` **100% invariant** (zero reflow).
- **Linux port mapping (`MACSMOOTH_GRADE`, `[-1.0, 1.0]`, default `0.0`)**:
  - Positive values interpolate from `def` toward `max` (`def + grade * (max - def)`).
  - Negative values interpolate from `def` toward `min` (`def + grade * (def - min)`), supporting standard OpenType fonts with negative grade ranges (e.g., `[-200..0..150]`).

### 2. Fedora 45 Toolkit Subpixel Positioning, `hintmetrics=off`, and Synthesized Bold
Verified on `gtk4-4.24.2`, `cairo-1.18.6`, `qt6-qtbase-6.12.1`, `firefox-162.0`, and `fontconfig-2.18.4`:
1. **Subpixel horizontal positioning & `hintmetrics=off`**:
   - Neither `libfontconfig.so.1` nor `libcairo.so.2` defines a Fontconfig `hintmetrics` pattern key.
   - **GTK4 / Cairo / Pango**: Controlled by `gtk-hint-font-metrics` (`0` by default since GTK 4.6), which sets `CAIRO_HINT_METRICS_OFF` (`1`) and `pango_context_set_round_glyph_positions(ctx, FALSE)`. Empirical measurement of `"iiiiiiiiii mmmmmmmmmm"` in `System Font 11`: `169.7871 px` (fractional, `hint_metrics=OFF, round=0`) vs `174.0000 px` (integer-snapped).
   - **Qt6**: `QFontEngineFT` automatically uses fractional subpixel horizontal positioning when Fontconfig resolves `hinting=false` + `hintstyle=hintnone` (`QFont::PreferNoHinting`).
   - **Firefox 162**: `libxul.so` exposes `gfx.font_rendering.freetype.gamma` and `gfx.font_rendering.freetype.enhanced_contrast` (Linux FreeType Layer 3 controls rather than Windows ClearType prefs).
   - **Fontconfig caution**: User `10-rendering-hidpi.conf` must resolve `hinting=false` and `hintstyle=hintnone` (not `hintslight`), otherwise Qt6 falls back to hinted metrics and `MACSMOOTH_ONLY_HINTNONE=1` is bypassed.
2. **Synthesized bold (`FT_GlyphSlot_Embolden`)**:
   - `libcairo.so.2`, `libQt6Gui.so.6`, and `libxul.so` all dynamically import `FT_GlyphSlot_Embolden` (which forwards to `FT_GlyphSlot_AdjustWeight(slot, 0x0AAA, 0x0AAA)` = `~1/24 EM`).
   - Hooking `FT_GlyphSlot_Embolden` (`MACSMOOTH_NO_SYNTH_BOLD=auto|1|0`, default `auto`) suppresses synthetic smearing on variable `'wght'` fonts and `FT_STYLE_FLAG_BOLD` faces across all three toolkits while keeping fallback embolden working for static regular-only fonts.

---

*(Implementation details derived from RE-1–RE-10 live in [Layer 1 design](design/layer1-typography.md), [Layer 2 design](design/layer2-smoothing.md), and [Layer 3 design](design/layer3-compositing.md).)*

---

## RE-6: CoreGraphics `_vKernel` & `AppKit` / `UIFoundation` / `CoreUI` Polarity Linkage

### 1. CoreGraphics `_vKernel` (`0x1823f0f60 .. 0x1823f1260`) & `_delta_create` (`0x181f5f554`)

- **Table geometry**: `0x300` bytes = `64 × 6` signed `int16_t` array (`12` bytes per phase row, stopping at zero-sentinel row 64 at `0x1823f1260`).
- **Normalization & symmetry**:
  - Every row `0..63` sums to exactly **`4080`** (`255 × 16`).
  - Exact **`64/64` mirror symmetry**: `row[i]`'s 5 active taps (`cols[1..5]` for `i <= 32`, `cols[0..4]` for `i >= 33`) are the exact reverse of `row[(1 - i) % 64]`, with symmetry center at fractional vertical phase `(i - 0.5) / 64` px.
- **Selected `_vKernel` rows (`int16_t[6]`, sum = `4080`)**:
  - `row[ 0]`: `{ 0,   -1,   45, 3958,   82,  -4 }`
  - `row[ 1]`: `{ 0,   -4,   82, 3958,   45,  -1 }`
  - `row[16]`: `{ 0,  -79,  903, 3506, -257,   7 }`
  - `row[32]`: `{ 0, -218, 2218, 2306, -226,   0 }`
  - `row[33]`: `{ 0, -226, 2306, 2218, -218,   0 }`
  - `row[63]`: `{ 1,   11, 3953,  121,   -6,   0 }`
- **Indexing inside `_delta_create` (`0x181f5f554`)**:
  - Scans quadratic outline crossings at 4x horizontal subpixels (`x * 4`), mapping Y coordinates `y_fp = round(y * 65536)`, `y_int = (y_fp + 32768) >> 16`, `y0 = y_int - 2`, `w4 = ((y_fp - (y0 << 16)) + 512) >> 10` (`w4` in `[96, 160]`).
  - Phase row `phase = w4 & 63`, starting column `start_col = (w4 + 192) >> 6` (`4` or `5`), depositing signed 5-tap vertical deltas across output rows `y0 .. y0 + 4` prior to vertical prefix-sum integration and horizontal 19-tap `_mKernel` convolution.
- **Comparison vs FreeType `ftgrays` box integration**:
  - Continuous equivalent kernel $k_v(t)$ spans $t \in [-2.5, +2.5]\text{ px}$ with peak $+0.9701$ ($t = 0$), zero crossings at $\pm 1.02\text{ px}$, and sharpening negative undershoots peaking at $-0.0672$ ($\pm 1.36\text{ px}$).
  - Pixel-aligned 1-px horizontal stem `[0.00, 1.00]`: FreeType `ftgrays` = `[0.000, 1.000, 0.000]` (ink `1.000`) vs `_vKernel` = `[0.020, 0.970, 0.011]` (clamped ink `1.001`).
  - Half-pixel straddling 1-px stem `[0.50, 1.50]`: FreeType `ftgrays` = `[0.000, 0.500, 0.500, 0.000]` (ink `1.000`) vs `_vKernel` = `[-0.055->0, 0.565, 0.544, -0.053->0]` (clamped ink `1.109`, **`+10.9%` contrast/ink boost** on thin unhinted horizontal bars).
- **Exact 16-tap 4x vertical impulse kernel** ($w_m = \text{step}_{CG}(0.25m) - \text{step}_{CG}(0.25(m+1))$ for $m = -6..+9$, sum = `1024`, `0.00000` error vs `_vKernel` at all 1/4-px vertical phases):
  ```c
  /* m = -6 .. +9 covering [-1.50, +2.50) px relative to output row r covering [r, r+1) */
  { 2, -2, -20, -35, -10, 75, 196, 295, 299, 203, 82, -6, -35, -21, -3, 2 }
  ```

### 2. `AppKit` / `UIFoundation` / `CoreUI` / `CoreText` Polarity & Contrast Linkage

| Image | Symbol / Address | Verified Behavior |
| :--- | :--- | :--- |
| `AppKit` | `[NSCell fontDilationStyle]` (`0x186a3b07c`) | Reads `[self interiorBackgroundStyle]` and indexes `0x187c4b948` (`{1, 0, 1, 1}` for `bg = 1..4`): `NSBackgroundStyleNormal (0)` $\to$ `0` (default Medium `0x30`); `NSBackgroundStyleEmphasized (1)` / `Lowered (3)` / `4` $\to$ `1` |
| `AppKit` | `0x1869f4970` & table `0x187c4a060` | Maps `fontDilationStyle` `1..3` (`{0x10, 0x50, 0x20}`) into `CGContextSetFontSmoothingStyle`: `1 -> 0x10` (None `0.0, 0.0`), `2 -> 0x50` (Subtle `0.001250, 0.001800`), `3 -> 0x20` (Light `0.007986, 0.010043`), `0/default -> 0x30` (Medium `0.012100, 0.015125`) |
| `AppKit` | `0x1873809f4`, `0x187380c0c` | Calls `CGContextSetShouldSmoothFonts(ctx, false)` when `backgroundStyle == 1` (`Emphasized` / accented dark selection) |
| `AppKit` | `[NSAppearance _disallowsFontSmoothing]` (`0x1874fd044`) | Tail-calls `_isFunctionRowAppearance` (Touch Bar only), not global `NSAppearanceNameDarkAqua` |
| `UIFoundation` | `0x18a3d6c2c..0x18a3d6d14` | Checks `NSFontMaximumFontSmoothingScalingFactor` (`0x1eb6375c0`, default `0.0`): when `backing_scale > threshold`, converts Table A (`0x10/0x50/0x20/0x30`) to Table B grayscale AA (`0x000/0x080/0x100/0x180`) via `CGContextSetFontRenderingStyle` (`0x181edc000`) with smoothing bit `0x02` cleared |
| `CoreUI` | `0x18efc02c8`, `0x18f010938` | Under `CUIUseSimplifiedTextAntialiasing` (`0x1e2f3bf90`), disables smoothing (`CGContextSetShouldSmoothFonts(ctx, false)`), sets `CGContextSetFontAntialiasingStyle(ctx, 0x100)` (Table B Medium `0.010043, 0.012584`), and sets `CGContextSetFontSmoothingBackgroundColor(gray=0.9, alpha=1.0)` |
| `CoreText` / UI frameworks | `CGContextSetFontSmoothingContrast`, `NSCTFontGradeTrait` (`0x1e083d770`) | `AppKit`, `UIFoundation`, `CoreUI`, and `CoreText` have **0 call sites** to `CGContextSetFontSmoothingContrast` (stays at `2.0`); `CoreText` exposes `NSCTFontGradeTrait` and `CTFontLegibilityWeightAttribute` (`0x18e1fbf9b`) without injecting a global hardcoded Dark Mode `'GRAD'` offset |

---

## RE-7: Layer 2 Edge Cases — Quantization Table, Size Cutoff, AA Contrast Shaping & Rotated/Vertical Transforms

### 1. Subpixel Quantization Table (`_CGFontGetQuantizationLevelWithStyle`, `0x181edd5ec`)
- **Globals & defaults** (`_defaults_setup.23893`, `0x1823e9e68`): `_QX = 5` (`0x1eb30cad0`, overridable via `CGFontQX`) and `_QY = 5` (`0x1eb30cad4`, overridable via `CGFontQY`).
- **Style bit gates** (`_CGFontRenderingStyleStandardize`, `0x181edd83c`):
  - `(style & 0x04) == 0` $\implies (q_x, q_y) = (1, 1)$
  - `(style & 0x08) == 0` $\implies (q_x, q_y) = (128, 128)$
  - `(style & 0x1000) != 0` $\implies$ returns caller-supplied packed `a3` directly.
- **Integer axis-aligned isotropic lookup table `_scale_level` (`0x1825b67bc`, 19 entries of `uint32_t[2]` for sizes `6..24 px`)** when `b == 0.0 && c == 0.0 && (a == d || a == -d)` and `a == (int)a`:

| Size (`px`) | $q_x$ | $q_y$ |
| :---: | :---: | :---: |
| `6..8` | `5` | `2` |
| `9..11` | `4` | `1` |
| `12..16` | `3` | `1` |
| `17..24` | `2` | `1` |

- **General axis-aligned (`b == 0.0 && c == 0.0`, outside `6..24`, non-integer, or anisotropic)**:
  - `qx = clamp(round(1.0 / (|a| * 0.03)), 1, QX)` (`0x1825cfee0 = 0.03`), saturating at `5` for `< 6 px` and `1` for `>= 34 px`.
  - `qy = clamp(round(1.0 / (|d| * 0.12)), 1, QY)` (`0x1825d0158 = 0.12`), saturating at `5` for `< 2 px` and `1` for `>= 9 px`.
- **Rotated / sheared CTM (`b != 0.0 || c != 0.0`)**: calls `CGAffineTransformInvert` and selects the smallest `qx in [1..QX]` with $\|(inv.a, inv.b) / q_x\|^2 < 0.0009$ ($0.03^2$) and smallest `qy in [1..QY]` with $\|(inv.c, inv.d) / q_y\|^2 < 0.0144$ ($0.12^2$).
- **Linux port decision**: Subpixel phase quantization only buckets glyph-cache keys in the caller/toolkit; `libft_macsmooth.so` preserves arbitrary fractional `FT_Set_Transform` `delta` offsets across outline dilation and 4x4 FIR.

### 2. Extreme Size Thresholds (`_ripc_DrawGlyphs`, `0x181edca98` & `_delta_create`, `0x181f5f554`)
- **No lower cutoff (`< 6 px`)**: `_CGFontGetDefaultDilationParameters` (`0x182124948`) applies $dx = \min(c_x \cdot \text{scale}, 0.3)$ and $dy = \min(c_y \cdot \text{scale}, 0.3)$ linearly for all $\text{scale} > 0$.
- **Exact upper bitmap-vs-path cutoff (`1024.0 px` L1 CTM span)**:
  - `_ripc_DrawGlyphs` enters `draw_glyph_bitmaps` (dilation + 4x FIR) only when `should_use_glyph_bitmaps != 0` (`CGRIPShouldUseGlyphBitmaps`, default `1` in `_get_defaults` `0x181edd0f0`) **and** both L1 row norms satisfy:
    $$\text{fontSize} \cdot (|a| + |b|) \le 1024.0 \quad \land \quad \text{fontSize} \cdot (|c| + |d|) \le 1024.0$$
  - Above `1024.0 px`, `_ripc_DrawGlyphs` falls through to `RIPRenderPath` (`CGFontCreateGlyphPath` + `RIPRenderPath` + `ripc_Render`), receiving **zero** outline dilation and **zero** FIR filtering.
  - `_delta_create` (`0x181f5f554`) additionally aborts if `width >= 32768`, `height >= 32768`, or `x_min` / `y_min` fall outside `[-32768, 32768]`.
- **Linux port mapping**: `apply_outline_dilation` checks `xp * (|xx| + |yx|) > 1024.0 || yp * (|xy| + |yy|) > 1024.0` (unless `FT_LOAD_IGNORE_TRANSFORM`), bypassing both outline dilation and FIR rendering above `1024.0 px`.

### 3. Antialiasing Contrast Shaping (`_CGFontGetAntialiasingModeParameters`, `0x182124b38`)
- **Parameters by `(style >> 14) & 7`**:
  - `0` (default): `(d0, d1) = (0.0, 0.0)`
  - `1`: `(d0, d1) = (0.7, 0.24)` (`0x1825cfde0`, `0x1825cfdd8`)
  - `2`: `(d0, d1) = (0.7, 0.2)` (`0x1825cfde0`, `0x1825cf950`)
  - `3`: `(d0, d1) = (0.9, 1.0)` (`0x1825cf920`, `1.0`)
- **Exact curve (`CGGlyphBitmapCreateWithPathAndDilation_8` `0x182253574` -> `_CGSIntegrateDeltaScanline` `0x181ee42a0` -> `_apply_alpha_function` `0x18232d518` / `_apply_alpha_function_simd4` `0x18232d554`)**:
  - Packs 4 bytes `{d0, d1 / d0^2, 1 - 2*d1 / d0, d1} * 255` at `_aa_state_t + 240`, computing for normalized coverage $x \in [0, 1]$:
    $$f(0) = 0, \qquad f(x) = x\ (x > d_0), \qquad f(x) = x + d_1 \left(1 - \frac{x}{d_0}\right)^2\ (0 < x \le d_0)$$
- **Scope & Linux decision**: Only invoked on the unsmoothed 8-bit analytic path (`(style & 0x982) == 0`) or `RIPRenderPath` (`> 1024 px`), **never** on the 16-bit Font Smoothing path (`(style & 0x02) != 0`, `_create_gray_bitmap` / `_create_rgb_bitmap`), and defaults to `0` (`off`; `QuartzCore` `-[CALayer _display]` `0x18db0ae4c` / `_CABackingStoreUpdate_` `0x18db0bb04` only forward non-zero layer antialiasing mode overrides). Do **not** distort smoothed coverage alpha in `libft_macsmooth.so`.

### 4. Rotated & Vertical Transforms (`_CGGlyphBuilderLockBitmaps`, `0x181edde24`, `_CGSScanconverterGetBoundingBox`, `0x181f5f4e4`)
- **Orientation-agnostic pipeline**: `_CGGlyphBuilderLockBitmaps` runs path orientation normalization, monotonic dilation, `_delta_create`, vertical `_vKernel` integration, and horizontal 19-tap `_mKernel` convolution identically in device pixel space for rotated, sheared, reflected, and vertical-layout glyphs (only skipping `CGFontAutohinterIteratorCreate` for vertical glyphs when `BYTE3(gid) != 0`).
- **Vertical bounding box padding (`_CGSScanconverterGetBoundingBox`, `0x181f5f4e4`)**: Returns `x_min = floor(min_x) - 1`, `y_min = floor(min_y) - 2`, `width = ceil(max_x) - floor(min_x) + 2`, `height = ceil(max_y) - floor(min_y) + 3`; the extra `-2` bottom row exists solely as scratch space for `_vKernel` row offsets and produces `0` output under `k_vkernel_4x` (`base_h + 2` in `fir_filter.c` is exact).
- **FreeType `FT_LOAD_VERTICAL_LAYOUT` invariance**: FreeType keeps `slot->outline` in horizontal-origin coordinates (`bbox.xMin == horiBearingX`, `bbox.yMax == horiBearingY`) and sets `slot->advance = (0, vertAdvance)`. `libft_macsmooth.so` preserves all 6 horizontal and vertical advance fields (`horiAdvance`, `vertAdvance`, `advance.x`, `advance.y`, `linearHoriAdvance`, `linearVertAdvance`).

---

## RE-8: Layer 1 Extended CoreText Shaping & Layout Parity (Tracking Floor, ankr/kerx, opbd/just, Cross-Script Metrics & Baselines)

> Verified against `CoreText` in `dyld_shared_cache_arm64e_x1` (macOS 27 `26B7131`, `arm64e`), empirical SFNT scans across all 639 system fonts in `data/fonts/manifests/macos-system.sha256`, and Fedora 45 runtime libraries (`HarfBuzz 15.0.0`, `FreeType 2.14.3` / `26.6.20`).

### 1. `TFont::GetTrackingFloor` (`0x18e010850`) & `_CTFontGetTrackingFloor` (`0x18e074484`)
- Calls `TBaseFont::CopyTrakTable` (vtable `+0x1e8` / `488`) for tag `'trak'` (`0x7472616B`). Returns `0.0` when no `'trak'` table is present.
- Otherwise computes `(TAATTrakTable::UnscaledTrackAmountForSize(vertical, size_pt, -DBL_MAX) - TFont::GetUnscaledTrackAmount()) * TFont::GetScaleFactor()`.
- **Sole caller**: `TJustEngine::GenerateMaximaList` (`0x18e0b57c4`), where it supplies the tightening/shrink floor during explicit line justification (`CTLineCreateJustifiedLine*`). Never runs during normal glyph shaping or FreeType loading.

### 2. AAT `ankr` & `kerx` (`CoreText` vs `HarfBuzz 15.0.0`)

| Symbol | Address | Verified Behavior |
| :--- | :--- | :--- |
| `TAATAnkrTable::TAATAnkrTable` | `0x18e138b44` | Loads `'ankr'` (`0x616E6B72`), sets glyph-data offset (`+8`) and `TAATLookupTable` (`+4`) |
| `TAATAnkrTable::GetControlPointCoordinates` | `0x18e138d14` | Standard AAT `ankr` v0 (`uint16_t` offset -> `uint32_t numPoints` + `{int16_t x, int16_t y}`); zero private extensions |
| `TAATKerxEngine::TAATKerxEngine` | `0x18e0110c0` | Accepts `kerx` header versions `v2` (`0x20000`), `v3` (`0x30000`), and `v4` (`0x40000`); for `v3`/`v4` parses trailing `uint32_t[nTables]` glyph coverage bitset offsets (length `min((glyphCount + 7) >> 3, 0x2000)`) |
| `TAATKerxEngine::KernRuns` | `0x18e028f74` | Dispatches subtable formats `0`, `1` (8-entry circular stack + cycle hash table), `2` (2D class matrix), `4` (`ankr` / control-point / explicit-coord attachment, runs even when kerning is disabled), and `6` (simple index array, optional 32-bit offsets via `flags & 1`); fast-skips subtables via `TRunGlue::CoveredByBitmap` |
| `TAATKerxEngine::ProcessKerxIndexArrayWithTupleScalars` | `0x18e053100` | For `v4` subtables with `tupleCount != 0`, sums `round(scalars[k] * delta[k])` across variation tuples |
| `TAATKerxEngine::GetTupleScalars` | `0x18e05306c` | Sets `scalars[0] = 1.0` and queries `FPFontGetVariationScalars` for `tupleCount - 1` scalars |

- **639-font macOS 27 manifest scan**:
  - `kerx`: **18** fonts (`17` v3 + `1` v2 `Helvetica.ttc`, **`0` v4**, **`0` `tupleCount != 0`**, **`0` Format 6**), spanning 68 subtables (`9` format 0, `12` format 1, `13` format 2, `34` format 4).
  - `ankr`: **13** fonts, all standard `version = 0, flags = 0`.
- **HarfBuzz 15.0.0 parity (`hb-shape`)**: Confirmed native `kerx` v3 + `ankr` + `trak` shaping on `ArialHB.ttc` (Hebrew mark attachment `@70,0` remains active even under `--features=-kern`), `Bangla MN.ttc` (`kerx` v3 format 4 + `ankr`), `Tamil MN.ttc` (`kerx` v3 format 2), `Helvetica.ttc` (`kerx` v2 formats 0/2), and `SFNS.ttf` (`trak` `--font-ptem=12` vs `48`). No FreeType or `libft_macsmooth.so` hook is needed.

### 3. Optical Bounds (`opbd`) & Justification (`just`)
- **Optical bounds**: `_CTFontGetOpticalBoundsForGlyphs` (`0x18e07473c`) -> `TFont::GetOpticalBoundsForGlyphs` (`0x18e07fbd0`) checks for `GPOS` (`'lfbd'`/`'rtbd'` features) and otherwise falls back to `TAATOpbdTable` (`opbd` v1). Only **2** macOS 27 fonts include `opbd` (`Apple Chancery.ttf` and `Hoefler Text.ttc`, both v1 format 0). Never modifies normal shaping advances or outlines.
- **Justification**: `_CTLineCreateJustifiedLineWithOptions` (`0x18e00ecac`) -> `TJustEngine::CreateJustifiedLine` (`0x18e00ed1c`) runs iterative gap distribution (`GenerateMaximaList` -> `DistributeGap` -> `TPostcompEngine::DoActions`) only during explicit line justification calls.

### 4. Cross-Script Line Height, Vertical Metrics & Baseline Normalization
- **Vertical font metrics (`TBaseFont::InitFontMetrics` `0x18e0f8b40` -> `TBaseFont::CalculateFontMetrics` `0x18e0f87d4`)**:
  - Reads horizontal metrics from `CGFontGetHMetrics` (`0x181ea271c`, i.e., `hhea` `ascent`/`descent`/`lineGap`, direct `int -> double` for `UPEM == 2048` and Fixed 16.16 quantization for non-2048 UPEM).
  - When `leading == 0.0` and the font lacks `'STAT'`, probes `U+00C0` bbox against `[ascent, -descent]` to flag accent overflow.
  - **FreeType 2.14.3 parity**: `FT_Face` `ascender`/`descender`/`height` on `SFNS.ttf` (`1980/-432/2412`), `NewYork.ttf` (`1950/-494/2444`), `SFArabic.ttf` (`2050/-494/2684`), `Menlo.ttc` (`1901/-483/2384`), `Helvetica.ttc` (`1577/-471/2048`), `Hiragino Sans GB.ttc` (`880/-120/1500`), `Kohinoor.ttc` (`1050/-350/1500`), and `PingFangUI.ttc` (`1060/-340/1400`) match `hhea` 1:1.
- **Language-aware / exuberated line height**:
  - `_CTGetDefaultLanguageAwareLineHeightRatio` (`0x18e0f1214`): returns **`0.33`**.
  - `GetExuberatedGroupForLanguage` (`0x18e0a0858`): classifies **18 scripts** (`0x1e0863e58` / `0x1e0863ee8`) and 3 language tags: Group `1` (`Armn`, `Sinh`), Group `2` (`Arab`, `Mlym`, `Orya`, `Taml`, plus `"vi"`, `"lut"`, `"fla"`), Group `3` (`Beng`, `Deva`, `Gujr`, `Guru`, `Laoo`, `Thai`), Group `4` (`Aran`, `Khmr`, `Knda`, `Mymr`, `Telu`, `Tibt` -> Urdu table `kLanguageAwareOutsetsTableUrdu`).
  - `GetLanguageAwareOutsetIndexForFontName` (`0x18e0f0864`) binary-searches 1,304 PostScript names + 10 `.SF*` priority entries; `_CTFontGetLanguageAwareOutsetsForLanguage` (`0x18e077f20`) scales returned outsets by `size_pt`; `_CTFontGetExuberatedLineHeightForLineHeight` (`0x18e0a3ce0`) scales line height by `((ratio * bottomOutset * 2048 + 432) + (ratio * topOutset * 2048 + 1980)) / 2412.0`. This belongs solely to AppKit/UIKit line-box sizing outside FreeType.
- **Cross-script baselines**:
  - Engine priority: `TOpenTypeBaselineEngine` (`0x18e014f68`, `BASE`), `TAATBslnEngine` (`0x18e01535c`, `GetBaselineInfo` `0x18e1337a4`, `bsln` formats `0..3`; all **28** macOS 27 `bsln` fonts are v1 formats `0`/`1`), `TGenericBaselineEngine` (`0x18e1389b4`).
  - `TBaselineEngineImplementation::AlignBaselinesForRuns` (`0x18e0151f8`) remaps `'hang'`/`'hani'`/`'kana'`/`'jamo'` runs between classes `2`/`5` and `6`/`7`.
  - `TBaselineEngineImplementation::SynthesizeMissingBaselines` (`0x18e133030`) uses `GetTypoAscentDescent` (`0x18e133398`, `OS/2` typo metrics with fallback to horizontal ascent/descent) and fills missing slots from `typoAscent`, `typoDescent`, `0.5 * xHeight`, `capHeight`, and `-0.15 * capHeight` (`0x18e191588 = -0.15`, `min(-0.15 * capHeight, 0.5 * typoDescent)` for non-CJK). Pure paragraph-layout run alignment outside FreeType.

---

## RE-9: Layer 3 GPU Compositing (`QuartzCore` / Metal) & Linux Toolkit Audit

> Verified against `QuartzCore` in `dyld_shared_cache_arm64e_x1` (base `0x18dae8000`), `data/macos-rootfs/System/Library/Frameworks/QuartzCore.framework/Versions/A/Resources/default.metallib` (slice 0, target `air64_v29-apple-macosx27.2.0`), and Fedora 45 runtime libraries (`Qt 6.12.1`, `GTK4 4.24.2`, `Firefox 162`, `Kitty`).

### 1. `QuartzCore` GPU Glyph Pipeline (`CA::CG` -> `CA::OGL` -> Metal)

No separate Metal `gamma = 2.0` text shader exists in `default.metallib`. On GPU-backed surfaces, macOS 27 splits Layer 3 glyph compositing across two atlas/mask paths and an optional Metal IEC 61966-2-1 framebuffer transfer pass:

| Path | Symbols / Shaders | Addresses | Verified Behavior |
| :--- | :--- | :--- | :--- |
| **8-bit unshadowed fast path** | `CA::CG::draw_glyph_bitmaps` -> `CA::OGL::GlyphCache::emit_glyphs` -> `CA::OGL::GlyphCache::flush` -> `buffer_image_blit_frag_lph` / `_lpf` | `0x18de89588` -> `0x18dc0f2a4` -> `0x18dc0efd0` | Sets texture function `126`; converts foreground color via `CA::OGL::Context::get_color_for_destination_function` scaled by `1/255` (`0x3B808081`); Metal fragment shader reads `u8` alpha from the device buffer, multiplies by `RLEBlitFragUniform` `half4`, and emits dual-source `{color0, color1}` directly to Metal render-pass blending. |
| **16-bit Font-Smoothed `Mosaic` A8 compensation** | `CA::CG::GlyphDelegate::GlyphDelegate` -> `CA::CG::GlyphDelegate::read` -> `CA::CG::emit_glyphs` | `0x18de8a004` -> `0x18db54c4c` -> `0x18db546a8` | Selects one of three 32-entry coverage LUTs from the quantized foreground luminance (`luma = floor((3*R + 4*G + B) / 8)`). When `Mosaic` uses 16-bit (`a2 == 5`), copies raw `RGB555` or expands 8-bit via `(v >> 3) * 1057`. |
| **Metal sRGB <-> Linear transfer LUTs** | `CA::OGL::MetalContext::ensure_gamma_lut_buffer` / `encode_gamma_luts` -> `UberShader::srgb_to_linear` / `linear_to_srgb` (`ogl_metal_uber.metal`, `fixed_frag_lph_cph`, `backdrop_capture_compute_tile_lph`) | `0x18dd543b8`, `0x18dd53198`, `0x18dd4be18` (`Spec::create_function_constants`) | Builds a `0x20000`-byte (128 KiB) `MTLBuffer` holding `struct CA::OGL::Metal::GammaLUTs { half to_linear[32768]; half to_srgb[32768]; }`, gated by function constant `fc_has_gamma_luts` and indexed by `as_type<ushort>(x) >> 1`. Unpremultiplies (`rgb / max(a, 1e-4)`), applies LUT, and re-premultiplies. |

### 2. Foreground Luminance & 32-Entry Coverage Compensation LUTs (`CA::CG`)

In `CA::CG::draw_glyph_bitmaps` (`0x18de89de4..0x18de89e2c`), foreground `RGB` (scaled `0..255` at `a2 + 0x58`, read as `half H0` + `float2`) is weighted by `{0.375f, 0.5f, 0.125f}` (`0x18de89e00` / `0x18df05df0` = `0000003f0000003e`) and truncated to integer `luma = floor((3*R + 4*G + B) / 8)`:

- **`luma < 85` (`0x55`) -> `Brightness = 1` -> `CA::CG::black_on_white_map` (`0x18defee28`)**:
  - Formula (`k = 0..31`, exact `0`-error fit across all 32 entries): $\text{round}\!\left(255 \cdot \left(1 - \left(1 - k/31\right)^{1/1.666}\right)\right)$
  - Bytes: `00 05 0a 0f 14 1a 1f 24 2a 2f 35 3b 41 47 4d 54 5a 61 68 6f 76 7e 86 8e 97 a0 aa b4 c0 ce df ff`
- **`luma > 170` (`0xAA`) -> `Brightness = 2` -> `CA::CG::white_on_black_map` (`0x18defee48`)**:
  - Formula (`k = 0..31`, exact `0`-error fit across all 32 entries): $\text{round}\!\left(255 \cdot \left(1 - \left(1 - k/31\right)^{1.666}\right)\right)$
  - Bytes: `00 0e 1b 28 34 41 4d 59 64 6f 7a 84 8e 98 a1 aa b3 bb c3 cb d2 d8 df e4 ea ee f3 f7 fa fc fe ff`
  - Symmetry rationale: using `1 - (1 - a)^1.666` instead of `a^(1/1.666)` avoids low-alpha haloing on thin white stems over dark backgrounds (`k = 1` gives `14` instead of `32`) while preserving exact dual symmetry around `0.5` with `black_on_white_map`.
- **`85 <= luma <= 170` -> `Brightness = 0` -> `CA::CG::identity_map` (`0x18defee68`)**:
  - Formula (`k = 0..31`): $\text{round}(255 \cdot k / 31)$
  - Bytes: `00 08 10 19 21 29 31 3a 42 4a 52 5a 63 6b 73 7b 84 8c 94 9c a5 ad b5 bd c5 ce d6 de e6 ef f7 ff`

### 3. Metal IEC 61966-2-1 `GammaLUTs` Constants (`0x18dd543b8`)

`CA::OGL::MetalContext::ensure_gamma_lut_buffer` encodes signed extended sRGB / Display P3 half-floats with exact IEC 61966-2-1 piecewise transfer constants:

- **`to_linear`**: if `|x| <= 0.04045` (`0x3D25AEE6`), `x * (1 / 12.92)` (`0x3D9E8391`); else `sign(x) * pow((|x| + 0.055) / 1.055, 2.4)` (`0x3D55891A`, `0x3F72A76F`, `0x4019999A` = `2.4f`).
- **`to_srgb`**: if `|x| <= 0.0031308` (`0x3B4D2E1C`), `x * 12.92` (`0x414EB852`); else `sign(x) * (1.055 * pow(|x|, 1 / 2.4) - 0.055)` (`0x3F870A3D`, `0x3ED55555` = `1 / 2.4f`, `0xBD6147AE`).

### 4. Fedora 45 Linux Toolkit Layer 3 Audit

| Toolkit / App | Inspected Version / Files | Verified Layer 3 Blending Behavior | Practical Constraint with `libft_macsmooth.so` |
| :--- | :--- | :--- | :--- |
| **Qt6 (`libQt6Gui.so.6`)** | `6.12.1` | `QPlatformIntegration::styleHint(FontSmoothingGamma = 8)` (`0x39c838`) returns `1.7` (`0x144ee0`) and `QRasterPaintEngine::alphaPenBlt` (`0x4ea4d0`) supports gamma LUTs, **but** `QFontEngineFT::init` (`0x8ff8c0..0x8ffaa2`) sets `expectsGammaCorrectedBlending` (`+0x11f`) **only** when `strcmp(FT_Get_Font_Format(face), "CFF") == 0 && FT_Property_Get(lib, "cff", "no-stem-darkening") == 0`. | All TTF fonts (`SFNS.ttf`, `NewYork.ttf`, `PingFangUI.ttc`, `Menlo.ttc`) and CFF fonts with `no-stem-darkening=1` bypass Qt6 gamma blending and composite naively in sRGB without recompiling Qt. |
| **GTK4 / GSK (`libgtk-4.so.1`)** | `4.24.2` | GPU shaders implement `srgb_eotf`/`srgb_oetf` with `GDK_COLOR_STATE_ID_SRGB=0` and `GDK_COLOR_STATE_ID_SRGB_LINEAR=1`, but SDR text nodes render directly in `srgb` without linear alpha blending. | Exposed runtime knob is `gtk-hint-font-metrics = 0` (`settings.ini`), which fixes subpixel glyph positioning / metric snapping alongside Layer 1–2. |
| **Firefox** | `162` (`libxul.so`, WebRender `gamma_lut.rs`) | Supports per-user prefs `gfx.font_rendering.freetype.gamma` (`2000` / `1800`) and `gfx.font_rendering.freetype.enhanced_contrast` (`0`). | Set `enhanced_contrast = 0` so WebRender does not stack extra contrast darkening on top of Layer 2 dilation + `_vKernel`. |
| **Kitty** | `/usr/lib64/kitty/kitty/shaders/{cell.slang,linear2srgb.slang,alpha-blend.slang}` | Performs native IEC 61966-2-1 `srgb2linear`/`linear2srgb` blending plus `foreground_contrast_new` (`lerp(a, pow(a, gamma), (1 - fg_luma + bg_luma) * 0.5) * contrast`). Linux `platform` default is `1.0 0` (`TEXT_CONTRAST_IDENTITY = true` = pure linear blending; macOS `darwin` default is `1.7 30`). | Keep `text_composition_strategy 1.0 0` (or `platform` on Linux) to avoid double-darkening; `1.7 30` stacks aggressively onto Layer 2. |
| **Ghostty** | Config schema (`alpha-blending`) | Exposes `alpha-blending = linear` vs `linear-corrected` (`sRGB` gamma-corrected alpha blending in GPU terminal shader). | `linear-corrected` (or `linear`) provides GPU linear blending out of the box when paired with `MACSMOOTH_THEME=auto`. |

---

## RE-10: Private Variation Axes (`WDTH`, `HGHT`, `YAXS`) Across 8 macOS 27 Frameworks & Linux Toolkit Audit

> Verified against all 8 loaded macOS 27 (`26B7131`, `arm64e`) images in `dyld_shared_cache_arm64e_x1` (`AppKit`, `CoreGraphics`, `CoreText`, `CoreUI`, `SwiftUI`, `UIFoundation`, `libFontParser.dylib`, `libhvf.dylib`), font binaries under `data/macos-rootfs/`, and Fedora 45 runtime libraries (`FreeType 2.14.3`, `Qt 6.12.1`, `Pango/Cairo`).

### 1. Zero Hard-Coded OS Framework References
Full-image byte and ARM64 instruction scans across all 8 images (`ASCII` strings, little-endian `uint32` / `__objc_intobj` `CFNumber` constants, and `MOVK Wd/Xd, #hi, LSL#16` opcodes):

| Axis Tag | FourCC | ASCII / LE `uint32` / `MOVK` Result |
| :--- | :--- | :--- |
| **`WDTH`** | `0x57445448` | **0 valid hits** across all 8 images (contrasts with lowercase `'wdth'` `0x77647468` at `0x1e2dd6100` and `'GRAD'` `0x47524144` at `0x1e2dd6070`). |
| **`HGHT`** | `0x48474854` | **0 valid hits** across all 8 images. |
| **`YAXS`** | `0x59415853` | **0 valid hits** across all 8 images (2 unaligned data-byte coincidences only, zero aligned instructions). |

### 2. Verified Symbols & Generic Passthrough Paths

| Image | Symbol / Address | Verified Behavior |
| :--- | :--- | :--- |
| `libFontParser.dylib` | Known axis table (`0x193ac4880`, strings `0x193bb6180`) | Registers 22 tags (`wght`, `wdth`, `opsz`, `serf`, `styl`, `slnt`, `GRAD`, `CASL`, `CRSV`, `FILL`, `ital`, `MONO`, `YTAS`, `XTRA`, `YTDE`, `YTFI`, `YTLC`, `XOPQ`, `YOPQ`, `YTUC`, `SOFT`, `WONK`); excludes `WDTH`, `HGHT`, and `YAXS`. |
| `libFontParser.dylib` | `THierVariationsFont::IsHierVariationsFont` (`0x193a16260`) | Detects `hvgl` fonts via `HasTableTags` (`"lgvhdaehaehhxtmhpxam"`, 5 tags including `hvgl`, `head`, `hhea`, `maxp`). |
| `libFontParser.dylib` | `THierVariationsFontHandler::GetOutlinePath` (`0x193a16a00`) | Iterates normalized `int16_t` `F2Dot14` coordinates at `[X20+0x60..+0x68]`, skips `0`, converts via `SCVTF D0, W8, #0xE` (`/ 16384.0`), and passes by axis index into `j__HVF_set_axis_value` (`0x193a16ab0` → `libhvf.dylib` `_HVF_set_axis_value` `0x205fe17b4`). |
| `CoreText` | `DetermineVariationValue` (`0x18dff5408`) & switch loop (`0x18e094280`) | Hard-codes only `'slnt'`, lowercase `'wdth'` (`kWidthPercentScale` → `kWidthScale`), `'wght'` (`WeightOfClass`), and `'ital'`. |
| `CoreText` | `TTenuousComponentFont::CopyCSSWidth` (`0x18e0fdd58`) | Queries `off_1E2DD60F0` (lowercase `'wdth'`) only; never maps `NSCTFontWidthTrait` or CSS `font-stretch` to uppercase `'WDTH'`. |
| `CoreText` | `TBaseFont::CreateVariantWithSymbolicTraits` (`0x18e027308`, scoring loop `0x18e0278a0..0x18e027b90`) | Enumerates `fvar` named instances (PostScript names present in `CoreText` strings at `0x18e195df1` / `0x18e1f038b`); scores `(weightTrait², normalized GRAD²)` with `OpticalSizeValue` tie-breaking, never reading or writing `YAXS`. |

### 3. Font-Binary Semantics (`WDTH`, `HGHT`, `YAXS`)
- **Original `PingFangUI.ttc` (`hvgl`)**: All 32 subfonts declare hidden `WDTH [1..500..1000]` and `HGHT [1..500..1000]` with identity `avar`, and pin both axes to `500.0` in every named instance. `WDTH` drives horizontal outline proportions plus `HVAR` (`-200 / +200` on `1000` advance = `80%..120%` on `gid=183`); `HGHT` scales vertical outline proportions only (absent from `HVAR`; no `VVAR`/`MVAR`). Driven only when an upper caller explicitly passes the FourCC via `kCTFontVariationAttribute`.
- **`ADTNumeric.ttc` (`glyf+gvar`)**: 3 subfonts (`.SF Adaptive Numeric`, `.SF Adaptive Soft Numeric`, `.New York Numeric`) expose public `HGHT [100..100..500]` (`flags=0`) backed by full `gvar`, `HVAR`, `VVAR`, and `MVAR` (`hcla`/`hcld`/`hdsc`/`hlgp`/`stro`/`strs`/`undo`/`unds`/`xhgt`). Every named instance pins `HGHT=100.0`; driven by upper lock-screen/poster UI supplying `HGHT` explicitly.
- **`YAXS` (`SFNSItalic.ttf`, `SFNSMono.ttf`, `SFNSMonoItalic.ttf`, `SFMono-Terminal.ttf`, `SFMonoItalic-Terminal.ttf`)**: Pure-Y vertical weight-compensation axis (FreeType 300-glyph sweep: `SFNSMono` 296/296 glyphs `max_dy=336` vs `max_dx<=3`; `SFNSItalic` 296/297 glyphs `max_dy=381` vs `max_dx<=23`; absent from `HVAR`/`MVAR`, zero advance change). Non-default `YAXS` values are **baked directly into intermediate-weight `fvar` named instances**:
  - `SFNSItalic.ttf` (`[400..400..1000]`): `Medium Italic` (`wght=508.0`) `YAXS=436.0`, `Semibold Italic` (`wght=590.8`) `YAXS=419.2`, `Bold Italic` (`wght=700.0`) `YAXS=430.0` (all other instances `400.0`).
  - `SFNSMono*.ttf` / `SFMono*-Terminal.ttf` (`[294.673..294.673..900.0]`): `Regular` (`wght=400.0`) `YAXS=324.334`, `Medium` (`wght=483.535`) `YAXS=320.702`, `Semibold` (`wght=571.307`) `YAXS=324.939`, `Bold` (`wght=683.293`) `YAXS=335.835` (`Light` and `Heavy` master endpoints `294.673`).

### 4. Linux Toolkit Behavior & `libft_macsmooth.so` Compensation (`MACSMOOTH_YAXS=1`)
- **Qt 6.12.1 (`PyQt6`)**: Opens `fvar` named instances directly via `FT_New_Face(..., inst << 16)` / `FT_Set_Named_Instance`, automatically applying exact `YAXS` values (`436.0` / `419.2` / `430.0` on `SFNSItalic`, `324.334` / `320.702` / `324.939` / `335.835` on `SFNSMono`).
- **Pango / Cairo (GTK4 stack)**: Opens `index=0` (`variable=True`) on a reused `FT_Face` and sets only `wght` (and `opsz`), passing default `YAXS` on every `FT_Set_Var_Design_Coordinates` call — losing `+0.8%..+2.2%` ink and `2–4` FUnit x-height compensation.
- **Port solution**: `libft_macsmooth.so` extracts sorted `(wght, YAXS)` knots generically from `FT_MM_Var::namedstyle` (no hard-coded font names or constants) and linearly interpolates `YAXS` when callers leave it at default (`MACSMOOTH_YAXS=1`, default), while preserving named-instance opens (`Qt6`), explicit `YAXS`, and `FT_Set_Var_Blend_Coordinates` overrides. Verified live under Pango/Cairo: `System Font Medium Italic 14` → `433.333`, `Semibold Italic 14` → `420.110`, `Bold Italic 14` → `430.000`, `.SF NS Mono Regular 14` → `324.334`, `Medium 14` → `321.497`, `Bold 14` → `332.662` (`adv_diff=0`).
