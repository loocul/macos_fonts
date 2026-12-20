# Apple HVF (`libhvf.dylib`) & `hvgl`/`hvpm` Reverse-Engineering Findings (macOS 27 `26B7131`, arm64e)

> Binary specification and evaluation mathematics derived from IDA Pro analysis of `libhvf.dylib` inside macOS 27 (`26B7131`, `dyld_shared_cache_arm64e_x1`, DB hash `bc3e30de8a6a`), cross-verified against `data/macos-rootfs/System/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/PingFangUI.ttc`.

---

## 1. Verified Symbols & Addresses (`libhvf.dylib`)

| Component | Symbol | Address Range | Role |
|---|---|---|---|
| Loader | `HVF::LoaderHVGL::LoaderHVGL(void const*, unsigned long, void const*, unsigned long)` (`__ZN3HVF10LoaderHVGLC2EPKvmS2_m`) | `0x205fda380` – `0x205fda758` | Parses and validates `hvgl` and optional `hvpm` headers |
| Loader | `HVF::LoaderHVGL::partDataAtIndex(unsigned long, bool) const` (`__ZNK3HVF10LoaderHVGL15partDataAtIndexEmb`) | `0x205fe1f7c` – `0x205fe20e0` | Maps glyph/part index via `hvpm` binary search, resolves part byte slice |
| Loader | `HVF::LoaderHVGL::loadPartAtIndex(unsigned long, HVF::PartCache&)` (`__ZN3HVF10LoaderHVGL15loadPartAtIndexEmRNS_9PartCacheE`) | `0x205fda924` – `0x205fdaa24` | Dispatches bit 0 (`0` = `Shape`, `1` = `Composite`) with once-per-part validation cache |
| Loader | `HVF::LoaderHVGL::loadComposite(...)` (`__ZN3HVF10LoaderHVGL13loadCompositeERNSt3__14spanIKhLm18446744073709551615EEEmRNS_9PartCacheEb`) | `0x205fdaa24` – `0x205fdb164` | Parses and validates 36-byte `Composite` header and all sub-arrays |
| Loader | `HVF::LoaderHVGL::loadShape(...)` (`__ZN3HVF10LoaderHVGL9loadShapeERNSt3__14spanIKhLm18446744073709551615EEEmRNS_9PartCacheEb`) | `0x205fdb164` – `0x205fdb444` | Parses and validates 8-byte aligned `Shape` record |
| Blend | `HVF::BlendContext::setBlendValues(...)` (`__ZN3HVF12BlendContext14setBlendValuesERKNSt3__14spanIdLm18446744073709551615EEE`) | `0x205fddc7c` – `0x205fddcf8` | Maps signed axis coordinates `[-1, +1]` to `(neg, pos)` extreme weight pairs |
| Metadata | `HVF::Shape::{countAxes,countAllAxes,countAllSubparts,countExtremes,maxmimumExtremes}` | `0x205fdbfd0` – `0x205fdc024` | Shape axis/extreme/subpart accessors (`countAllSubparts() == 1`) |
| Metadata | `HVF::Composite::{countAxes,countAllAxes,countAllSubparts,countExtremes,maxmimumExtremes}` | `0x205fdcefc` – `0x205fdcf28` | Composite axis/extreme/subpart tree bounds accessors |
| Renderer | `HVF::PartTransformRenderer::setRenderPart(unsigned long)` (`__ZN3HVF21PartTransformRenderer13setRenderPartEm`) | `0x205fde048` – `0x205fde2ac` | Allocates root axis/matrix buffers (`countAllAxes()`, `countAllSubparts()`) |
| Renderer | `HVF::PartTransformRenderer::setPartTranslation(HVFTranslation const&)` | `0x205fde738` – `0x205fde750` | Writes root translation into column 2 rows 0..1 (`+16`, `+48`) of `simd::double3x3` |
| Renderer | `HVF::PartTransformRenderer::setPartRotation(double const&)` | `0x205fde760` – `0x205fde8f0` | Applies 2D CCW rotation matrix (`__sincos`) to root transform |
| Renderer | `HVF::PartTransformRenderer::setPartAxisValueAtIndex(unsigned long, double const&)` | `0x205fde964` – `0x205fde9d8` | Sets root axis value `a[idx]` |
| Renderer | `HVF::PartTransformRenderer::getBlendedTranslationAtIndex(unsigned long) const` | `0x205fdea50` – `0x205fdeaa0` | Reads blended `tx` at subpart tree offset |
| Renderer | `HVF::PartTransformRenderer::getBlendedRotationAtIndex(unsigned long) const` | `0x205fdec94` – `0x205fdece4` | Reads blended angle `atan2(m01, m00)` at subpart tree offset |
| Renderer | `HVF::PartTransformRenderer::renderToContext(...)` (`__ZN3HVF21PartTransformRenderer15renderToContextE...`) | `0x205fdf094` – `0x205fdf268` | Copies working buffers, resets depth counter (`+88 = 0`), starts traversal |
| Renderer | `HVF::PartTransformRenderer::render(...)` (`__ZN3HVF21PartTransformRenderer6renderEmRKNS_4PartERKNS_16BlendContextViewE...`) | `0x205fdf280` – `0x205fdf538` | Depth guard (`<= 50` levels: `v11 <= 49`), dispatches `renderComposite` or `renderShape` |
| Renderer | `HVF::PartTransformRenderer::renderComposite(...)` | `0x205fdf564` – `0x205fdf8a8` | Calls `blendComposite`, composes `mats[child] = mats[child] * mats[parent]`, recurses |
| Renderer | `HVF::PartTransformRenderer::renderShape(...)` | `0x205fdf8c0` – `0x205fdfb68` | Calls `blendShape`, skips contours with `pointCount <= 2`, emits closed quadratic contours |
| Renderer | `HVF::PartTransformRenderer::blendShape(...)` | `0x205fdfb68` – `0x205fdfde0` | Blends `(on, ctrl)` double vectors, runs `adjustShapePoints`, multiplies by `simd::double3x3` |
| Renderer | `HVF::PartTransformRenderer::adjustShapePoints(...)` + `.cold.1/.2/.3` | `0x205fdfde0` – `0x205fe0004`, `0x205fe2194` – `0x205fe2318` | Executes `Shape::BlendType` (`0`, `1`, `2`, `3`) geometry constraints per contour |
| Renderer | `HVF::PartTransformRenderer::blendComposite(...)` | `0x205fe0004` – `0x205fe0300` | Propagates descendant axes and blends translations (or calls `blendTransforms` when rotations exist) |
| Renderer | `HVF::PartTransformRenderer::blendTranslations(...)` | `0x205fe0300` – `0x205fe048c` | Fast-path translation merge (when `n_def_rot == 0 && n_ext_rot == 0`) |
| Renderer | `HVF::PartTransformRenderer::blendTransforms(...)` | `0x205fe048c` – `0x205fe0f34` | Merge-joins default/extreme rotations + translations with screw-motion center calculation |
| C API | `HVF_open_part_renderer`, `HVF_set_axis_value`, `HVF_render_current_part` | `0x205fe1548`, `0x205fe17b4`, `0x205fe17e8` | Public ABI wrappers in `libhvf.dylib` |

