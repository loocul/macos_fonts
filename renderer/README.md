# macos-font-render-linux (`libft_macsmooth.so`)

`LD_PRELOAD` port of macOS 27 (`26B7131`, `arm64e`) font rendering Layer 1 (`'opsz'` optical size binding) and Layer 2 (`CoreGraphics` / `libRIP` no-hinting outline dilation / Font Smoothing) for Fedora Linux, without rebuilding or modifying system `freetype` or `harfbuzz` packages.

For scope, phase status, acceptance criteria, and open work, see [`docs/spec.md`](docs/spec.md). For implementation design, see [`docs/design/layer2-smoothing.md`](docs/design/layer2-smoothing.md) and [`docs/design/layer1-typography.md`](docs/design/layer1-typography.md). For reverse-engineering notes, symbol addresses, toolkit probe details, and Layer 3 alpha-blending parameters, see [`docs/re-findings.md`](docs/re-findings.md).

This project is the `renderer/` component of the `macos_fonts` workspace. Shared fonts, the macOS rootfs, and Fontconfig live under `../data/` and `../configs/`. Cross-project knowledge is indexed in [../docs/README.md](../docs/README.md); agent rules are in [AGENTS.md](AGENTS.md).

A separate diagnostic preload library, `l1_probe`, is documented in [tools/l1_probe/README.md](tools/l1_probe/README.md).

The standalone offline `hvgl -> OpenType` compiler lives in the workspace-level [tools/hvgl2ot/](../tools/hvgl2ot/) Meson project.

## Overview

- **Layer 2**: applies macOS-style no-hinting outline dilation and FIR filtering, preserves glyph advances, and follows XDG Portal light/dark/high-contrast state. See the [Layer 2 design](docs/design/layer2-smoothing.md).
- **Layer 1**: binds variable-font `opsz` to logical `pt`, supports optional normalized `GRAD`, and guards synthetic bold on variable/already-bold faces. See the [Layer 1 design](docs/design/layer1-typography.md).
- **Diagnostics and tools**: `l1_probe` (see above) and the workspace-level [hvgl2ot](../tools/hvgl2ot/) project are separate from the installed library.

## Build & Install

### Prerequisites (Fedora)

```bash
sudo dnf install meson gcc pkg-config freetype-devel harfbuzz-devel
```

### Build & Install (`x86_64`)

```bash
meson setup build --prefix=/usr/local --libdir=lib64
meson compile -C build
sudo meson install -C build
```

This installs `/usr/local/lib64/libft_macsmooth.so`.

### Optional 32-bit Multilib (`i686`, for Wine / Steam with `$LIB`)

If you run 32-bit applications with `LD_PRELOAD="/usr/local/\$LIB/libft_macsmooth.so"`, also install 32-bit development packages (`glibc-devel.i686 freetype-devel.i686`) and build a separate 32-bit Meson directory into `/usr/local/lib`. Note that `$LIB` expands to `lib64` or `lib` depending on the dynamic linker architecture.

## Verification & Visual Comparison

Run the C unit test suite (reentrancy, advance invariance & exclusions, multithreading, and Layer 1 `'opsz'` binding):

```bash
meson test -C build --print-errorlogs -v
```

Tests resolve shared assets through `-Dfont_root` (default `../data/macos-rootfs`, relative to this project). Override it with `meson configure build -Dfont_root=/absolute/path/to/macos-rootfs` when the data lives elsewhere. `tests/render_compare.py` honors `MACSMOOTH_FONT_ROOT` and otherwise uses the same default.

Generate a side-by-side bitmap comparison (stock FreeType vs `libft_macsmooth.so`) at `build/render_compare.png`:

```bash
python3 tests/render_compare.py
```

## Runtime Configuration (`MACSMOOTH_*`)

This table is the canonical runtime reference; [spec](docs/spec.md) and the design docs link here.

