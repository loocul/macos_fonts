# macos-font-render-linux (`libft_macsmooth.so`)

[English](README.md) | **简体中文**

面向 Fedora Linux 的 `LD_PRELOAD` 移植项目，在不重新编译或修改系统 `freetype`、`harfbuzz` 包的前提下，实现 macOS 27（`26B7131`，`arm64e`）字体渲染的 Layer 1（`'opsz'` 视觉字号、`'GRAD'`、`'YAXS'` 及伪粗体拦截）与 Layer 2（`CoreGraphics` / `libRIP` 无微调轮廓膨胀 / Font Smoothing）。

项目范围、阶段状态、验收标准与待办事项见 [`docs/spec.md`](docs/spec.md)。实现设计见 [`docs/design/layer2-smoothing.md`](docs/design/layer2-smoothing.md)、[`docs/design/layer1-typography.md`](docs/design/layer1-typography.md) 与 [`docs/design/layer3-compositing.md`](docs/design/layer3-compositing.md)。逆向笔记、符号地址、工具链探测细节与 Layer 3 alpha 混合参数见 [`docs/re-findings.md`](docs/re-findings.md)。

本项目是 `macos_fonts` 仓库中的 `renderer/` 组件。可选的本地提取资产位于 `../data/`（不随 Git 分发），Fontconfig 与 Layer 3 预设位于 `../configs/`。跨项目文档索引见 [../docs/README.zh-CN.md](../docs/README.zh-CN.md)。

独立的诊断预加载库 `l1_probe` 见 [tools/l1_probe/README.zh-CN.md](tools/l1_probe/README.zh-CN.md)。

独立的离线 `hvgl -> OpenType` 编译器位于工作区级 Meson 项目 [tools/hvgl2ot/](../tools/hvgl2ot/README.zh-CN.md)。

## 概览

- **Layer 2**：应用 macOS 风格的无微调轮廓膨胀与 FIR 滤波，保持字形步进（advance）不变，并跟随 XDG Portal 的浅色/深色/高对比度状态。详见 [Layer 2 设计](docs/design/layer2-smoothing.md)。
- **Layer 1**：将可变字体的 `opsz` 绑定到逻辑 `pt`，支持可选的归一化 `GRAD`，为 Pango/GTK4 从 `fvar` 命名实例自动插值隐藏的 `YAXS`，并对可变或已加粗字面拦截伪粗体。详见 [Layer 1 设计](docs/design/layer1-typography.md)。
- **诊断与工具**：`l1_probe`（见上）与工作区级 [hvgl2ot](../tools/hvgl2ot/README.zh-CN.md) 项目均独立于已安装的运行库。

## 构建与安装

### 前置依赖（Fedora）

```bash
sudo dnf install meson gcc pkg-config freetype-devel harfbuzz-devel
```

### 构建与安装（`x86_64`）

在 `renderer/` 目录下执行：

```bash
meson setup build --prefix=/usr/local --libdir=lib64
meson compile -C build
sudo meson install -C build
```

该命令会安装 `/usr/local/lib64/libft_macsmooth.so`。

### 可选 32 位多架构支持（`i686`，供使用 `$LIB` 的 Wine / Steam 使用）

如需通过 `LD_PRELOAD="/usr/local/\$LIB/libft_macsmooth.so"` 运行 32 位应用，请同时安装 32 位开发包（`glibc-devel.i686 freetype-devel.i686`），并单独配置一个 32 位 Meson 构建目录安装至 `/usr/local/lib`。注意 `$LIB` 会根据动态链接器架构自动展开为 `lib64` 或 `lib`。

## 验证与视觉对比

在 `renderer/` 目录下运行全部 8 个 C 单元/集成测试目标（`unit_standalone`、`reentrancy`、`advance_and_exclusions`、`threads`、`opsz`、`fidelity`、`l1_refinements` 和 `vkernel_and_theme`）：

```bash
meson test -C build --print-errorlogs -v
```

测试通过 `-Dfont_root` 定位共享资产（默认 `../data/macos-rootfs`，相对于本子项目目录）。若数据位于其他路径，可用 `meson configure build -Dfont_root=/absolute/path/to/macos-rootfs` 覆盖。`tests/render_compare.py` 支持通过 `MACSMOOTH_FONT_ROOT` 覆盖，否则使用同一默认值。

在 `renderer/` 目录下生成并排位图对比（原版 FreeType 对比 `libft_macsmooth.so` 输出至 `build/render_compare.png`，或 Layer 3 合成对比输出至 `build/render_compare_l3.png`）：

```bash
python3 tests/render_compare.py
python3 tests/render_compare.py --layer3
```

