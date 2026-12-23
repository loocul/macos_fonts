# Renderer Specification — macOS 27 Font Rendering on Linux

- **Target OS**: Fedora Linux (`fc45`, `x86_64`, Wayland / Niri), display **189.4 PPI HiDPI**
- **Reference target**: macOS 27 (`26B7131`, `arm64e`)
- **Delivery mechanism**: non-invasive `LD_PRELOAD` shared library (`libft_macsmooth.so`); no rebuild of system `freetype` or `harfbuzz`
- **Status**: Phase 0–3 complete and verified; acceptance evidence is in §3, open work in §4

> Filesystem paths in code are relative to `renderer/`. Markdown links are relative to this file.

## 1. Scope & Source of Truth

`renderer/` implements the macOS Layer 1 (optical typography) and Layer 2 (no-hinting outline dilation / Font Smoothing) port for Linux. It also owns the `l1_probe` diagnostic preload. The offline `hvgl -> OpenType` compiler is a separate top-level project at `../tools/hvgl2ot/`.

The four-layer model and platform boundaries are documented in the [four-layer model](../../docs/rendering/four-layer-model.md). This specification records renderer-specific scope, phase status, acceptance criteria, and open work; it links to the canonical sources instead of duplicating them.

| Topic | Canonical source |
|---|---|
| Usage, build, install, runtime configuration | [renderer README](../README.md) |
| Host/tool versions and external asset paths | [environment baseline](../../docs/overview/environment.md) |
| macOS asset extraction | [rootfs/OTA](../../docs/extraction/rootfs-ota.md), [Cryptex/fallback chain](../../docs/extraction/cryptex-coretext-fallback.md), [MobileAsset](../../docs/extraction/mobileasset-font8.md) |
| HiDPI benchmarks | [FreeType/Fontconfig measurements](../../docs/rendering/hidpi-benchmarks.md) |
| Layer 2 implementation design | [Layer 2 design](design/layer2-smoothing.md) |
| Layer 1 implementation design | [Layer 1 design](design/layer1-typography.md) |
| Layer 3 compositing & toolkit audit | [Layer 3 design](design/layer3-compositing.md) and [Layer 3 presets](../../configs/layer3/README.md) |
| Reverse-engineering evidence | [renderer re-findings](re-findings.md) and [HVF/HVGL findings](../../tools/hvgl2ot/docs/re-findings.md) |
| Fontconfig | [Fontconfig configuration](../../configs/fontconfig/README.md) |
| Apple private tables, non-standard axes & hook boundaries | [OpenType audit](../../docs/fonts/opentype-audit.md) |
| Workspace knowledge base and data inventory | [knowledge base](../../docs/README.md), [workspace README](../../README.md), [data manifests](../../data/fonts/manifests/README.md) |

## 2. Phase Status

| Phase | Scope | State | Design / evidence |
|---|---|---|---|
| 0 | Environment setup and macOS asset preparation | Done | [environment](../../docs/overview/environment.md), [extraction](../../docs/extraction/rootfs-ota.md) |
| 1 | Reverse engineering of CoreGraphics / CoreText / AppKit layers | Done | [re-findings](re-findings.md) |
| 2 | Layer 2 FreeType hook: dilation, FIR, theme sync | Done | [Layer 2 design](design/layer2-smoothing.md) |
| 3 | Layer 1 diagnosis and implementation: `opsz`, `GRAD`, `YAXS`, synthetic bold, `trak` decision | Done | [Layer 1 design](design/layer1-typography.md), [`l1_probe`](../tools/l1_probe/README.md) |
| Tool | Offline `hvgl` compiler | Done | [hvgl2ot findings](../../tools/hvgl2ot/docs/re-findings.md) |

Implementation details were moved to the design documents so this file remains the stable contract.

## 3. Acceptance Criteria & Verification Status

