# macos_fonts

**English** | [简体中文](README.zh-CN.md)

Code, configurations, offline tools, and technical documentation for reproducing the macOS 27 (`26B7131`, `arm64e`) font rendering experience on a Linux HiDPI desktop, organized around the [Four-Layer Model](docs/rendering/four-layer-model.md):

- **Layer 1 & 2 ([`renderer/`](renderer/README.md) → `libft_macsmooth.so`)**: Non-invasive `LD_PRELOAD` shared library requiring no rebuild of system `freetype` or `harfbuzz`. Implements CoreGraphics / libRIP-style hintless outline dilation and horizontal/vertical FIR filtering, variable-font `opsz` optical sizing, `GRAD` adjustments, `YAXS` named-instance interpolation for Pango/GTK4, synthetic-bold interception, and XDG Desktop Portal dark-mode / high-contrast synchronization.
- **Layer 3 ([`configs/layer3/`](configs/layer3/README.md))**: Non-invasive application-level presets for Firefox, Kitty, Ghostty, and GTK4 handling linear/gamma-aware alpha compositing and fractional metrics.
- **Layer 4 ([`configs/fontconfig/`](configs/fontconfig/README.md))**: Modular Fontconfig configuration targeting 189.4 PPI HiDPI, porting the macOS 27 CoreText fallback chain (`sans-serif`, `serif`, `monospace`, CJK and global scripts, mutually exclusive emoji toggles, and `LastResort` isolation).
- **Offline tool ([`tools/hvgl2ot/`](tools/hvgl2ot/README.md))**: Standalone offline compiler converting Apple private `hvgl` / `hvpm` glyphs (such as stock macOS 27 `PingFangUI.ttc`) into standard OpenType `glyf` + `gvar` or ISO OFF Ed. 5 `VARC` fonts.

> **No font binaries included**: This repository ships only source code, configurations, offline tools, text manifests/fallback dictionaries, and technical documentation. It does **not** include any Apple or third-party font binaries, macOS rootfs, or `dyld_shared_cache`. You can build and use `libft_macsmooth.so`, apply Layer 3 presets, and build `hvgl2ot` directly; to reproduce the full macOS font set or run real-font tests, see "Optional: Bring Your Own macOS Local Assets" below.

## Repository Structure

Only Git-tracked directories are listed below:

```text
macos_fonts/
├── renderer/                           # libft_macsmooth.so source, tests, l1_probe, and design docs
├── configs/
│   ├── fontconfig/                     # Modular Fontconfig configuration (Layer 4)
│   └── layer3/                         # Application-level Layer 3 compositing presets
├── tools/
│   └── hvgl2ot/                        # Standalone offline hvgl -> OpenType compiler
├── docs/                               # Cross-project knowledge base: environment, extraction, audits, model, benchmarks
└── data/
    ├── coretext/                       # CoreText fallback dictionary JSON
    └── fonts/
        └── manifests/                  # Font SHA-256 manifests, archive audits, and migration map
```

## Quick Start

The build commands below run from the repository root (Fedora dependencies: `meson gcc pkg-config freetype-devel`; install `harfbuzz-devel` as well if building the `l1_probe` diagnostic library or enabling `hvgl2ot --verify`).

### 1. Build and install `libft_macsmooth.so`

```bash
meson setup renderer/build renderer --prefix=/usr/local --libdir=lib64
meson compile -C renderer/build
sudo meson install -C renderer/build
```

Test on a single dynamically linked application, and toggle `MACSMOOTH_ENABLE=0` anytime for A/B comparison:

```bash
LD_PRELOAD=/usr/local/lib64/libft_macsmooth.so <app>
MACSMOOTH_ENABLE=0 LD_PRELOAD=/usr/local/lib64/libft_macsmooth.so <app>
```

For the full list of `MACSMOOTH_*` runtime parameters, Niri/Wayland environment variables, and `LD_PRELOAD` boundaries, see [renderer/README.md](renderer/README.md).

### 2. Apply Layer 3 and Layer 4 configurations

- **Layer 3 application presets**: Follow [configs/layer3/README.md](configs/layer3/README.md) to merge into Firefox, Kitty, Ghostty, or GTK4 configs.
- **Layer 4 Fontconfig**: Prepare a local font directory first, then follow [configs/fontconfig/README.md](configs/fontconfig/README.md) to deploy and enable the modules.

### 3. Build the offline compiler `hvgl2ot` (optional)

```bash
meson setup tools/hvgl2ot/build tools/hvgl2ot
meson compile -C tools/hvgl2ot/build
```

See [tools/hvgl2ot/README.md](tools/hvgl2ot/README.md) for CLI usage and differences between the `glyf` and `VARC` backends.

### 4. Run tests

On a fresh clone **without any local macOS fonts**, you can run the standalone unit tests directly:

```bash
meson test -C renderer/build unit_standalone --print-errorlogs
meson test -C tools/hvgl2ot/build synthetic --print-errorlogs
```

Before running the full test suites (which render and parse real fonts), place the macOS rootfs at `data/macos-rootfs/` or pass `-Dfont_root=/path/to/macos-rootfs` during `meson setup` / `meson configure`:

```bash
meson test -C renderer/build --print-errorlogs
meson test -C tools/hvgl2ot/build --print-errorlogs
```

## Optional: Bring Your Own macOS Local Assets

Local assets are needed only in the following cases (and are never committed to Git):

- Deploying the full macOS Fontconfig fallback chain (requires the `data/fonts/catalog/` font set).
- Running integration tests in `renderer/` and `tools/hvgl2ot/` that depend on real macOS fonts.
- Reproducing fallback tables or reverse-engineering findings against a macOS 27 image.

Extraction and verification guides:

- [rootfs / OTA Extraction](docs/extraction/rootfs-ota.md)
- [MobileAsset Full Font Download](docs/extraction/mobileasset-font8.md)
- [Cryptex and CoreText Fallback Reconstruction](docs/extraction/cryptex-coretext-fallback.md)
- [Font Data Manifests and Verification](data/fonts/manifests/README.md)

## Documentation Navigation

- [Four-Layer Model and Porting Boundaries](docs/rendering/four-layer-model.md): Why Layers 1–4 are split this way.
- [Renderer Guide](renderer/README.md): Build, install, `MACSMOOTH_*` options, and toolkit behavior.
- [Renderer Specification](renderer/docs/spec.md): Scope, phase status, acceptance criteria, and backlog.
- Internal design: [Layer 2 Outline Dilation and FIR](renderer/docs/design/layer2-smoothing.md), [Layer 1 Optical Typography](renderer/docs/design/layer1-typography.md), [Layer 3 Compositing Boundary](renderer/docs/design/layer3-compositing.md).
- Configuration guides: [Layer 3 Application Presets](configs/layer3/README.md), [Fontconfig Configuration and Deployment](configs/fontconfig/README.md).
- Offline tool: [`hvgl2ot` Guide](tools/hvgl2ot/README.md).
- Reverse-engineering notes: [Renderer RE Findings](renderer/docs/re-findings.md), [HVF/HVGL RE Findings](tools/hvgl2ot/docs/re-findings.md).
- [Knowledge Base Overview](docs/README.md): Environment baseline, OpenType audit, HiDPI benchmarks, and all cross-references.

## License

First-party source code, build scripts, configurations, and documentation in this repository are licensed under the [MIT License](LICENSE). Licensing boundaries for proprietary fonts, macOS system images, extracted artifacts, and reverse-engineering notes are detailed in [NOTICE](NOTICE).
