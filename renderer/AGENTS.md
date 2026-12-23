# AGENTS.md — renderer rules

> Scope: everything under `renderer/`. Read [../AGENTS.md](../AGENTS.md) and the [knowledge base](../docs/README.md) first.

## 1. Scope & Read Order

`renderer/` ports macOS 27 Layer 1 (optical typography) and Layer 2 (no-hinting outline dilation / Font Smoothing) to Linux as a non-invasive `LD_PRELOAD` library, without rebuilding system `freetype` or `harfbuzz`.

- Design contract, phase status, acceptance, open work: [docs/spec.md](docs/spec.md).
- Implementation designs: [Layer 2](docs/design/layer2-smoothing.md) and [Layer 1](docs/design/layer1-typography.md).
- Usage, build, install, runtime parameters: [README.md](README.md).
- Reverse-engineering evidence: [docs/re-findings.md](docs/re-findings.md) and [../tools/hvgl2ot/docs/re-findings.md](../tools/hvgl2ot/docs/re-findings.md).
- Environment, external tool paths, sanitizer setup: [../docs/overview/environment.md](../docs/overview/environment.md).
- Workspace layout, data rules, and manifests: [../AGENTS.md](../AGENTS.md) and [../data/fonts/manifests/README.md](../data/fonts/manifests/README.md).
- Offline compiler: [../tools/hvgl2ot/](../tools/hvgl2ot/). Toolkit diagnostics: [tools/l1_probe/README.md](tools/l1_probe/README.md).

Update the canonical document listed above rather than adding copies of its facts elsewhere.

## 2. Non-Goals & Compliance Boundaries

- **No runtime `hvgl` decoding inside `libft_macsmooth.so` / FreeType**: Runtime `hvgl` decoding remains out of scope for the `LD_PRELOAD` library. Offline `hvgl` -> OpenType (`glyf+gvar` and ISO OFF Ed. 5 `VARC`) compilation is maintained as an isolated standalone tool under [../tools/hvgl2ot/](../tools/hvgl2ot/) with zero dependency on `libft_macsmooth.so`.
- **No system package rebuilds**: Never rebuild or overwrite Fedora's system `freetype` or `harfbuzz` packages. Everything deploys as `LD_PRELOAD` shared libraries.
- **Do NOT fake Layer 3 inside FreeType**: Layer 3 (linear-space alpha blending and light-on-dark vs dark-on-light gamma/contrast) happens during compositor pixel blending, where FreeType has no foreground/background color. Do **not** distort FreeType coverage alpha bitmaps to fake dark-mode contrast; record compositor-side findings in [docs/re-findings.md](docs/re-findings.md).
- **Hook scope boundary for Apple private tables & non-standard axes**: Do **not** add FreeType/HarfBuzz `LD_PRELOAD` hooks for layout/editor-layer AAT tables (`just`, `opbd`, `bsln`, `lcar`), metadata/special-purpose/legacy tables (`Zapf`, `prop`, `ltag`, `fdsc`, `fmtx`, `xref`, `clas`, `fond`, `strk`, `bgcl`/`cntr`, `cidg`, `bdat`/`bloc`/`bhed`, `FFTM`/`TSIV`/`MTfn`), or UI-driven/internal axes (`HGHT`, `SOFT`, uppercase `WDTH`). **`YAXS`** (`SFNSItalic.ttf` / `SFNSMono*.ttf`) is now implemented via generic `fvar` named-instance interpolation (`MACSMOOTH_YAXS=1`); 8-framework macOS 27 RE confirmed zero hard-coded OS driving logic for `WDTH`, `HGHT`, or `YAXS`. See [docs/re-findings.md](docs/re-findings.md) RE-10, [../docs/fonts/opentype-audit.md](../docs/fonts/opentype-audit.md) §5, and [docs/design/layer1-typography.md](docs/design/layer1-typography.md) §3–§4.

## 3. Reverse-Engineering Workflow

The `ida` MCP server is available (`list_databases`, `use_database`, `list_functions`, `search_strings`, `get_xrefs`, `decompile`, `disassemble`, `get_bytes`, etc.).

