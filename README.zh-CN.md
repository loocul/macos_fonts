# macos_fonts

[English](README.md) | **简体中文**

在 Linux HiDPI 桌面复现 macOS 27（`26B7131`，`arm64e`）字体渲染体验的代码、配置、离线工具与技术文档，围绕 [四层模型](docs/rendering/four-layer-model.zh-CN.md) 组织：

- **Layer 1 & 2（[`renderer/`](renderer/README.zh-CN.md) → `libft_macsmooth.so`）**：非侵入式 `LD_PRELOAD` 动态库，无需重编系统 `freetype` 或 `harfbuzz`。实现 CoreGraphics / libRIP 风格的无 Hint 轮廓膨胀与水平/垂直 FIR 滤波、可变字体 `opsz` 光学字号绑定、`GRAD` 微调、针对 Pango/GTK4 的 `YAXS` 命名实例插值、合成粗体拦截，以及基于 XDG Desktop Portal 的深色模式/高对比度联动。
- **Layer 3（[`configs/layer3/`](configs/layer3/README.zh-CN.md)）**：Firefox、Kitty、Ghostty 与 GTK4 的非侵入式应用级预设，负责线性/Gamma 感知的 Alpha 合成与分数度量配置。
- **Layer 4（[`configs/fontconfig/`](configs/fontconfig/README.zh-CN.md)）**：面向 189.4 PPI HiDPI 的模块化 Fontconfig 配置，移植 macOS 27 CoreText 回退链（`sans-serif`、`serif`、`monospace`、中日韩及全球文字、Emoji 互斥开关与 `LastResort` 隔离）。
- **离线工具（[`tools/hvgl2ot/`](tools/hvgl2ot/README.zh-CN.md)）**：独立离线编译器，将 Apple 私有 `hvgl` / `hvpm` 字形（如原版 macOS 27 `PingFangUI.ttc`）转换为标准 OpenType `glyf` + `gvar` 或 ISO OFF Ed. 5 `VARC` 字体。

> **仓库不含字体文件**：本仓库仅提供源码、配置、离线工具、文本清单/回退字典与技术文档，**不包含**任何 Apple 或第三方字体二进制、macOS rootfs 或 `dyld_shared_cache`。你可以直接编译使用 `libft_macsmooth.so`、应用 Layer 3 预设及编译 `hvgl2ot`；如需复现完整 macOS 字体集或运行真字体测试，请参见下方的「可选：自备 macOS 本地资产」。

## 仓库结构

以下仅列出仓库中实际跟踪的目录：

```text
macos_fonts/
├── renderer/                           # libft_macsmooth.so 源码、测试、l1_probe 与设计文档
├── configs/
│   ├── fontconfig/                     # 模块化 Fontconfig 配置（Layer 4）
│   └── layer3/                         # 应用级 Layer 3 合成预设
├── tools/
│   └── hvgl2ot/                        # 独立离线 hvgl -> OpenType 编译器
├── docs/                               # 跨项目知识库：环境、提取、字体审计、四层模型与实测
└── data/
    ├── coretext/                       # CoreText 回退字典 JSON
    └── fonts/
        └── manifests/                  # 字体 SHA-256 清单、归档审计与迁移映射
```

## 快速开始

以下构建命令默认在仓库根目录执行（Fedora 依赖：`meson gcc pkg-config freetype-devel`；如需同时构建 `l1_probe` 诊断库或启用 `hvgl2ot --verify`，另装 `harfbuzz-devel`）。

### 1. 编译并安装 `libft_macsmooth.so`

```bash
meson setup renderer/build renderer --prefix=/usr/local --libdir=lib64
meson compile -C renderer/build
sudo meson install -C renderer/build
```

对单个动态链接应用试运行，并随时用 `MACSMOOTH_ENABLE=0` 做 A/B 对比：

```bash
LD_PRELOAD=/usr/local/lib64/libft_macsmooth.so <app>
MACSMOOTH_ENABLE=0 LD_PRELOAD=/usr/local/lib64/libft_macsmooth.so <app>
```

