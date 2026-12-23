# Layer 1 Design — Optical Size, Grade, Tracking & Synthetic Bold

> Scope: implementation design for Layer 1 behavior in `libft_macsmooth.so`. Requirements and acceptance live in [the spec](../spec.md); runtime variables live in [the renderer README](../../README.md); raw evidence lives in [re-findings](../re-findings.md).
>
> Filesystem paths in code are relative to `renderer/`. Markdown links are relative to this file.

## 1. Empirical Toolkit Probe Results (`libl1_probe.so` / `tools/l1_probe/probe_l1.c`)
Real-app traces collected via `LD_PRELOAD=build/libl1_probe.so`:
1. **GTK4 / Pango**: Already calls `FT_Set_Var_Design_Coordinates` (`opsz = logical_pt`) and `hb_font_set_ptem(logical_pt)`; also issues unscaled `1000.0` / `2048.0` metric probes.
2. **Qt6**: Already calls `hb_font_set_ptem(logical_pt)`, calls `FT_Set_Char_Size` / `FT_Request_Size` with `dpi=72` and `h = logical_pt * 96 / 72` (e.g., `12pt -> 16.00`), but drops `'opsz'`.
3. **Firefox**: Calls system FreeType with `dpi=72` (`96-DPI` CSS px), drops `'opsz'` on `System Font` / `.New York`, and bundles HarfBuzz statically inside `libxul.so`.
4. **Kitty**: Calls `FT_Set_Char_Size` with `dpi=128/192` and `h = logical_pt`; uses static monospace fonts (`has_mm=0`).

## 2. Resulting Layer 1 Design
- **`'opsz'` auto-binding integrated into `libft_macsmooth.so`** (`src/filter.c` + `src/ft_hook.c`, toggled by `MACSMOOTH_OPSZ=1`):
  - `derive_logical_pt` ignores `raw >= 500.0` metric probes, ignores `FT_Request_Size` with `dpi == 0` (used by `FT_Set_Pixel_Sizes`), scales `dpi == 72` (and `FT_Set_Char_Size` `dpi == 0`) by `0.75`, and preserves explicit non-72 DPI (`dim / 64.0`).
  - `macsmooth_opsz_apply` checks `FT_HAS_MULTIPLE_MASTERS(face)`, probes `FT_Get_MM_Var` outside `g_cache_mu`, preserves all non-`'opsz'` axes (`wght`, `wdth`, `GRAD`), clamps `logical_pt` to `[opsz_min, opsz_max]`, and uses a double guard (±16 fixed tolerance vs `opsz_def` / `last_applied_opsz`, plus `FT_Set_Var_Design_Coordinates`, `FT_Set_Var_Blend_Coordinates`, and `FT_Set_Named_Instance` hooks) so caller-explicit `'opsz'` (including named instances encoding non-default `'opsz'`) is never clobbered, while `coords=NULL` / `num_coords=0` / `FT_Set_Named_Instance(face, 0)` (or named instances leaving `'opsz'` at default) resume auto-binding.
- **HarfBuzz `trak` (`libhb_mactrak.so`) not built**: Qt6 and GTK4/Pango already populate `hb_font_set_ptem` with logical `pt`, while Firefox bundles HarfBuzz internally.

---

## 3. `'GRAD'` grade, `'YAXS'` compensation, and synthetic-bold guard

- Optional normalized `'GRAD'` tuning is controlled by `MACSMOOTH_GRADE` in `[-1.0, 1.0]` (default `0.0`). It maps heterogeneous design ranges (for example `SFNS.ttf` `[400..1000]` and `NewYork.ttf` `[0..1]`) onto a consistent normalized fraction and never modifies glyph advances.
- `FT_Set_Named_Instance` resets `grad_applied` so selecting a weight named instance with default `'GRAD'` (for example `SFNS.ttf` Semibold or `NewYork.ttf` Medium) re-applies `MACSMOOTH_GRADE` instead of keeping stale cache state, while named instances carrying explicit non-default `'GRAD'` (for example `NewYork.ttf` instance 2) are preserved.
- Dark-mode and High-Contrast offsets are layered on top by the theme sync (see the [runtime table](../../README.md)).
- Hidden `'YAXS'` compensation is controlled by `MACSMOOTH_YAXS=1` (default `1`). Rather than hard-coding font tables, `src/filter.c` extracts sorted `(wght, YAXS)` knots from `FT_MM_Var::namedstyle` outside `g_cache_mu` (preferring styles whose other axes sit at defaults) and linearly interpolates `YAXS` via `macsmooth_yaxs_eval_table` when a caller drives `wght` directly while leaving `YAXS` at default (as Pango/Cairo/GTK4 does on reused `FT_Face` objects). Faces opened directly at a named instance (as Qt6 does), `FT_Set_Named_Instance(face, > 0)`, explicit non-default `YAXS`, and `FT_Set_Var_Blend_Coordinates` overrides are preserved strictly, and `horiAdvance` is unchanged. See [RE-10](../re-findings.md#re-10-private-variation-axes-wdth-hght-yaxs-across-8-macos-27-frameworks--linux-toolkit-audit).
- The `FT_GlyphSlot_Embolden` hook uses `MACSMOOTH_NO_SYNTH_BOLD=auto|1|0` (default `auto`): `auto` suppresses synthetic emboldening on variable `'wght'` fonts and already-bold faces while keeping it for static regular-only families; `1` blocks all and `0` allows all.
- Runtime diagnostics use the standalone preload library documented in [tools/l1_probe/README.md](../../tools/l1_probe/README.md).

---

## 4. Extended CoreText Feature Boundaries ([RE-8](../re-findings.md#re-8-layer-1-extended-coretext-shaping--layout-parity-tracking-floor-ankrkerx-opbdjust-cross-script-metrics--baselines))

Reverse-engineering the remaining `CoreText` shaping/layout paths alongside a 639-font SFNT audit and Linux HarfBuzz 15.0.0 / FreeType 2.14.3 parity tests confirms no additional FreeType hooks are needed or appropriate:

- **Shaping (`kerx` / `ankr` / `trak` / `morx`)**: All 18 macOS 27 `kerx` fonts (`v2`/`v3`, formats `0`/`1`/`2`/`4`; 0 `v4` or tuple-scalar tables) and all 13 `ankr` (`v0`) fonts are natively shaped by Linux HarfBuzz 15 (`hb-shape`).
- **Font vertical metrics (`hhea` vs `OS/2`)**: `CoreText` derives ascent, descent, and leading from `CGFontGetHMetrics` (`hhea`), matching Fedora's FreeType 2.14.3 `FT_Face` metrics across the audited system fonts.
- **Paragraph & UI layout features (`TFont::GetTrackingFloor`, `opbd`, `just`, `bsln` / `BASE` baseline alignment, language-aware line-height outsets)**: These operate in CoreText justification, cross-script run alignment, and AppKit/UIKit line-box padding rather than FreeType glyph loading, so `libft_macsmooth.so` leaves them untouched.
- **Remaining private axes & non-standard SFNT tables**: `YAXS` is complete (see §3 and [RE-10](../re-findings.md#re-10-private-variation-axes-wdth-hght-yaxs-across-8-macos-27-frameworks--linux-toolkit-audit)); 8-framework macOS 27 RE confirmed zero hard-coded driving logic for `WDTH`, `HGHT`, or `YAXS`. `WDTH`/`HGHT`/`SOFT` and legacy, special-purpose, or metadata private tables are out of scope for FreeType hooks. See [OpenType audit](../../../docs/fonts/opentype-audit.md) §5.