1. **RE evidence complete**: **Verified** — formulas, constants, and thresholds cite exact macOS 27 binaries, symbols, and addresses in [re-findings](re-findings.md) (and the [HVF/HVGL findings](../../tools/hvgl2ot/docs/re-findings.md) for `libhvf.dylib`).
2. **Unit and invariant tests pass**: **Verified (8/8 PASS)** in the standard GCC build, Clang ASan + UBSan, and Clang TSan configurations. Run `meson test -C build --print-errorlogs -v` from `renderer/`; sanitizer flags are in the [environment baseline](../../docs/overview/environment.md). Coverage includes:
   - `unit_standalone`: in-memory synthetic TTF tests for config/dilation, outline geometry, FIR rendering, face reference/charmap regressions, variable axis mapping, and `YAXS` table interpolation.
   - `reentrancy`: identical bitmaps across `FT_Load_Char(RENDER)`, `FT_Load_Glyph(RENDER)`, and split `FT_Load_Glyph` + `FT_Render_Glyph`.
   - `advance_and_exclusions`: `adv_diff=0` for `SFNS.ttf`, `NewYork.ttf`, `Menlo.ttc`, and `SF-Mono-Regular.otf`; `pixel_diffs=0` for the `cff:no-stem-darkening=0` skip, `SFNS.ttf` PUA, `Apple Color Emoji.ttc`, and `LastResort.otf`.
   - `threads`: 8-thread × 300-iteration concurrent glyph loading and eviction stress test.
   - `opsz`: 10/10 cases pass (`16@72dpi` / `48@72dpi` 96-DPI scaling, `dpi=0` handling, ignored pixel-size and `2048@72dpi` probes, `24@192dpi` / `FT_Request_Size`, preserved `wght=700`, caller `opsz=42.0` and explicit default reset, `coords=NULL`/`blend=NULL` reset, `MACSMOOTH_OPSZ=0`, `FT_Set_Named_Instance` default/instance-0 reset, and multi-script `SFArabic.ttf`/`SFIndia.ttc`).
   - `fidelity`: monotonic dilator zero miter overshoot (`FT_Outline_Check == 0`), 4x4 `_mKernel` + `_vKernel` FIR parity, `FT_Set_Transform` scale/rotation/shear/reset/ignore, and Layer 2 edge cases (`4 px`, `1024/1025 px` + transformed L1 span cutoff, fractional subpixel `delta`, reflection, and `FT_LOAD_VERTICAL_LAYOUT` 6-field advance invariance).
   - `l1_refinements`: `MACSMOOTH_GRADE` (`SFNS.ttf`, `NewYork.ttf`, `SFNSRounded.ttf`, override/reset/clamp, and `FT_Set_Named_Instance` weight/explicit-grade/reset handling), `MACSMOOTH_NO_SYNTH_BOLD` (`auto`/`1`/`0` across `SFNS.ttf` and `Menlo.ttc` Regular/Bold), `MACSMOOTH_YAXS` (`SFNSItalic.ttf` / `SFNSMono.ttf` Pango-style reused-face interpolation, Qt6 named-instance open preservation, explicit/blend overrides, `MACSMOOTH_YAXS=0`, and advance invariance), and subpixel fractional advance invariance.
   - `vkernel_and_theme`: 4x4 `_vKernel` FIR, Light/Dark/Subtle/Off polarity progression, High Contrast `'GRAD'` boost, live XDG Portal D-Bus query, broken-bus fallback, and `fork()` safety.
3. **Visual and quantitative parity**: **Verified** — `python3 tests/render_compare.py` generates `build/render_compare.png` for `OFF`, `L1`, `L2`, and `L3` at 20/26/30/34 px across `SFNS.ttf`, `NewYork.ttf`, `Menlo.ttc`, and `SF-Mono.otf` (max advance difference 0), and `python3 tests/render_compare.py --layer3` generates `build/render_compare_l3.png` comparing `srgb_naive`, `quartzcore_lut`, `cg_gamma2`, and `iec_srgb_linear` across `SFNS.ttf` and `Menlo.ttc`.
4. **Deployment readiness**: **Verified** — `DESTDIR` staging install writes `/usr/local/lib64/libft_macsmooth.so`; the [README](../README.md) documents build/install, Niri KDL environment settings, 32-bit `$LIB` guidance, and `LD_PRELOAD` boundaries.
5. **Real application visual check**: Ready for desktop A/B evaluation (`MACSMOOTH_ENABLE=0` vs `1`) across Qt6, GTK4, Firefox, and Kitty/Ghostty after `sudo meson install -C build`.
6. **Offline `hvgl` compiler**: **Verified (4/4 PASS)** under `meson test -C ../tools/hvgl2ot/build`, including GCC and Clang ASan+UBSan; synthetic in-memory end-to-end tests plus real-font validation, and end-to-end on the 47,102-glyph / 32-subfont `PingFangUI.ttc` with both `glyf` and `VARC` output.

## 4. Future Work & Open Backlog

### Core Open Backlog (Parity & Coverage)

