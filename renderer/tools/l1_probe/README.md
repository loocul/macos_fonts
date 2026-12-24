# l1_probe — Layer 1 diagnostic preload library

**English** | [简体中文](README.zh-CN.md)

`l1_probe` is a standalone diagnostic shared library built from `probe_l1.c`. It is **not** part of `libft_macsmooth.so`, is not linked into it, and is not installed. It is injected into a target process with `LD_PRELOAD` to observe the FreeType and HarfBuzz calls that applications actually make.

The library intercepts and forwards the original calls. It only logs when `MACSMOOTH_PROBE_L1=1` is set, so it does not change rendering behavior intentionally.

## What it observes

- FreeType: `FT_Set_Char_Size`, `FT_Set_Pixel_Sizes`, `FT_Request_Size`, `FT_Set_Var_Design_Coordinates`, `FT_GlyphSlot_Embolden`.
- HarfBuzz: `hb_font_set_ptem`, `hb_font_set_variations`, `hb_shape`, `hb_shape_full`.
- Logged values include family name, requested point/pixel size, DPI, `y_ppem`, `has_mm`, `opsz` / `GRAD` coordinates, `ptem`, `y_scale_px`, `has_trak`, and synthetic-bold state.

Each line is prefixed with `[L1_PROBE]`. Repeated identical lines are suppressed by a 512-entry deduplication ring, so the probe is useful for discovering which APIs and parameters are used, not for counting calls or reconstructing exact call order.

## Build

The target is defined in the parent renderer Meson project and is built as a separate shared library:

```bash
# from the workspace root
meson setup renderer/build renderer
meson compile -C renderer/build l1_probe
```

Output: `renderer/build/libl1_probe.so` (`install: false`).

## Usage

```bash
# from the workspace root
MACSMOOTH_PROBE_L1=1 \
MACSMOOTH_PROBE_LOG=/tmp/l1_probe.log \
LD_PRELOAD=$PWD/renderer/build/libl1_probe.so \
your-application
```

- `MACSMOOTH_PROBE_L1=1` enables logging. Without it the hooks remain passive.
- `MACSMOOTH_PROBE_LOG` selects the log file. If unset, logs go to `stderr`.
- The probe is not a standalone executable; it requires a target process to load it via `LD_PRELOAD`.

The toolkit probe findings and the resulting Layer 1 design are recorded in [../../docs/design/layer1-typography.md](../../docs/design/layer1-typography.md) §1.