---

## 2. `hvgl` & `hvpm` Binary Format Specification

All multi-byte fields inside `hvgl` and `hvpm` are **little-endian** (unlike outer SFNT/TTC headers which are big-endian).

### 2.1 `hvgl` Top-Level Header

Requires 8-byte alignment for `hvglData` and `hvglLen > 24` (`LoaderHVGL::LoaderHVGL`).

| Offset | Type | Field | Validation / Semantics |
|---|---|---|---|
| `+0x00` | `uint16` | `majorVersion` | Must equal `3` |
| `+0x02` | `uint16` | `minorVersion` | Must be `!= 0` (observed `1` in `PingFangUI.ttc`) |
| `+0x04` | `uint32` | `flags` | Observed `0` |
| `+0x08` | `uint32` | `partCount` | Total parts (glyphs + internal reusable parts); must satisfy `partCount >= glyphCount` |
| `+0x0C` | `uint32` | `partTableOffset` | Byte offset from `hvgl` start to `partOffsets[]` (`24` in `PingFangUI.ttc`) |
| `+0x10` | `uint32` | `glyphCount` | Number of glyph-mapped root parts at the start of the table |
| `+0x14` | `uint32` | `reserved` | Observed `0` |

Immediately at `partTableStart = hvgl + partTableOffset`:
- `uint32 partOffsets[partCount + 1]`: offsets relative to `partTableStart`.
- Each offset must be **even** (`(offset & 1) == 0`, with Shapes 8-byte aligned and Composites 4-byte aligned in `PingFangUI.ttc`), monotonically non-decreasing, and `partTableStart + offset[partCount]` within `hvglLen`.
- Part `i` occupies `[partTableStart + partOffsets[i], partTableStart + partOffsets[i + 1])`. Empty parts (`size == 0`) or parts with `size < 3` are treated as empty.

