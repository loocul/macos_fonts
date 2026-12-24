# macOS 字体渲染四层模型与 Linux 移植边界

[English](four-layer-model.md) | **简体中文**

> 范围：macOS 27 字体渲染管线的四层拆解，以及用 `LD_PRELOAD` 在 Linux 上补齐各层时的可行性与边界。

## macOS 渲染管线 4 层拆解与 `LD_PRELOAD` 移植可行性

若要突破 FreeType「**`hintnone` 下无法使用 stem darkening**」的限制并逼近现代 macOS Retina（关闭网格对齐 + 亚像素轮廓微膨胀 + 光学字号/字距追踪），无需重编系统 `freetype` / `harfbuzz` RPM 包，架构拆解如下：

| 渲染层级 | macOS 核心机制 | Linux 移植可行性与途径 | 关键注意事项 |
|---|---|---|---|
| **Layer 1：度量、变体轴与追踪** | `CoreText` / `libFontParser` 按**逻辑 `pt`** 自动绑定 `opsz`，归一化 `GRAD`，并在 `fvar` 命名实例中内建 `YAXS`；HarfBuzz 15 已原生支持 `trak`/`kerx`/`ankr`/`morx` | **已完成**：`libft_macsmooth.so` 自动绑定 `'opsz'`、归一化 `'GRAD'`、通用 `fvar` 命名实例 `'YAXS'` 插值（补齐 Pango/GTK4）与合成粗体守护；刻意未构建 `libhb_mactrak.so`。见 [Layer 1 设计](../../renderer/docs/design/layer1-typography.md) | **189.4 PPI 铁律**：`opsz` 与 `trak` 必须传**逻辑磅值 `pt`**，绝不能传物理像素 `px` |
| **Layer 2：轮廓微膨胀与光栅化** | `CoreGraphics`（原 `libRIP` 已并入）在无 Hinting 下按字号做轻量亚像素轮廓膨胀与 FIR 滤波 | **已完成**：`libft_macsmooth.so` 拦截 `FT_Load_Glyph` / `FT_Load_Char` / `FT_Render_Glyph` 等，采用单调极值拆分 `cg` 轮廓膨胀器（回退 `FT_Outline_EmboldenXY`）、4×4 `_mKernel`+`_vKernel` FIR 滤波及 XDG Portal 主题联动。见 [Layer 2 设计](../../renderer/docs/design/layer2-smoothing.md) | 1) 双重 `_Thread_local` 防重入；2) 剥离 `FT_LOAD_RENDER` 膨胀后再渲染；3) 严禁修改 6 个水平/垂直 advance 字段；4) 跳过 Emoji/`LastResort`/PUA 图标区；5) 配合 `cff:no-stem-darkening=1` 防双重加粗 |
| **Layer 3：线性空间 Gamma 与对比度 LUT** | CPU `CoreGraphics` 使用 `gamma = 2.0`；GPU `QuartzCore`/Metal 使用 IEC 61966-2-1 LUT 与 32 项覆盖率 LUT | **FreeType 层不可行，已出应用级预设**：FreeType 无前/背景色信息，严禁扭曲灰度蒙版；改由应用/合成器配置（Firefox / Kitty / Ghostty / GTK4）。见 [Layer 3 设计](../../renderer/docs/design/layer3-compositing.md) 与 [应用预设](../../configs/layer3/README.zh-CN.md) | Qt6 仅对无 `no-stem-darkening` 的 CFF 启用 gamma 混合；GTK4 SDR 文本直接走 sRGB |
| **Layer 4：字体集与回退链** | `CoreText` 默认级联与语言分流 | **已完成**：见 [Fontconfig 配置](../../configs/fontconfig/README.zh-CN.md) + `data/fonts/catalog/` | `LastResort.otf` 沉底；`Apple Color Emoji` 独立放行 `embeddedbitmap=true` |

> **`LD_PRELOAD` 天然边界**：对系统动态链接 `libfreetype.so.6` 的应用生效（Qt6/KDE、GTK3/GTK4、Fedora Firefox、Ghostty/Kitty/Alacritty），但无法介入自带静态 FreeType 的官方 Google Chrome、部分闭源 Electron 以及默认隔离宿主的 Flatpak 沙箱。
