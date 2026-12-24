# macos-font-render-linux (`libft_macsmooth.so`)

**English** | [简体中文](README.zh-CN.md)

`LD_PRELOAD` port of macOS 27 (`26B7131`, `arm64e`) font rendering Layer 1 (`'opsz'` optical size, `'GRAD'`, `'YAXS'`, and synthetic-bold guarding) and Layer 2 (`CoreGraphics` / `libRIP` no-hinting outline dilation / Font Smoothing) for Fedora Linux, without rebuilding or modifying system `freetype` or `harfbuzz` packages.

For scope, phase status, acceptance criteria, and open work, see [`docs/spec.md`](docs/spec.md). For implementation design, see [`docs/design/layer2-smoothing.md`](docs/design/layer2-smoothing.md), [`docs/design/layer1-typography.md`](docs/design/layer1-typography.md), and [`docs/design/layer3-compositing.md`](docs/design/layer3-compositing.md). For reverse-engineering notes, symbol addresses, toolkit probe details, and Layer 3 alpha-blending parameters, see [`docs/re-findings.md`](docs/re-findings.md).

This project is the `renderer/` component of the `macos_fonts` repository. Optional locally extracted assets live under `../data/` (not bundled in Git), and Fontconfig / Layer 3 presets live under `../configs/`. Cross-project documentation is indexed in [../docs/README.md](../docs/README.md).

A separate diagnostic preload library, `l1_probe`, is documented in [tools/l1_probe/README.md](tools/l1_probe/README.md).

The standalone offline `hvgl -> OpenType` compiler lives in the workspace-level [tools/hvgl2ot/](../tools/hvgl2ot/README.md) Meson project.

## Overview

- **Layer 2**: applies macOS-style no-hinting outline dilation and FIR filtering, preserves glyph advances, and follows XDG Portal light/dark/high-contrast state. See the [Layer 2 design](docs/design/layer2-smoothing.md).
- **Layer 1**: binds variable-font `opsz` to logical `pt`, supports optional normalized `GRAD`, auto-interpolates hidden `YAXS` from `fvar` named instances for Pango/GTK4, and guards synthetic bold on variable/already-bold faces. See the [Layer 1 design](docs/design/layer1-typography.md).
- **Diagnostics and tools**: `l1_probe` (see above) and the workspace-level [hvgl2ot](../tools/hvgl2ot/README.md) project are separate from the installed library.

## Build & Install

### Prerequisites (Fedora)

```bash
sudo dnf install meson gcc pkg-config freetype-devel harfbuzz-devel
```

### Build & Install (`x86_64`)

From `renderer/`:

```bash
meson setup build --prefix=/usr/local --libdir=lib64
meson compile -C build
sudo meson install -C build
```

This installs `/usr/local/lib64/libft_macsmooth.so`.

### Optional 32-bit Multilib (`i686`, for Wine / Steam with `$LIB`)

If you run 32-bit applications with `LD_PRELOAD="/usr/local/\$LIB/libft_macsmooth.so"`, also install 32-bit development packages (`glibc-devel.i686 freetype-devel.i686`) and build a separate 32-bit Meson directory into `/usr/local/lib`. Note that `$LIB` expands to `lib64` or `lib` depending on the dynamic linker architecture.

## Verification & Visual Comparison

Run the 8 C unit/integration test targets from `renderer/` (`unit_standalone`, `reentrancy`, `advance_and_exclusions`, `threads`, `opsz`, `fidelity`, `l1_refinements`, and `vkernel_and_theme`):

```bash
meson test -C build --print-errorlogs -v
```

Tests resolve shared assets through `-Dfont_root` (default `../data/macos-rootfs`, relative to this project). Override it with `meson configure build -Dfont_root=/absolute/path/to/macos-rootfs` when the data lives elsewhere. `tests/render_compare.py` honors `MACSMOOTH_FONT_ROOT` and otherwise uses the same default.

Generate side-by-side bitmap comparisons from `renderer/` (stock FreeType vs `libft_macsmooth.so` at `build/render_compare.png`, or Layer 3 compositing comparison at `build/render_compare_l3.png`):

```bash
python3 tests/render_compare.py
python3 tests/render_compare.py --layer3
```

## Runtime Configuration (`MACSMOOTH_*`)

This table is the canonical runtime reference; [spec](docs/spec.md) and the design docs link here.