### 2.2 Optional `hvpm` Glyph-to-Part Mapping Table

Requires 4-byte alignment and `hvpmLen > 8`:
- `+0x00`: `uint16 version` (must equal `1`), `+0x02`: `uint16 reserved`, `+0x04`: `uint32 subtableOffset`.
- At `hvpm + subtableOffset`: `uint32 rangeCount`, followed by `rangeCount` × 12-byte sorted non-overlapping records: `{ uint32 startGlyph, uint32 endGlyph, uint32 startPart }`.
- In `partDataAtIndex`, binary search finds `startGlyph <= glyphId <= endGlyph` and maps `partIndex = startPart + (glyphId - startGlyph)`. When `hvpm` is absent (as in `PingFangUI.ttc`), `partIndex = glyphId`.

### 2.3 Part Dispatch & `Shape` Record (`(flags & 1) == 0`)

Requires 8-byte alignment and `size >= 8`:

| Offset | Type | Field | Notes |
|---|---|---|---|
| `+0x00` | `uint16` | `flags` | Bit 0 (`0`): Shape |
| `+0x02` | `uint16` | `axisCount` (`A`) | Number of local variation axes |
| `+0x04` | `uint16` | `contourCount` (`C`) | Number of contours |
| `+0x06` | `uint16` | `pointCount` (`P`) | Total quadratic point records; must equal `sum(contourCounts[0..C-1])` |
| `+0x08` | `uint16[C]` | `contourCounts` | Point count per contour |
| `off1 = 8 + 2*C` | `uint8[P]` | `blendTypes` | `Shape::BlendType` (`0..3`) per point |
| `off2 = align8(off1 + P)` | `double[4 * P]` | `basePoints` | `P` entries of 4 `double`s = 32 B: `(on_x, on_y, ctrl_x, ctrl_y)` |
| `off3 = off2 + 32*P` | `double[2*A * 4*P]` | `extremeDeltas` | `2 * A` extreme blocks (`2*k` = negative, `2*k+1` = positive), each `4 * P` `double`s added to `basePoints` |

Validated byte size check in `loadShape`: `off3 + 64 * A * P == size`.

### 2.4 `Composite` Record (`(flags & 1) == 1`)

Requires 4-byte alignment and `size >= 36`. Starts with an 18 × `uint16` (36-byte) header, where offset fields `h[12..17]` are **`uint32`-word offsets** (multiply by 4 to obtain byte offsets relative to part start):

| Word Index | Field | Validation / Meaning |
|---|---|---|
| `0` | `flags` | Bit 0 (`1`): Composite |
| `1` | `axisCount` (`A`) | Number of local axes |
| `2` | `subpartCount` (`S`) | Direct child subparts |
| `3` | `allSubpartsCount` (`S_all`) | Tree subpart allocation count (`S_all >= 1`, `S < S_all`) |
| `4` | `allAxesCount` (`A_all`) | Tree axis allocation count (`A <= A_all`) |
| `5` | `maxExtremes` | Bounds check: `<= 2 * A_all` |
| `6` | `defAxisCount` (`N_da`) | Count of default descendant axis assignments (`<= A_all - A`) |
| `7` | `extAxisCount` (`N_ea`) | Count of extreme descendant axis delta entries (`<= (A_all - A) * 2 * A`) |
| `8` | `defTrCount` (`N_dt`) | Default translation count (`<= S_all - 1`) |
| `9` | `defRotCount` (`N_dr`) | Default rotation count (`<= S_all - 1`) |
| `10` | `extTrCount` (`N_et`) | Extreme translation count (`<= (S_all - 1) * 2 * A`) |
| `11` | `extRotCount` (`N_er`) | Extreme rotation count (`<= (S_all - 1) * 2 * A`) |
| `12..17` | `subOff4, axIdxOff4, defAxOff4, extAxOff4, trOff4, rotOff4` | Word offsets (× 4 = byte offsets from composite start) |

