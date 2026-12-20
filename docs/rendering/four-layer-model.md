# macOS 字体渲染四层模型与 Linux 移植边界

> 范围：macOS 27 字体渲染管线的四层拆解，以及用 `LD_PRELOAD` 在 Linux 上补齐各层时的可行性与边界。

## macOS 渲染管线 4 层拆解与 `LD_PRELOAD` 移植可行性

若要突破 FreeType「**`hintnone` 下无法使用 stem darkening**」的限制并逼近现代 macOS Retina（关闭网格对齐 + 亚像素轮廓微膨胀 + 光学字号/字距追踪），无需重编系统 `freetype` / `harfbuzz` RPM 包，架构拆解如下：

| 渲染层级 | macOS 核心机制 | Linux 移植可行性与途径 | 关键注意事项 |
|---|---|---|---|
| **Layer 1：度量、变体轴与追踪** | `CoreText` / `libFontParser` 按**逻辑 `pt`** 自动绑定 `opsz` 轴并应用 AAT `trak` 表 | **高**：可经轻量 `LD_PRELOAD`（拦截 `FT_Set_Char_Size`/`hb_font_set_ptem`）补齐缺失工具包，HarfBuzz 15 已原生支持 `trak` | **189.4 PPI 铁律**：`opsz` 与 `trak` 必须传**逻辑磅值 `pt`**，绝不能传物理像素 `px` |
| **Layer 2：轮廓微膨胀与光栅化** | `CoreGraphics` / `libRIP` 在无 Hinting 下按字号做轻量亚像素轮廓膨胀（Font Smoothing） | **极高**：用约 100–200 行 C 编写 `LD_PRELOAD` Hook，拦截 `FT_Load_Glyph` + `FT_Load_Char` 调用 `FT_Outline_EmboldenXY` | 1) `_Thread_local` 防重入防双膨胀；2) 剥离 `FT_LOAD_RENDER` 膨胀后再 `FT_Render_Glyph`；3) 等宽字体严禁改 `horiAdvance`；4) 跳过 Emoji/`LastResort`/PUA 图标区；5) 避免与 FreeType 原生 CFF 膨胀叠加；6) 32/64 位可用 `$LIB` 路径 |
| **Layer 3：线性空间 Gamma 与对比度 LUT** | Compositor 根据前景色/背景色亮度动态调 Gamma 曲线做线性混合 | **FreeType 层不可行**：FreeType 只产出 8-bit 灰度蒙版，不知前/背景色；硬拉灰度蒙版会导致深色模式发胖糊字 | 应在应用/合成器侧配置（如 Ghostty/Kitty 线性混合、Qt6/Skia/WebRender），仅把逆向出的 Gamma 参数作调参参考 |
| **Layer 4：字体集与回退链** | `CoreText` 默认级联与语言分流 | **已完成** | 见 `configs/fontconfig/` + `data/fonts/catalog/` |

> **`LD_PRELOAD` 天然边界**：对系统动态链接 `libfreetype.so.6` 的应用生效（Qt6/KDE、GTK3/GTK4、Fedora Firefox、Ghostty/Kitty/Alacritty），但无法介入自带静态 FreeType 的官方 Google Chrome、部分闭源 Electron 以及默认隔离宿主的 Flatpak 沙箱。