| Variable | Default | Range / Values | Description |
| :--- | :--- | :--- | :--- |
| `MACSMOOTH_ENABLE` | `1` | `0`/`1`, `true`/`false` | Master runtime kill-switch (`0` disables all Layer 1 (`'opsz'`/`'GRAD'`/`'YAXS'`/synthetic-bold guard) and Layer 2 hooks for quick A/B comparison). |
| `MACSMOOTH_LEVEL` | `2` | `0..5` or alias | Light/default `AppleFontSmoothing` preset (`0`/`off`, `1`/`light`, `2`/`medium` macOS default, `3`/`strong`, `4`/`subtle` `0x50`, `5`/`gray` `0x100`). |
| `MACSMOOTH_DARK_LEVEL` | `1` | `0..5` or alias | Dilation preset used automatically when XDG Portal `color-scheme` is Dark (`1`). |
| `MACSMOOTH_STRENGTH` | `1.0` | `0.0..4.0` | Final dilation strength multiplier after the `0.3 px` cap (`auto` falls back to `1.0`). |
| `MACSMOOTH_SCALE` | `1.0` | `0.25..4.0` | Multiplier applied to effective `ppem` before computing dilation (`auto` falls back to `1.0`). |
| `MACSMOOTH_CENTER_X` | `1` | `0`/`1` | Translates dilated outline by `-x_strength / 2` to keep stems centered within the unchanged advance width. |
| `MACSMOOTH_ONLY_HINTNONE` | `1` | `0`/`1` | Only dilate when `FT_LOAD_NO_HINTING` is active (`1` preserves any deliberately hinted faces). |
| `MACSMOOTH_DILATOR` | `cg` | `cg`/`ft` | Outline dilation engine: CoreGraphics-style monotonic extrema-splitting dilator with miter-capped/bevel joins (`cg`) or legacy `FT_Outline_EmboldenXY` (`ft`). |
| `MACSMOOTH_FIR` | `1` | `0`/`1` | Apply CoreGraphics FIR filter on dilated grayscale outline renders. |
| `MACSMOOTH_VFIR` | `1` | `0`/`1` | Apply CoreGraphics 4x vertical `_vKernel` FIR pass alongside 19-tap horizontal `_mKernel` (requires `MACSMOOTH_FIR=1`). |
| `MACSMOOTH_OPSZ` | `1` | `0`/`1` | Enable automatic Layer 1 `'opsz'` optical size binding on variable fonts (`0` disables `opsz` while keeping Layer 2). |
| `MACSMOOTH_YAXS` | `1` | `0`/`1` | Auto-interpolate hidden `'YAXS'` from `fvar` named instances when callers drive `'wght'` directly with default `'YAXS'` (e.g., Pango/GTK4 on `SFNSItalic.ttf` / `SFNSMono*.ttf`); named instances and explicit `'YAXS'` are always preserved. |
| `MACSMOOTH_GRADE` | `0.0` | `-1.0..1.0` | Base normalized `'GRAD'` optical grade offset relative to axis default (`0.0` keeps font default; positive thickens without changing advances). |
| `MACSMOOTH_DARK_GRADE` | `0.0` | `-1.0..1.0` | Additional normalized `'GRAD'` offset applied in Dark Mode (`color-scheme=1`). |
| `MACSMOOTH_HIGH_CONTRAST_GRADE` | `0.25` | `-1.0..1.0` | Additional normalized `'GRAD'` offset applied when desktop High Contrast (`contrast=1`) is enabled. |
| `MACSMOOTH_THEME_SYNC` | `1` | `0`/`1` | Poll XDG Desktop Portal `org.freedesktop.appearance` (`color-scheme`, `contrast`) dynamically via `libsystemd.so.0`. |
| `MACSMOOTH_THEME` | `auto` | `auto`/`light`/`dark` | Override detected desktop color scheme (`auto` tracks Portal D-Bus). |
| `MACSMOOTH_CONTRAST` | `auto` | `auto`/`normal`/`high` | Override detected desktop contrast preference (`auto` tracks Portal D-Bus). |
| `MACSMOOTH_NO_SYNTH_BOLD` | `auto` | `auto`/`1`/`0` | Suppress `FT_GlyphSlot_Embolden`: `auto` blocks variable `'wght'` & `Bold` faces (keeps static regular fallback); `1` blocks all; `0` allows all. |
| `MACSMOOTH_EXCLUDE` | *(empty)* | Comma-separated substrings | Additional case-insensitive font family substrings to skip from Layer 2 outline dilation (appended to built-in `LastResort`, icon, Nerd Font Symbols, and Emoji exclusions). |
| `MACSMOOTH_DEBUG` | `0` | `0`/`1` | Log detected face metadata, CFF double-darkening skips, `'opsz'`/`'GRAD'`/`'YAXS'`, and Portal appearance changes to `stderr`. |

