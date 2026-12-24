# l1_probe — Layer 1 诊断预加载库

[English](README.md) | **简体中文**

`l1_probe` 是由 `probe_l1.c` 构建的独立诊断共享库。它**不属于** `libft_macsmooth.so`，不会链接进主库，也不会被安装。通过 `LD_PRELOAD` 注入目标进程后，可观测应用程序实际发出的 FreeType 与 HarfBuzz 调用。

该库会拦截并转发原始调用，仅在设置 `MACSMOOTH_PROBE_L1=1` 时记录日志，因此不会刻意改变渲染行为。

## 观测内容

- FreeType：`FT_Set_Char_Size`、`FT_Set_Pixel_Sizes`、`FT_Request_Size`、`FT_Set_Var_Design_Coordinates`、`FT_GlyphSlot_Embolden`。
- HarfBuzz：`hb_font_set_ptem`、`hb_font_set_variations`、`hb_shape`、`hb_shape_full`。
- 记录字段包括字体族名、请求的磅值/像素字号、DPI、`y_ppem`、`has_mm`、`opsz` / `GRAD` 坐标、`ptem`、`y_scale_px`、`has_trak` 及伪粗体状态。

每行日志均以 `[L1_PROBE]` 开头。重复的完全相同日志行会通过 512 项环形缓冲去重，因此该工具适合用来查明应用使用了哪些 API 与参数，而不适合用于精确计数或还原调用顺序。

## 构建

该目标定义在上级 renderer 的 Meson 项目中，作为独立的共享库构建：

```bash
# from the workspace root
meson setup renderer/build renderer
meson compile -C renderer/build l1_probe
```

产物：`renderer/build/libl1_probe.so`（`install: false`）。

## 用法

```bash
# from the workspace root
MACSMOOTH_PROBE_L1=1 \
MACSMOOTH_PROBE_LOG=/tmp/l1_probe.log \
LD_PRELOAD=$PWD/renderer/build/libl1_probe.so \
your-application
```

- `MACSMOOTH_PROBE_L1=1` 启用日志记录；未设置时钩子保持静默。
- `MACSMOOTH_PROBE_LOG` 指定日志文件路径；未设置时输出至 `stderr`。
- 该探针不是独立可执行文件，需要目标进程通过 `LD_PRELOAD` 加载。

工具链探测发现及由此推导的 Layer 1 设计记录在 [../../docs/design/layer1-typography.md](../../docs/design/layer1-typography.md) §1。