1. **Layer 3 — Toolkit/compositor runtime coverage (RE `100%`, presets shipped; upstream C++ toolkits open)**: `CoreGraphics` CPU `_argb32_mark_constdeep` (`gamma = 2.0`), `QuartzCore` Metal (`buffer_image_blit_frag_lph`, `GammaLUTs` IEC 61966-2-1 LUTs, and 32-entry `black_on_white_map`/`white_on_black_map` `g = 1.666`), and Fedora 45 toolkit behavior are documented in [Layer 3 design](design/layer3-compositing.md) and [re-findings](re-findings.md) (RE-9), with app-level presets shipped in [configs/layer3](../../configs/layer3/README.md) (`Firefox`, `Kitty`, `Ghostty`, `GTK4`). Remaining gaps are upstream toolkit limits outside config knobs: Qt 6 (`libQt6Gui.so.6`) restricts `FontSmoothingGamma` to `CFF` fonts without `no-stem-darkening`, and GTK4 SDR GPU text renders directly in `srgb`.
2. **Runtime coverage boundaries**: 32-bit multilib (`i686`) `$LIB` build (Wine/Steam), Flatpak sandbox injection, and static FreeType binaries (official Google Chrome, bundled Electron apps) remain outside default `LD_PRELOAD` injection.

### Functional Roadmap Extensions

1. **Per-app / per-font rule overrides**: lightweight rule file (for example `~/.config/macsmooth/rules.conf`, matched on `/proc/self/comm` and `face->family_name`) for per-process enable/disable, `MACSMOOTH_LEVEL`, and `MACSMOOTH_GRADE` tuning without per-app wrapper scripts.
2. **Self-hosted `hvgl2ot` `PingFangUI.ttc` pipeline & `VARC` tracking**: validate [hvgl2ot](../../tools/hvgl2ot/docs/re-findings.md) output from macOS 27 OTA against the external converted `PingFangUI.ttc` (outlines, vertical metrics, `wght`/`wdth`/`HGHT`) to remove external conversion dependency, and track FreeType 2.15+ / HarfBuzz native `VARC` rendering support.
3. **Packaging & lifecycle tooling**: Fedora RPM `.spec` building both `x86_64` and `i686` (`$LIB`) artifacts plus a minimal toggle CLI for clean `dnf` install/upgrade/uninstall and Niri/`environment.d`/Fontconfig switching.

### Non-Functional & Peripheral Expansion Directions

Work outside core renderer functionality (benchmarks, ecosystem audits, and upstream hygiene):

1. **macOS 27 ground-truth visual regression**: collect reference macOS 27 PNG captures (`SFNS`, `PingFangUI`, `NewYork`, `Menlo` at 11–18 pt @ 2x, light/dark) for automated SSIM, ink-delta, and edge-contrast calibration.
2. **Hot-path performance microbenchmarks & optimization**: add `bench_glyph_load` measuring 4×4 FIR, monotonic outline dilator, and `g_cache_mu` contention under heavy scrolling/terminal throughput; evaluate SSE2/AVX2 FIR vectorization or sharded locking if bottlenecked.
3. **Mixed-DPI & fractional-scaling boundary validation**: test `derive_logical_pt` and `'opsz'` behavior across multi-monitor Wayland/Niri mixed-scale setups (for example 1.0x + 1.5x/2.0x) and dynamic cross-display moves.
4. **Automated Fontconfig & `l1_probe` ecosystem audits**: script the [Fontconfig](../../configs/fontconfig/README.md) invariant checks (`fc-match` language routing, `.LastResort` sinking, `Apple Color Emoji` `embeddedbitmap=true`) and expand [`l1_probe`](../tools/l1_probe/README.md) profiling to additional desktop apps (Ghostty, Zed, VS Code, LibreOffice, Alacritty, `SFIndia.ttc` CFF2).
5. **Upstream toolkit contributions**: distill minimal reproducers/patches for Qt6 `'opsz'` dropping and GTK4/GSK linear text blending to reduce long-term `LD_PRELOAD` reliance.

*(Layer 1 `CoreText` RE & implementation — `opsz`, `trak`, `GRAD`, `YAXS`, `WDTH`/`HGHT` 8-framework audit, synthetic bold, `FT_Set_Named_Instance`, `TFont::GetTrackingFloor`, `ankr`/`kerx`, `opbd`/`just`, and cross-script metrics/baselines — Layer 2 `CoreGraphics` RE & implementation, and Layer 3 `CoreGraphics`/`QuartzCore` Metal RE + app-level presets are `100%` complete; see [re-findings](re-findings.md) RE-2–RE-10, [Layer 1 design](design/layer1-typography.md), [Layer 2 design](design/layer2-smoothing.md), [Layer 3 design](design/layer3-compositing.md), [OpenType audit](../../docs/fonts/opentype-audit.md) §5, and [configs/layer3](../../configs/layer3/README.md).)*