| Variable | Default | Range / Values | Description |
| :--- | :--- | :--- | :--- |
| `MACSMOOTH_ENABLE` | `1` | `0`/`1`, `true`/`false` | Master runtime kill-switch (`0` disables both Layer 1 `opsz` and Layer 2 dilation for quick A/B comparison). |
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
| `MACSMOOTH_GRADE` | `0.0` | `-1.0..1.0` | Base normalized `'GRAD'` optical grade offset relative to axis default (`0.0` keeps font default; positive thickens without changing advances). |
| `MACSMOOTH_DARK_GRADE` | `0.0` | `-1.0..1.0` | Additional normalized `'GRAD'` offset applied in Dark Mode (`color-scheme=1`). |
| `MACSMOOTH_HIGH_CONTRAST_GRADE` | `0.25` | `-1.0..1.0` | Additional normalized `'GRAD'` offset applied when desktop High Contrast (`contrast=1`) is enabled. |
| `MACSMOOTH_THEME_SYNC` | `1` | `0`/`1` | Poll XDG Desktop Portal `org.freedesktop.appearance` (`color-scheme`, `contrast`) dynamically via `libsystemd.so.0`. |
| `MACSMOOTH_THEME` | `auto` | `auto`/`light`/`dark` | Override detected desktop color scheme (`auto` tracks Portal D-Bus). |
| `MACSMOOTH_CONTRAST` | `auto` | `auto`/`normal`/`high` | Override detected desktop contrast preference (`auto` tracks Portal D-Bus). |
| `MACSMOOTH_NO_SYNTH_BOLD` | `auto` | `auto`/`1`/`0` | Suppress `FT_GlyphSlot_Embolden`: `auto` blocks variable `'wght'` & `Bold` faces (keeps static regular fallback); `1` blocks all; `0` allows all. |
| `MACSMOOTH_EXCLUDE` | *(empty)* | Comma-separated substrings | Additional case-insensitive font family substrings to skip from Layer 2 outline dilation (appended to built-in `LastResort`, icon, Nerd Font Symbols, and Emoji exclusions). |
| `MACSMOOTH_DEBUG` | `0` | `0`/`1` | Log detected face metadata, CFF double-darkening skips, `'opsz'`/`'GRAD'`, and Portal appearance changes to `stderr`. |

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

macOS CoreText positions glyphs with fractional subpixel horizontal advances rather than snapping advances to integer pixel boundaries. On Fedora 45 (`gtk4-4.24.2`, `cairo-1.18.6`, `qt6-qtbase-6.12.1`, `firefox-162.0`):

- **Fontconfig prerequisite (`hintnone`)**: Ensure your active Fontconfig (`10-rendering-hidpi.conf`) resolves `hinting=false` and `hintstyle=hintnone` (overriding `/etc/fonts/conf.d/10-hinting-slight.conf`). Neither `fontconfig` nor `cairo` has a `hintmetrics` FcPattern key; toolkits derive metrics hinting from `hintstyle` or toolkit settings.
- **GTK4 / Cairo / Pango**: `gtk-hint-font-metrics = 0` (GTK4 default) sets `CAIRO_HINT_METRICS_OFF` and `pango_context_set_round_glyph_positions(ctx, FALSE)`, yielding fractional subpixel layout advances.
- **Qt6**: `QFontEngineFT` enables fractional subpixel horizontal positioning automatically when Fontconfig resolves `hinting=false` + `hintstyle=hintnone` (`QFont::PreferNoHinting`).
- **Firefox**: System FreeType respects Fontconfig `hintnone`; Layer 3 gamma/contrast uses `gfx.font_rendering.freetype.gamma` and `gfx.font_rendering.freetype.enhanced_contrast` in `about:config`.
- **Synthesized bold**: In addition to `QT_NO_SYNTHESIZED_BOLD="1"`, `libft_macsmooth.so` hooks `FT_GlyphSlot_Embolden` (`MACSMOOTH_NO_SYNTH_BOLD=auto`) across GTK4/Cairo, Qt6, and Firefox so variable `'wght'` and already-bold faces are never double-smeared.

## Layer 3 Compositor Settings

`libft_macsmooth.so` intentionally does **not** distort FreeType coverage alpha bitmaps to fake dark-mode/light-mode contrast (Layer 3). As documented in [`docs/re-findings.md`](docs/re-findings.md), macOS performs physical gamma-corrected alpha blending (`gamma = 2.0`) in the compositor. Configure your applications directly:

- **Ghostty**: `alpha-blending = linear-corrected`
- **Kitty**: `text_composition_strategy = platform` (or `2.0 0`)
- **Firefox**: Set `gfx.font_rendering.cleartype_params.gamma` (`2000` / gamma `2.0`) and related ClearType/Skia contrast preferences in `about:config` where applicable.

## Known `LD_PRELOAD` Boundaries

- **Supported**: Dynamically linked applications using system `libfreetype.so.6`, including **Qt6/KDE**, **GTK3/GTK4**, **Fedora `firefox`** (system FreeType), **Ghostty**, **Kitty**, and **Alacritty**.
- **Not covered by global `LD_PRELOAD`**: Statically linked FreeType binaries (such as official **Google Chrome** builds and some bundled Electron apps) and isolated **Flatpak** sandboxes (unless explicitly exposed and injected inside the sandbox).
- Use `MACSMOOTH_ENABLE=0 <app>` to compare stock FreeType rendering against `libft_macsmooth.so` at any time.