## 运行时配置（`MACSMOOTH_*`）

下表为权威运行时参考；[spec](docs/spec.md) 及各设计文档均链接至此。

| 变量 | 默认值 | 取值范围 / 选项 | 说明 |
| :--- | :--- | :--- | :--- |
| `MACSMOOTH_ENABLE` | `1` | `0`/`1`, `true`/`false` | 全局运行时总开关（设为 `0` 可禁用全部 Layer 1（`'opsz'`/`'GRAD'`/`'YAXS'`/伪粗体拦截）和 Layer 2 钩子，便于快速 A/B 对比）。 |
| `MACSMOOTH_LEVEL` | `2` | `0..5` 或别名 | 浅色/默认 `AppleFontSmoothing` 预设（`0`/`off`、`1`/`light`、`2`/`medium` macOS 默认、`3`/`strong`、`4`/`subtle` `0x50`、`5`/`gray` `0x100`）。 |
| `MACSMOOTH_DARK_LEVEL` | `1` | `0..5` 或别名 | 当 XDG Portal `color-scheme` 为 Dark（`1`）时自动采用的膨胀预设。 |
| `MACSMOOTH_STRENGTH` | `1.0` | `0.0..4.0` | 在 `0.3 px` 上限之后的最终膨胀强度乘数（`auto` 回退为 `1.0`）。 |
| `MACSMOOTH_SCALE` | `1.0` | `0.25..4.0` | 计算膨胀前应用于有效 `ppem` 的缩放乘数（`auto` 回退为 `1.0`）。 |
| `MACSMOOTH_CENTER_X` | `1` | `0`/`1` | 将膨胀后的轮廓平移 `-x_strength / 2`，使笔画在保持步进宽度不变的情况下居中。 |
| `MACSMOOTH_ONLY_HINTNONE` | `1` | `0`/`1` | 仅在 `FT_LOAD_NO_HINTING` 生效时执行膨胀（设为 `1` 可保留刻意启用微调的字面）。 |
| `MACSMOOTH_DILATOR` | `cg` | `cg`/`ft` | 轮廓膨胀引擎：CoreGraphics 风格的单调极值分割膨胀器，带斜接上限/斜切连接（`cg`），或旧版 `FT_Outline_EmboldenXY`（`ft`）。 |
| `MACSMOOTH_FIR` | `1` | `0`/`1` | 对膨胀后的灰度轮廓渲染结果应用 CoreGraphics FIR 滤波。 |
| `MACSMOOTH_VFIR` | `1` | `0`/`1` | 在 19-tap 水平 `_mKernel` 之外同时应用 CoreGraphics 4x 垂直 `_vKernel` FIR 通道（需配合 `MACSMOOTH_FIR=1`）。 |
| `MACSMOOTH_OPSZ` | `1` | `0`/`1` | 为可变字体启用 Layer 1 自动 `'opsz'` 视觉字号绑定（设为 `0` 可仅禁用 `opsz` 并保留 Layer 2）。 |
| `MACSMOOTH_YAXS` | `1` | `0`/`1` | 当调用方在默认 `'YAXS'` 下直接驱动 `'wght'` 时（例如 Pango/GTK4 渲染 `SFNSItalic.ttf` / `SFNSMono*.ttf`），从 `fvar` 命名实例自动插值隐藏的 `'YAXS'`；始终保留命名实例及显式 `'YAXS'`。 |
| `MACSMOOTH_GRADE` | `0.0` | `-1.0..1.0` | 相对于轴默认值的基准归一化 `'GRAD'` 视觉字重偏移（`0.0` 保持字体默认；正值在不改变步进的前提下加粗笔画）。 |
| `MACSMOOTH_DARK_GRADE` | `0.0` | `-1.0..1.0` | 在深色模式（`color-scheme=1`）下叠加的归一化 `'GRAD'` 偏移。 |
| `MACSMOOTH_HIGH_CONTRAST_GRADE` | `0.25` | `-1.0..1.0` | 在启用桌面高对比度（`contrast=1`）时叠加的归一化 `'GRAD'` 偏移。 |
| `MACSMOOTH_THEME_SYNC` | `1` | `0`/`1` | 通过 `libsystemd.so.0` 动态轮询 XDG Desktop Portal `org.freedesktop.appearance`（`color-scheme`、`contrast`）。 |
| `MACSMOOTH_THEME` | `auto` | `auto`/`light`/`dark` | 覆盖检测到的桌面配色方案（`auto` 跟随 Portal D-Bus）。 |
| `MACSMOOTH_CONTRAST` | `auto` | `auto`/`normal`/`high` | 覆盖检测到的桌面对比度偏好（`auto` 跟随 Portal D-Bus）。 |
| `MACSMOOTH_NO_SYNTH_BOLD` | `auto` | `auto`/`1`/`0` | 抑制 `FT_GlyphSlot_Embolden`：`auto` 拦截可变 `'wght'` 与 `Bold` 字面（保留静态常规字重回退）；`1` 全部拦截；`0` 全部放行。 |
| `MACSMOOTH_EXCLUDE` | *（空）* | 逗号分隔的子串 | 额外跳过 Layer 2 轮廓膨胀的字体族名子串（不区分大小写，追加至内置的 `LastResort`、图标、Nerd Font Symbols 与 Emoji 排除列表）。 |
| `MACSMOOTH_DEBUG` | `0` | `0`/`1` | 向 `stderr` 输出检测到的字面元数据、CFF 双重加黑跳过、`'opsz'`/`'GRAD'`/`'YAXS'` 及 Portal 外观变更日志。 |