1. **Always call `list_databases` first** at the start of an RE session to inspect currently opened IDA databases and grab the target `hash` for `use_database`.
2. If `list_databases` reports no active database, do **not** guess binary internals from memory—ask the user to extract/open the relevant macOS 27 image(s) (`CoreGraphics`, `libRIP.A.dylib` if separate, `CoreText`, `libFontParser.dylib`, `libhvf.dylib`, or future targets such as `QuartzCore`, `AppKit`, `CoreUI`) from `dyld_shared_cache_arm64e` in IDA Pro.
3. Record every verified constant, formula, branch condition, and CTM/scale threshold in [docs/re-findings.md](docs/re-findings.md) (or [../tools/hvgl2ot/docs/re-findings.md](../tools/hvgl2ot/docs/re-findings.md) for `libhvf.dylib`) with:
   - Binary name (`CoreGraphics` / `CoreText` / `libFontParser.dylib` / `libhvf.dylib` / `QuartzCore`),
   - Exact symbol name and address/offset,
   - Concise decompiled logic summary.
4. **Never assume legacy macOS numbers** apply to newer macOS versions without binary verification. Read the current evidence in [docs/re-findings.md](docs/re-findings.md) before extending it; apply the same IDA MCP rigor to the open targets in [docs/spec.md](docs/spec.md) §4.
5. Toolkit-level diagnosis uses `l1_probe`; see [tools/l1_probe/README.md](tools/l1_probe/README.md). It is a separate preload and must not be required by the installed library.

## 4. Engineering Invariants & Guardrails

1. **Re-entrancy safety**: Maintain separate `_Thread_local` re-entrancy guards: `tl_in_hook` around `FT_Load_Glyph`/`FT_Load_Char`/`FT_Render_Glyph` (so `FT_Load_Char` -> `FT_Load_Glyph` and deferred `FT_Render_Glyph` never double-dilate or re-enter), and `tl_in_opsz` around `FT_Set_Char_Size`, `FT_Request_Size`, `FT_Set_Var_Design_Coordinates`, and `FT_Set_Var_Blend_Coordinates`; `FT_GlyphSlot_Embolden` and `FT_Set_Transform` are hooked alongside them.
2. **Thread-safe symbol resolution & no `-lfreetype` link**: Do **not** link `libft_macsmooth.so` against `-lfreetype`. Initialize `real_*` function pointers once via `pthread_once` using `dlsym(RTLD_NEXT, ...)` with a `dlopen("libfreetype.so.6", RTLD_LAZY | RTLD_NOLOAD)` fallback (required when host processes like Python `ctypes` open `libfreetype.so.6` with `RTLD_LOCAL`).
3. **Strip-then-render pattern**: Applications often pass `FT_LOAD_RENDER` to `FT_Load_Glyph`/`FT_Load_Char`. Strip `FT_LOAD_RENDER` before calling the real loader so the slot stays `FT_GLYPH_FORMAT_OUTLINE`, perform outline dilation, then invoke `real_FT_Render_Glyph` using `FT_LOAD_TARGET_MODE(orig_flags)`.
4. **Advance width invariant**: Verified in macOS 27 RE (`_CGFontGetGlyphAdvances`, `TFont::GetAdvancesForGlyphsWithStyleFromCG`) that CoreGraphics dilation never alters `horiAdvance`, `advance.x`, or `linearHoriAdvance` for **any** font (monospace or proportional). Preserve all three advance fields strictly so monospace terminal/editor grids (`Maple Mono NF CN`, `SF Mono`, `Menlo`) and proportional layouts stay exact.
5. **Icon / Emoji / Bitmap / Fallback exclusions**:
   - Skip non-outline glyphs, `FT_LOAD_NO_SCALE`, `FT_LOAD_MONOCHROME`, and color/bitmap Emoji (`FT_HAS_COLOR(face)`).
   - Skip `LastResort` and dedicated icon font families (`Codicon`, `FontAwesome`, `icomoon`, etc., plus user `MACSMOOTH_EXCLUDE`).
   - Skip **Unicode Private Use Area (PUA)** codepoints (`U+E000..U+F8FF`, `U+F0000..U+FFFFD`, `U+100000..U+10FFFD`) even inside text fonts—critical so Nerd Font glyphs embedded in `Maple Mono NF CN` stay crisp while Latin/CJK glyphs in the same font are dilated.