Sub-arrays encoded inside a `Composite`:
1. **Direct Subparts** at `subOff4 * 4` (`S × 8` bytes):
   - `{ uint32 partIndex, uint16 treeSubpartIdx, uint16 treeAxisIdx }` (`partIndex < partCount`, `treeSubpartIdx < S_all - 1`, `treeAxisIdx < A_all - A`).
2. **Axis CSR Indices** at `axIdxOff4 * 4` (uint16 stream):
   - `uint16 rowOffsets[2*A + 1]`: monotonically non-decreasing, `rowOffsets[2*A] == N_ea`.
   - Followed immediately by `uint16 defAxisIndices[N_da]` (all `< A_all - A`).
   - Followed immediately by `uint16 extAxisIndices[N_ea]` (all `< A_all - A`).
3. **Axis Float Values**:
   - `float defAxisVals[N_da]` at `defAxOff4 * 4`.
   - `float extAxisVals[N_ea]` at `extAxOff4 * 4`.
4. **Translations** at `trOff4 * 4`:
   - `float defTr[N_dt][2]` (`tx, ty`), followed by `float extTr[N_et][2]`,
   - followed by `{ uint16 treeSubpartIdx, uint16 extremeIdx } extTrKeys[N_et]` (strictly sorted by `(treeSubpartIdx, extremeIdx)`),
   - followed by `uint16 defTrKeys[N_dt]` (strictly sorted, `< S_all - 1`).
5. **Rotations** at `rotOff4 * 4`:
   - `float defRot[N_dr]` (radians, CCW), followed by `float extRot[N_er]`,
   - followed by `{ uint16 treeSubpartIdx, uint16 extremeIdx } extRotKeys[N_er]` (strictly sorted by `(treeSubpartIdx, extremeIdx)`),
   - followed by `uint16 defRotKeys[N_dr]` (strictly sorted, `< S_all - 1`).

> **Critical Tree-Override Property**: `loadComposite` validates `treeSubpartIdx < S_all - 1` and `treeAxisIdx < A_all - A`, NOT just direct children `S`! A parent composite can directly modify the transform or local axes of strict grandchildren/descendants inside its subtree via flattened tree offsets (`mats[mat_off + 1 + treeSubpartIdx]`, `axes[ax_off + n_ax + treeAxisIdx]`).

### 2.5 `hvgl2ot` Additional Defensive Checks (Beyond `libhvf.dylib`)

- **Subtree bounds containment**: `hvgl_validate_dag` / `hvgl_validate_all` additionally verify `1 + treeSubpartIdx + child.n_all_sub <= n_all_sub` and `n_ax + treeAxisIdx + child.n_all_ax <= n_all_ax` (and the equivalent shape bounds) so out-of-range nested writes are rejected before evaluation.
- **Unaligned-safe decoding**: multi-byte reads use byte-wise little-endian helpers rather than requiring aligned buffer pointers.
- **Engineering safety limits**: `HVGL_MAX_PARTS = 1 << 24` and `HVGL_MAX_VISITS = 100,000` per glyph evaluation; root part `n_ax` is required to satisfy `n_ax <= fvar.axisCount`.
- **Unmapped `hvpm` entries**: `hvgl_glyph_to_part` returns `UINT32_MAX` when `gid >= glyphCount` or when an `hvpm` table is present and no range covers `gid`.

---

## 3. Exact Mathematical Semantics

### 3.1 Axis-to-Extreme Weights (`BlendContext::setBlendValues`)

Given scalar axis coordinate `v` (nominal range `[-1.0, +1.0]`):
- Negative extreme `2*k`: weight `w[2*k] = (v < 0.0) ? -v : 0.0`
- Positive extreme `2*k + 1`: weight `w[2*k + 1] = (v > 0.0) ? v : 0.0`
- If `v == 0.0`, both extremes have weight `0.0`.

### 3.2 `Shape` Blending & `adjustShapePoints`