## Niri KDL Configuration

Add to your Niri config (`~/.config/niri/config.kdl`):

```kdl
environment {
    QT_NO_SYNTHESIZED_BOLD "1"
    FREETYPE_PROPERTIES "cff:no-stem-darkening=1"
    MACSMOOTH_ENABLE "1"
    MACSMOOTH_LEVEL "2"
    MACSMOOTH_OPSZ "1"
    LD_PRELOAD "/usr/local/lib64/libft_macsmooth.so"
}
```

## Subpixel Horizontal Positioning & `hintmetrics=off` Toolkit Notes

macOS CoreText positions glyphs with fractional subpixel horizontal advances rather than snapping advances to integer pixel boundaries. Toolkit behavior (verified on Fedora 45 and tracked against current host packages in [../docs/overview/environment.md](../docs/overview/environment.md)):

- **Fontconfig prerequisite (`hintnone`)**: Ensure your active Fontconfig (`10-rendering-hidpi.conf`) resolves `hinting=false` and `hintstyle=hintnone` (overriding `/etc/fonts/conf.d/10-hinting-slight.conf`). Neither `fontconfig` nor `cairo` has a `hintmetrics` FcPattern key; toolkits derive metrics hinting from `hintstyle` or toolkit settings.
- **GTK4 / Cairo / Pango**: `gtk-hint-font-metrics = 0` (GTK4 default) sets `CAIRO_HINT_METRICS_OFF` and `pango_context_set_round_glyph_positions(ctx, FALSE)`, yielding fractional subpixel layout advances.
- **Qt6**: `QFontEngineFT` enables fractional subpixel horizontal positioning automatically when Fontconfig resolves `hinting=false` + `hintstyle=hintnone` (`QFont::PreferNoHinting`).
- **Firefox**: System FreeType respects Fontconfig `hintnone`; Layer 3 gamma/contrast uses `gfx.font_rendering.freetype.gamma` and `gfx.font_rendering.freetype.enhanced_contrast` in `about:config`.
- **Synthesized bold**: In addition to `QT_NO_SYNTHESIZED_BOLD="1"`, `libft_macsmooth.so` hooks `FT_GlyphSlot_Embolden` (`MACSMOOTH_NO_SYNTH_BOLD=auto`) across GTK4/Cairo, Qt6, and Firefox so variable `'wght'` and already-bold faces are never double-smeared.

## Layer 3 Compositor Settings

`libft_macsmooth.so` intentionally does **not** distort FreeType coverage alpha bitmaps to fake dark-mode/light-mode contrast (Layer 3). Ready-to-use presets for Firefox (`gfx.font_rendering.freetype.gamma = 2000`, `enhanced_contrast = 0`), Kitty (`text_composition_strategy 1.0 0`), Ghostty (`alpha-blending = linear-corrected`), and GTK4 (`gtk-hint-font-metrics=0`) live in [`../configs/layer3/README.md`](../configs/layer3/README.md). For design rationale, macOS 27 `QuartzCore`/Metal evidence, and Qt6/GTK4 limits, see [`docs/design/layer3-compositing.md`](docs/design/layer3-compositing.md) and [`docs/re-findings.md`](docs/re-findings.md) (RE-2, RE-9).

## Known `LD_PRELOAD` Boundaries

- **Supported**: Dynamically linked applications using system `libfreetype.so.6`, including **Qt6/KDE**, **GTK3/GTK4**, **Fedora `firefox`** (system FreeType), **Ghostty**, **Kitty**, and **Alacritty**.
- **Not covered by global `LD_PRELOAD`**: Statically linked FreeType binaries (such as official **Google Chrome** builds and some bundled Electron apps) and isolated **Flatpak** sandboxes (unless explicitly exposed and injected inside the sandbox).
- Use `MACSMOOTH_ENABLE=0 <app>` to compare stock FreeType rendering against `libft_macsmooth.so` at any time.