## Niri KDL 配置

添加到你的 Niri 配置（`~/.config/niri/config.kdl`）：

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

## 亚像素水平定位与 `hintmetrics=off` 工具链说明

macOS CoreText 以分数亚像素水平步进定位字形，而非将步进对齐到整数像素边界。各工具链行为如下（已在 Fedora 45 验证，当前宿主机包版本见 [../docs/overview/environment.md](../docs/overview/environment.md)）：

- **Fontconfig 前提（`hintnone`）**：确保当前生效的 Fontconfig（`10-rendering-hidpi.conf`）将规则解析为 `hinting=false` 与 `hintstyle=hintnone`（覆盖 `/etc/fonts/conf.d/10-hinting-slight.conf`）。`fontconfig` 与 `cairo` 均没有名为 `hintmetrics` 的 FcPattern 键；工具链从 `hintstyle` 或自身设置推导度量微调行为。
- **GTK4 / Cairo / Pango**：`gtk-hint-font-metrics = 0`（GTK4 默认值）会设置 `CAIRO_HINT_METRICS_OFF` 与 `pango_context_set_round_glyph_positions(ctx, FALSE)`，从而产生分数亚像素排版步进。
- **Qt6**：当 Fontconfig 解析出 `hinting=false` + `hintstyle=hintnone`（`QFont::PreferNoHinting`）时，`QFontEngineFT` 会自动启用分数亚像素水平定位。
- **Firefox**：系统 FreeType 遵循 Fontconfig `hintnone`；Layer 3 的 gamma 与对比度通过 `about:config` 中的 `gfx.font_rendering.freetype.gamma` 和 `gfx.font_rendering.freetype.enhanced_contrast` 控制。
- **伪粗体**：除 `QT_NO_SYNTHESIZED_BOLD="1"` 外，`libft_macsmooth.so` 还会在 GTK4/Cairo、Qt6 和 Firefox 中钩住 `FT_GlyphSlot_Embolden`（`MACSMOOTH_NO_SYNTH_BOLD=auto`），避免可变 `'wght'` 和已加粗字面被双重涂抹。

## Layer 3 合成器设置

`libft_macsmooth.so` 有意**不会**扭曲 FreeType 的覆盖率 alpha 位图来伪造深色/浅色模式对比度（Layer 3）。Firefox（`gfx.font_rendering.freetype.gamma = 2000`、`enhanced_contrast = 0`）、Kitty（`text_composition_strategy 1.0 0`）、Ghostty（`alpha-blending = linear-corrected`）以及 GTK4（`gtk-hint-font-metrics=0`）的即用型预设见 [`../configs/layer3/README.zh-CN.md`](../configs/layer3/README.zh-CN.md)。设计原理、macOS 27 `QuartzCore`/Metal 证据及 Qt6/GTK4 限制见 [`docs/design/layer3-compositing.md`](docs/design/layer3-compositing.md) 与 [`docs/re-findings.md`](docs/re-findings.md)（RE-2、RE-9）。

## 已知 `LD_PRELOAD` 边界

- **支持**：动态链接系统 `libfreetype.so.6` 的应用，包括 **Qt6/KDE**、**GTK3/GTK4**、**Fedora `firefox`**（系统 FreeType）、**Ghostty**、**Kitty** 和 **Alacritty**。
- **不被全局 `LD_PRELOAD` 覆盖**：静态链接 FreeType 的二进制文件（例如官方 **Google Chrome** 构建及部分内置 Electron 应用），以及隔离的 **Flatpak** 沙箱（除非显式暴露并在沙箱内注入）。
- 随时可使用 `MACSMOOTH_ENABLE=0 <app>` 对比原版 FreeType 与 `libft_macsmooth.so` 的渲染效果。