1. Initialize working `pts[4*P]` from `basePoints`.
2. In `blendShape`: for each active extreme `e` with `w[e] > 0`, add `w[e] * extremeDeltas[e]` to `pts`.
3. In `adjustShapePoints`, for each contour of `n` points (`prev = (i == 0 ? n - 1 : i - 1)`, `nxt = (i == n - 1 ? 0 : i + 1)`), write `pts[i].on = (on_x, on_y)` using `A = pts[prev].ctrl`, `B = pts[i].ctrl`, `C = pts[nxt].ctrl` (in ascending point index order `i = 0 .. n-1`):
   - `BlendType == 0` (interpolated on-curve along chord): `t = clamp(pts[i].on_x, 0.0, 1.0)`, `pts[i].on = A + t * (B - A)`.
   - `BlendType == 1` (free point): unchanged (`pts[i].on` is used directly).
   - `BlendType == 2` (projected onto previous-to-current control segment `.cold.2`/`.cold.3`): let `d = B - A`, `L = ||d||`; if `L == 0` or `!isfinite(L)`, `pts[i].on = A`; else `u = d / L`, `p = clamp(dot(pts[i].on - A, u), 0.0, L)`, `pts[i].on = A + p * u`. (`hvgl2ot` normalizes `d` by `max(|dx|, |dy|)` before `sqrt` for numerical stability; mathematically equivalent.)
   - `BlendType == 3` (symmetric pair projection onto `A -> C` chord `.cold.1`): projects both `pts[i].on` and `pts[nxt].on` onto segment `A -> C` clamped to `[0, ||C - A||]` (for `n - 1 == 1` wrapping appropriately).
4. Transform all `2 * P` points (`on` and `ctrl`) by the subpart's accumulated `simd::double3x3`.
5. In `renderShape`: skip contours with `n <= 2`; for `n >= 3`, emit closed quadratic path:
   - `moveTo(pts[0].on)`, then for `i = 0 .. n-1`: `quadTo(pts[i].ctrl, pts[(i + 1) % n].on)`, then `closePath()`.

### 3.3 `Composite` Propagation & `blendTransforms` Screw-Motion Math

All matrices use **row-vector** `simd::double3x3` convention (`[x', y', 1] = [x, y, 1] * M`), represented by affine 6-tuple `[m00, m01, m10, m11, tx, ty]`:
- `Rot(theta)` (CCW): `[cos(theta), sin(theta), -sin(theta), cos(theta), 0, 0]`.
- `Trans(tx, ty)`: `[1, 0, 0, 1, tx, ty]`.

For a `Composite` at `(mat_off, ax_off)` with `desc_ax = ax_off + A`:
1. **Descendant axis accumulation**:
   - Add default `defAxisVals[j]` into `axes[desc_ax + defAxisIndices[j]]`.
   - For each extreme `e = 0 .. 2*A - 1` with `w[e] != 0`, for `j = rowOffsets[e] .. rowOffsets[e+1] - 1`, add `w[e] * extAxisVals[j]` into `axes[desc_ax + extAxisIndices[j]]`.
2. **Subpart transforms**:
   - Fast path (`N_dr == 0 && N_er == 0`, `blendTranslations`): add `tx, ty` (and `w[e] * ext_tx, w[e] * ext_ty`) directly to `mats[mat_off + 1 + treeSubpartIdx].{tx, ty}`.
   - General path (`blendTransforms`): merge-join keys grouped by `treeSubpartIdx`:
     - Base default transform: `M = Rot(dr) * Trans(dtx, dty)`.
     - For each active extreme `e` (`w[e] != 0`) present for that `treeSubpartIdx` (in ascending `e` order):
       - `dth = remainder(er, 2.0 * M_PI)` (`j__remainderl`).
       - If `|dth| > 2.220446049250313e-10` (screw motion around fixed rotation center `c`):
         `c = complex(etx, ety) / complex(1.0 - cos(dth), -sin(dth))`
         `Te = Trans(-Re(c), -Im(c)) * Rot(w[e] * dth) * Trans(+Re(c), +Im(c))`
         (so at `w[e] = 1`, `[0, 0] * Te == (etx, ety)` while rotating by `dth`).
       - Else: `Te = Trans(w[e] * etx, w[e] * ety)`.
       - Left-multiply in row-vector order: `M = Te * M`.
     - Accumulate onto subpart matrix: `mats[mat_off + 1 + treeSubpartIdx] = mats[mat_off + 1 + treeSubpartIdx] * M`.