6. **Prevent CFF double-darkening**: Detect `"CFF"` / `"CFF2"` via `FT_Get_Font_Format(face)` and check `FT_Property_Get(lib, "cff", "no-stem-darkening", ...)`. When `no-stem-darkening == 0`, skip `libft_macsmooth.so` dilation to avoid stacking FreeType's built-in CFF darkening; deploy with `FREETYPE_PROPERTIES="cff:no-stem-darkening=1"` for unified macOS dilation across TTF and OTF.
7. **Logical pt vs physical px & FreeType sizing rules (189.4 PPI)**:
   - Layer 2 outline dilation operates in **raster pixel units** (`px`, 26.6 fixed-point).
   - Layer 1 `'opsz'` operates in **typographic logical points (`pt`)**, **NOT** physical pixels. Feeding physical `px` into `'opsz'`/`trak` at 189.4 PPI causes wrong optical masters and spacing.
   - Follow the verified sizing mapping in `derive_logical_pt`:
     - `FT_Request_Size` with `dpi == 0` encodes pixel units (used internally by `FT_Set_Pixel_Sizes`) and **must be skipped** for `'opsz'`.
     - `FT_Set_Char_Size` (`dpi == 0 || dpi == 72`) and `FT_Request_Size` (`dpi == 72`) receive 96-DPI-scaled heights from Qt6/GTK4/Firefox (`logical_pt = (dim / 64.0) * 0.75`).
     - Explicit non-72 DPI (e.g., Kitty `128`/`192`) passes logical `pt` directly (`dim / 64.0`).
     - Unscaled metric probes (`dim / 64.0 >= 500.0`, e.g., `1000`, `2048`) **must be ignored**.
     - Always preserve non-`'opsz'` axes (e.g., `wght`), never clobber caller-explicit `'opsz'` or `FT_Set_Var_Blend_Coordinates`, and resume auto-binding when `coords == NULL` / `num_coords == 0`.
8. **Known `LD_PRELOAD` boundaries**:
   - Covers dynamically linked apps (`Qt6`/KDE, `GTK3`/`GTK4`, Fedora `Firefox`, `Ghostty`, `Kitty`, `Alacritty`).
   - Does **not** affect statically linked FreeType (`Google Chrome` official builds, certain bundled Electron apps) or `Flatpak` sandboxes unless separately injected. Always keep the runtime kill-switch (`MACSMOOTH_ENABLE=0`) and `MACSMOOTH_OPSZ=0` for trivial A/B comparison.
9. **Shared per-`FT_Face` cache discipline & `hvgl2ot` isolation**:
   - [src/filter.c](src/filter.c) maintains a mutex-protected (`g_cache_mu`) 1024-entry LRU cache and per-face `macsmooth_face_live_t` state (which owns dilated outline buffers and `FT_Set_Transform` scale, is freed on `FT_Done_Face`, and never sets `FT_OUTLINE_OWNER`).
   - Keep `filter_init` and `opsz_probed` as independent initialization flags because `FT_Set_Char_Size` typically touches the cache slot before `FT_Load_Glyph` runs.
   - Always perform `FT_Get_MM_Var` / PUA bitset construction **outside** `g_cache_mu` to avoid lock contention or re-entrant lock issues.
   - Keep [../tools/hvgl2ot/](../tools/hvgl2ot/) strictly isolated as a standalone build/tool with zero runtime or build dependency on `libft_macsmooth.so`.

## 5. Verification

From `renderer/`:

```bash
meson compile -C build
meson test -C build --print-errorlogs
```

- Acceptance evidence and the latest verified state live in [docs/spec.md](docs/spec.md) §3. Add tests before claiming new behavior; never weaken the advance, reentrancy, or thread-safety invariants to make a test pass.
- Tests use `../data/macos-rootfs` by default; override with `-Dfont_root=/absolute/path/to/macos-rootfs`.
- Sanitizer builds and `ASAN_OPTIONS` are documented in [../docs/overview/environment.md](../docs/overview/environment.md).
- Do not modify fonts, Fontconfig, or provenance data to make tests pass. If behavior intentionally changes, update the design doc and, when acceptance changes, [docs/spec.md](docs/spec.md).
