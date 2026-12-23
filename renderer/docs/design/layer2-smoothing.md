# Layer 2 Design — FreeType Hook, Outline Dilation, FIR Filtering & Theme Sync

> Scope: implementation design for the Layer 2 hook in `libft_macsmooth.so`. Requirements and acceptance live in [the spec](../spec.md); usage and the complete `MACSMOOTH_*` table live in [the renderer README](../../README.md); raw evidence lives in [re-findings](../re-findings.md).
>
> Filesystem paths in code are relative to `renderer/`. Markdown links are relative to this file.

## 1. Resolved & Exported Symbols (`libfreetype.so.6`, v2.14.3)
- `libft_macsmooth.so` intentionally does **not** link `-lfreetype`. All real symbols are resolved once via `pthread_once` using `dlsym(RTLD_NEXT, ...)` with a `dlopen("libfreetype.so.6", RTLD_LAZY | RTLD_NOLOAD)` fallback (so `RTLD_LOCAL` loaders like Python `ctypes` work reliably).
- Exported hooks:
  - Layer 2 & lifecycle: `FT_Load_Glyph`, `FT_Load_Char`, `FT_Render_Glyph`, `FT_Set_Transform`, `FT_Reference_Face`, `FT_Done_Face`, `FT_Done_FreeType`, `FT_Set_Charmap`
  - Layer 1 `'opsz'`, `'GRAD'`, `'YAXS'`, & synth-bold: `FT_Set_Char_Size`, `FT_Request_Size`, `FT_Set_Var_Design_Coordinates`, `FT_Set_Var_Blend_Coordinates`, `FT_Set_MM_Design_Coordinates`, `FT_Set_Named_Instance`, `FT_GlyphSlot_Embolden`
- Internal FreeType helpers resolved at runtime: `FT_Outline_EmboldenXY`, `FT_Outline_Translate`, `FT_Outline_Decompose`, `FT_Outline_Get_BBox`, `FT_Outline_Get_CBox`, `FT_Outline_Get_Bitmap`, `FT_GlyphSlot_Own_Bitmap`, `FT_Get_Char_Index`, `FT_Get_Font_Format`, `FT_Property_Get`, `FT_Get_Next_Char`, `FT_Get_MM_Var`, `FT_Done_MM_Var`, `FT_Get_Var_Design_Coordinates`.

## 2. Core Interception Flow (`src/ft_hook.c`, `src/filter.c`, `src/dilation.c`)
For each glyph load (`FT_Load_Glyph` / `FT_Load_Char`):
1. **Enable, Hinting & Re-entrancy Check**:
   - Bypass when `!cfg->enabled`, `_Thread_local int tl_in_hook` is set, `!face || !face->size`, `load_flags & (FT_LOAD_NO_SCALE | FT_LOAD_MONOCHROME | FT_LOAD_NO_RECURSE)`, `FT_LOAD_TARGET_MODE(load_flags) == FT_RENDER_MODE_MONO`, or (`cfg->only_hintnone && !(load_flags & FT_LOAD_NO_HINTING)`).
2. **Flag Preparation (Strip-then-Render)**:
   - Strip `FT_LOAD_RENDER` before calling `real_FT_Load_Glyph` so `face->glyph` remains `FT_GLYPH_FORMAT_OUTLINE`.
   - In `FT_Load_Char`, skip dilation directly for Unicode PUA codepoints and delegate non-PUA codepoints via `FT_Get_Char_Index` + `FT_Load_Glyph`.
3. **Exclusion Guardrails (`src/filter.c`, 1024-entry LRU cache evicted on `FT_Done_Face`)**:
   - Skip `slot->format != FT_GLYPH_FORMAT_OUTLINE` or empty contours/points.
   - Skip `FT_HAS_COLOR(face)` and excluded families (20 built-in icon/symbol families including `LastResort`, `Codicon`, `FontAwesome`, `Symbols Nerd Font`, `Emoji`, plus user `MACSMOOTH_EXCLUDE`).
   - Lazy per-face Unicode PUA glyph bitset (`0xE000..0xF8FF`, `0xF0000..0xFFFFD`, `0x100000..0x10FFFD`) built outside `g_cache_mu` so Nerd Font glyphs inside text fonts (`MapleMono-NF-CN`, `SFNS.ttf`) stay undilated.
4. **CFF Double-Darkening Prevention**:
   - Query `FT_Get_Font_Format(face)` for `"CFF"` / `"CFF2"` and `FT_Property_Get(lib, "cff", "no-stem-darkening", ...)`.
   - If `no-stem-darkening == 0`, skip dilation cleanly (and log once when `MACSMOOTH_DEBUG=1`). Deploy with `FREETYPE_PROPERTIES="cff:no-stem-darkening=1"` so `.ttf` and `.otf` share the same macOS dilation pipeline.
