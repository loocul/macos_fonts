# `hvgl2ot` — Offline `hvgl` → OpenType Compiler

**English** | [简体中文](README.zh-CN.md)

Standalone offline compiler that converts Apple's private Hierarchical Variable Glyphs (`hvgl` / `hvpm`, as used by original macOS 27 `PingFangUI.ttc`) into standard OpenType **`glyf` + `gvar`** or ISO OFF Ed. 5 **`VARC`** fonts.

> **Isolation boundary**: `hvgl2ot` is completely independent of `renderer/` (`libft_macsmooth.so`) with zero build or runtime dependency. See [../../renderer/docs/spec.md](../../renderer/docs/spec.md) §1.

## Build & Test

### Prerequisites (Fedora)

```bash
sudo dnf install meson gcc pkg-config
# Optional (enables --verify, backend_glyf, and backend_varc real-font checks):
sudo dnf install freetype-devel harfbuzz-devel
```

### Build & Run Tests

From the repository root:

```bash
meson setup tools/hvgl2ot/build tools/hvgl2ot
meson compile -C tools/hvgl2ot/build
meson test -C tools/hvgl2ot/build --print-errorlogs
```

Tests locate `PingFangUI.ttc` through `-Dfont_root` (default `../../data/macos-rootfs`, relative to `tools/hvgl2ot/`). Override with `-Dfont_root=/absolute/path/to/macos-rootfs` when assets live elsewhere.

## CLI Usage

`hvgl2ot` is built with `install: false` (binary at `tools/hvgl2ot/build/hvgl2ot`). From the repository root:

```bash
# Inspect hvgl/hvpm header, part statistics, and fvar axes
./tools/hvgl2ot/build/hvgl2ot --info -i <input.ttc|ttf>

# Evaluate and dump a single glyph outline at normalized coordinates
./tools/hvgl2ot/build/hvgl2ot --dump-glyph <gid> [--coords c0,c1,...] -i <input.ttc|ttf>

# Compile hvgl -> OpenType (glyf+gvar or VARC)
./tools/hvgl2ot/build/hvgl2ot --format <glyf|varc> -i <input.ttc|ttf> -o <output.ttc|ttf> \
  [--gvar-tol 1.0] [--varc-tol 1.0] [--glyph-limit N] \
  [--verify] [--verify-tol 6.0] [--verify-samples 256]
```

- `--verify`, `--verify-tol`, and `--verify-samples` require building with `freetype2` (and `harfbuzz` for `VARC` cross-checks).

## Backends (`glyf` vs `varc`)

| Backend | Output Format | Compatibility & Trade-offs |
| :--- | :--- | :--- |
| **`glyf`** | Standard `glyf` + `gvar` | Universal support across FreeType, HarfBuzz, Fontconfig, and browsers. Uses adaptive 1D intermediate tuple refinement to keep midpoint error within tolerance against non-linear `BlendType` / screw-motion math. |
| **`varc`** | ISO OFF Ed. 5 `VARC` | Compact DAG reuse of internal components. Targets FreeType 2.15+ / HarfBuzz native `VARC` support; extends `fvar`, `avar`, and `HVAR`/`VVAR`/`MVAR` `VariationRegionList` with `HIDDEN_AXIS` private axes so FreeType indexes leaf axes accurately. |

## References

- Binary format, `libhvf.dylib` symbols, math, and empirical `PingFangUI.ttc` findings: [docs/re-findings.md](docs/re-findings.md).
- Workspace private-table and hook boundaries: [../../docs/fonts/opentype-audit.md](../../docs/fonts/opentype-audit.md) §5.
- Renderer acceptance & roadmap tracking: [../../renderer/docs/spec.md](../../renderer/docs/spec.md).