3. **Recursion (`renderComposite`)**:
   - For each direct subpart `(partIndex, treeSubpartIdx, treeAxisIdx)`:
     `c_mat = mat_off + 1 + treeSubpartIdx`
     `mats[c_mat] = mats[c_mat] * mats[mat_off]`
     recurse `(partIndex, c_mat, desc_ax + treeAxisIdx)`.

---

## 4. Empirical Observations on macOS 27 `PingFangUI.ttc`

- **Container**: 32 subfonts (`TTC v2.0`), all sharing 1 `hvgl` table (`58,687,296` bytes), `maxp` (`47,102` glyphs), `hmtx`, `vmtx`, `post`, `fvar` (3 axes: `WDTH [1..500..1000]`, `wght [100..501..900]`, `HGHT [1..500..1000]`), `avar`, `trak`, `HVAR`. No `hvpm` table.
- **`hvgl` Stats**:
  - `version = 3.1`, `partCount = 70,047`, `glyphCount = 47,102`, `emptyParts = 0`, `nonZeroExtraFlags = 0`.
  - Total parts: **`177` Shapes** (`4` roots + `173` internal) and **`69,870` Composites** (`47,098` roots + `22,772` internal).
  - Internal reference counts: `10,321` with `refcnt == 1`, `12,624` with `refcnt >= 2`; `5` root glyphs referenced by other parts. Note `47,102 + 173 + 12,624 = 59,899 < 65,535` (all multi-use internal composites fit within 16-bit GIDs for `VARC`).
  - DAG nesting depth histogram (`0..11`, max `11`): peak at depths `5` (`16,411`) and `6` (`14,361`); average leaf shapes per glyph `15.69` (max `72`).
  - `BlendType` distribution across 2,015 total Shape points: `[1005, 987, 23, 0]`.
  - Composites with rotations: `283` with `defRot > 0`, `244` with `extRot > 0`; composites with strict descendant `treeOverrides`: `30,221` (translation overrides only) / `31,953` (all translation + rotation + descendant axis overrides, matching `hvgl_composite_overrides_ranges`).
- **FreeType 2.15 `VARC` axis-count requirement**:
  - Unlike HarfBuzz, FreeType 2.15 requires `fvar.axisCount`, `avar.axisCount`, and `HVAR`/`VVAR`/`MVAR` `VariationRegionList.axisCount` to match `gvar.axisCount` when `VARC` leaf shapes use private local axes (`gvar.axisCount = 3 + 82 = 85` for `PingFangUI.ttc`). Leaving `fvar` at 3 axes causes FreeType 2.15 to misindex private axis values and corrupt strokes globally.
  - `hvgl2ot`'s `VARC` backend extends each unique `fvar` table (preserving the 4 distinct `fvar` and 6 distinct `avar` tables across the 32 subfonts in `PingFangUI.ttc`) with `HIDDEN_AXIS` (`flags = 1`, range `-1..0..1`) private axes, appends identity `avar` `SegmentMaps`, and pads `HVAR`/`VVAR`/`MVAR` `VariationRegionList` regions with zeroed neutral axes.
  - **Known FreeType 2.15.0 quirk**: on `VARC` fonts with extended axes, `FT_Load_Glyph` can miscompute `horiAdvance` on some glyphs even though `FT_Outline_Get_CBox` and HarfBuzz `hb_font_get_glyph_h_advance` match the original `HVAR` table exactly.
- **Cross-verification against `hmtx.lsb` & `libhvf` CFF/glyf behavior**:
  - Default evaluated `xMin` matches `PingFangUI.ttc` `hmtx` `lsb`: `(` (`gid=6`, `xMin=43, lsb=43`), `)` (`gid=7`, `45`), `S` (`gid=11`, `30`), `中` (`gid=183`, `96`), `永` (`gid=2017`, `34`).
  - **Key finding for `gvar` fitting**: Due to `BlendType == 0/2` chord interpolation/projection, `avar` mapping vs tree-propagated local axes, and non-linear screw-motion rotations, 6-peak axial `gvar` alone incurs up to `~28.5` font units error on 1D midpoints and `~53.9` units on 2D corners; adaptive 1D intermediate tuple refinement reduces midpoint error to `< 1.0` font unit in `~3–4` tuples along the active half-axis.