完整的 `MACSMOOTH_*` 运行参数、Niri/Wayland 环境变量与 `LD_PRELOAD` 适用边界见 [renderer/README.zh-CN.md](renderer/README.zh-CN.md)。

### 2. 应用 Layer 3 与 Layer 4 配置

- **Layer 3 应用预设**：可直接按 [configs/layer3/README.zh-CN.md](configs/layer3/README.zh-CN.md) 合并到 Firefox、Kitty、Ghostty 或 GTK4 配置中。
- **Layer 4 Fontconfig**：需要先在本地自备字体目录，再按 [configs/fontconfig/README.zh-CN.md](configs/fontconfig/README.zh-CN.md) 部署与启用模块。

### 3. 编译离线编译器 `hvgl2ot`（可选）

```bash
meson setup tools/hvgl2ot/build tools/hvgl2ot
meson compile -C tools/hvgl2ot/build
```

CLI 用法与 `glyf` / `VARC` 后端差异见 [tools/hvgl2ot/README.zh-CN.md](tools/hvgl2ot/README.zh-CN.md)。

### 4. 运行测试

刚克隆仓库、**不依赖任何本地 macOS 字体**时，可直接运行纯单元测试：

```bash
meson test -C renderer/build unit_standalone --print-errorlogs
meson test -C tools/hvgl2ot/build synthetic --print-errorlogs
```

运行包含真字体渲染与解析的完整测试套件前，需将 macOS rootfs 放在 `data/macos-rootfs/`，或在 `meson setup` / `meson configure` 时通过 `-Dfont_root=/path/to/macos-rootfs` 指定路径：

```bash
meson test -C renderer/build --print-errorlogs
meson test -C tools/hvgl2ot/build --print-errorlogs
```

## 可选：自备 macOS 本地资产

仅在以下场景需要准备本地资产（这些文件不会被提交到 Git）：

- 部署完整的 macOS Fontconfig 回退链（需要 `data/fonts/catalog/` 字体集）。
- 运行 `renderer/` 与 `tools/hvgl2ot/` 中依赖真实 macOS 字体的集成测试。
- 对照 macOS 27 镜像复现回退表或逆向结论。

提取与校验方法见：

- [rootfs / OTA 提取](docs/extraction/rootfs-ota.zh-CN.md)
- [MobileAsset 完整字体下载](docs/extraction/mobileasset-font8.zh-CN.md)
- [Cryptex 与 CoreText 回退链还原](docs/extraction/cryptex-coretext-fallback.zh-CN.md)
- [字体数据清单与校验说明](data/fonts/manifests/README.md)

## 文档导航

- [四层模型与移植边界](docs/rendering/four-layer-model.zh-CN.md)：为什么这样拆分 Layer 1–4。
- [渲染器说明](renderer/README.zh-CN.md)：构建、安装、`MACSMOOTH_*` 参数与工具链行为。
- [渲染器技术规格](renderer/docs/spec.md)：范围、阶段状态、验收标准与待办。
- 内部设计：[Layer 2 轮廓膨胀与 FIR](renderer/docs/design/layer2-smoothing.md)、[Layer 1 光学排版](renderer/docs/design/layer1-typography.md)、[Layer 3 合成边界](renderer/docs/design/layer3-compositing.md)。
- 配置说明：[Layer 3 应用预设](configs/layer3/README.zh-CN.md)、[Fontconfig 配置与部署](configs/fontconfig/README.zh-CN.md)。
- 离线工具：[`hvgl2ot` 说明](tools/hvgl2ot/README.zh-CN.md)。
- 逆向记录：[渲染器逆向记录](renderer/docs/re-findings.md)、[HVF/HVGL 逆向记录](tools/hvgl2ot/docs/re-findings.md)。
- [知识库总览](docs/README.zh-CN.md)：环境基线、OpenType 审计、HiDPI 实测与全部交叉参考文档。

## 许可

本仓库自有的源码、构建脚本、配置与文档采用 [MIT License](LICENSE)。专有字体、macOS 系统镜像、提取产物与逆向记录的授权边界见 [NOTICE](NOTICE.zh-CN.md)。