5. **Apply RE-Derived Outline Dilation (`src/outline_dilate.c` / `src/dilation.c`)**:
   - Compute per-axis raster pixel size (`xp`, `yp`) and `FT_Set_Transform` L1 row norms (`|xx| + |yx|`, `|xy| + |yy|`, unless `FT_LOAD_IGNORE_TRANSFORM` is set). When `xp * l1_x > 1024.0 || yp * l1_y > 1024.0` (`MACSMOOTH_MAX_BITMAP_SPAN_PX`), skip dilation and FIR rendering cleanly to match CoreGraphics `_ripc_DrawGlyphs` (`0x181edca98`) falling through to `RIPRenderPath`.
   - Compute `ppem = effective_ppem(face) * transform_scale` (tracking `FT_Set_Transform` Jacobian determinant `sqrt(|xx*yy - xy*yx|)` unless `FT_LOAD_IGNORE_TRANSFORM` is set).
   - Compute `dx = min(cx * ppem * scale_mult, 0.30000001192092896) * strength` (capped at `1.2` px) and 26.6 strengths (`x_strength = llround(2.0 * dx * 64.0)`, `y_strength = llround(2.0 * dy * 64.0)`).
   - When `MACSMOOTH_DILATOR=cg` (default), normalize winding orientation, split quadratic/cubic Béziers at X/Y extrema into monotonic segments, translate each monotonic segment by its quadrant outward offset (centered `±dx` horizontally when `MACSMOOTH_CENTER_X=1`, baseline-anchored `[0, +2*dy]` vertically), and resolve adjacent segment joins with exact intersection points plus a bevel fallback for sharp or parallel corners (backing storage owned by per-face `macsmooth_face_live_t`, which tracks `FT_Reference_Face` refcounts and is freed on final `FT_Done_Face` or `FT_Done_FreeType`, never setting `FT_OUTLINE_OWNER`). Falls back to `FT_Outline_EmboldenXY` when `MACSMOOTH_DILATOR=ft` or if an outline exceeds point limits.
   - Strictly restore all 6 horizontal and vertical advance fields (`slot->metrics.horiAdvance`, `slot->metrics.vertAdvance`, `slot->advance.x`, `slot->advance.y`, `slot->linearHoriAdvance`, `slot->linearVertAdvance`) for **all** fonts.
6. **Complete Deferred Render & 4x4 `_mKernel` + `_vKernel` FIR Filter (`src/fir_filter.c`)**:
   - On `FT_LOAD_RENDER` (or deferred `FT_Render_Glyph` on a dilated outline) for `FT_RENDER_MODE_NORMAL` / `FT_RENDER_MODE_LIGHT` when `MACSMOOTH_FIR=1`: rasterize at 4x4 oversampling when `MACSMOOTH_VFIR=1` (or 4x1 horizontal when `MACSMOOTH_VFIR=0`), convolve horizontally with 19-tap `_mKernel` (`sum = 1021`), vertically with 16-tap 4x `_vKernel` (`sum = 1024`), normalize `(acc_v + 457408) / (1021 * 1024)`, trim empty border rows/columns, and transfer ownership via `FT_GlyphSlot_Own_Bitmap`. Otherwise invoke `real_FT_Render_Glyph`.
   - Subpixel phase quantization (`_CGFontGetQuantizationLevelWithStyle`, RE-7 §1) only governs toolkit glyph-cache bucketing, and `_CGFontGetAntialiasingModeParameters` (RE-7 §3) only applies to opt-in unsmoothed 8-bit rendering; `libft_macsmooth.so` preserves arbitrary fractional `FT_Set_Transform` `delta` offsets and never applies 8-bit alpha-curve distortion on the smoothed path.

## 3. Theme, polarity, and runtime settings

- `MACSMOOTH_THEME_SYNC=1` lazily reads the XDG Desktop Portal `org.freedesktop.appearance` `color-scheme` and `contrast` values through `libsystemd` `sd-bus`, without background threads and with fork-safe refresh.
- Light mode defaults to `Medium (2)`; Dark mode uses `Light (1)` via `MACSMOOTH_DARK_LEVEL`; High Contrast adds `+0.25` normalized `'GRAD'` via `MACSMOOTH_HIGH_CONTRAST_GRADE`.
- The AppKit / UIFoundation / CoreUI polarity mapping and its evidence are recorded in [re-findings](../re-findings.md) (RE-6).
- All switches, defaults, and accepted ranges are listed in the [runtime configuration table](../../README.md).
