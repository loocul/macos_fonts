# macOS 字体与渲染适配工作区

本工作区保存 macOS 系统字体快照、整理后的运行时字体集，以及 Linux 下的字体渲染复现项目。目录按“文档 / 配置 / 代码 / 数据”拆分。

## 目录地图

```text
macos_fonts/
├── docs/                               # 知识库：环境、提取、字体、渲染
├── configs/
│   ├── fontconfig/                     # 模块化 Fontconfig 配置（Layer 4）
│   └── layer3/                         # 应用级 Layer 3 合成预设
├── renderer/                           # 渲染器源码、测试与诊断工具
├── tools/
│   └── hvgl2ot/                        # 独立离线 hvgl -> OpenType 编译器
└── data/                               # 大体积字体与测试数据（Git 忽略）
    ├── fonts/
    │   ├── catalog/                    # 运行时唯一字体源
    │   ├── provenance/                 # 只读系统字体快照
    │   └── manifests/                  # 校验和、审计与迁移映射（Git 跟踪）
    ├── coretext/                       # CoreText 回退字典 JSON
    ├── macos-rootfs/                   # 测试/逆向用 macOS rootfs
    └── dyld-cache/                     # 提取的 dyld shared cache
```

## 文档入口

- [知识库首页](docs/README.md)：环境基线、提取流程、字体审计、渲染实测等跨项目知识。
- [渲染器说明](renderer/README.md)：构建、安装、运行参数与工具链行为。
- [渲染器技术规格](renderer/docs/spec.md)：范围、阶段、验收与待办。
- [渲染器规约](renderer/AGENTS.md)：修改 renderer 时的规则与不变量。
- [渲染器实现设计](renderer/docs/design/layer2-smoothing.md)：Layer 2、[Layer 1](renderer/docs/design/layer1-typography.md) 与 [Layer 3](renderer/docs/design/layer3-compositing.md)（含 [应用预设](configs/layer3/README.md)）的内部设计。
- [HVF/HVGL 逆向记录](tools/hvgl2ot/docs/re-findings.md)：离线编译器工具对应的格式与算法说明。
- [工作区 Agent 规约](AGENTS.md)：Agent 的任务路由与硬性规则。

## 数据层

| 路径 | 用途 |
|---|---|
| `data/fonts/catalog/` | 运行时唯一字体源；由 Fontconfig 部署使用 |
| `data/fonts/provenance/macos-system/` | macOS 原始系统字体快照；只读 |
| `data/coretext/` | CoreText 回退字典 JSON |
| `data/macos-rootfs/` | 测试与逆向用 rootfs |
| `data/dyld-cache/` | 提取的 dyld shared cache |

数据数量、SHA-256、去重审计与路径迁移记录统一维护在 [数据清单说明](data/fonts/manifests/README.md)。

## 快速开始

在仓库根目录构建并运行主项目测试：

```bash
meson setup renderer/build renderer
meson compile -C renderer/build
meson test -C renderer/build --print-errorlogs
```

构建并测试独立的 `hvgl2ot` 工具：

```bash
meson setup tools/hvgl2ot/build tools/hvgl2ot
meson compile -C tools/hvgl2ot/build
meson test -C tools/hvgl2ot/build --print-errorlogs
```

测试默认从 `data/macos-rootfs/` 读取 macOS 字体。需要其他位置时，使用 Meson 的 `-Dfont_root=/绝对路径` 覆盖；`renderer/tests/render_compare.py` 也支持 `MACSMOOTH_FONT_ROOT`。`renderer/macos_rootfs` 是指向共享数据的兼容软链接，供旧的手动命令使用。

字体安装与 Fontconfig 部署步骤见 [Fontconfig 配置与部署](configs/fontconfig/README.md)。

## 数据与版本控制规则

- `data/fonts/catalog/` 是唯一可部署字体集；`provenance/` 只用于追溯，不参与部署。
- 字体二进制、rootfs、dyld cache 和构建产物不进入 Git；文本资料纳入版本控制：`data/fonts/manifests/` 清单与迁移记录、`data/coretext/` CoreText 回退字典，以及各项目的 `re-findings.md` 逆向记录。
- 不修改 `data/fonts/provenance/` 下的原始文件。
- 这些字体来自 Apple 系统与第三方发行包，受各自许可约束，不要推送到公开仓库。

## 许可

本仓库自有的源码、构建脚本、配置与文档采用 [MIT License](LICENSE)。
字体二进制、macOS rootfs/dyld cache 与本地逆向记录不在分发范围内，
第三方字体遵循各自许可；范围细节见 [NOTICE](NOTICE)。
