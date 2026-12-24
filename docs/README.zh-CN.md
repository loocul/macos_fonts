# 知识库

[English](README.md) | **简体中文**

本目录保存跨项目复用的 macOS 字体与渲染知识。源码模块自己的 README、spec、设计文档和逆向记录仍放在对应项目目录；这里通过链接引用，不复制正文。

## 按任务找文档

| 任务 | 先读 | 再看 |
|---|---|---|
| 从 OTA 提取 rootfs 和系统字体 | [rootfs / OTA 提取](extraction/rootfs-ota.zh-CN.md) | [Cryptex 与回退链](extraction/cryptex-coretext-fallback.zh-CN.md) |
| 从 Cryptex 还原 CoreText 回退表 | [Cryptex 与 CoreText 回退链还原](extraction/cryptex-coretext-fallback.zh-CN.md) | [回退链参考](fonts/fallback-chain.zh-CN.md) |
| 下载官方完整字体替换预览桩 | [MobileAsset 字体下载](extraction/mobileasset-font8.zh-CN.md) | [Linux 可用性分级](fonts/linux-usability.zh-CN.md) |
| 审计可变字体、私有轴、私有 SFNT 表 | [OpenType 审计](fonts/opentype-audit.zh-CN.md) | [Linux 可用性分级](fonts/linux-usability.zh-CN.md) |
| 查字体清单与分类 | [系统字体清单](fonts/system-font-catalog.zh-CN.md) | [回退链参考](fonts/fallback-chain.zh-CN.md) |
| 查已有回退链与占位符映射 | [回退链参考](fonts/fallback-chain.zh-CN.md) | — |
| 配置或部署 Fontconfig | [Fontconfig 配置](../configs/fontconfig/README.zh-CN.md) | [HiDPI 实测](rendering/hidpi-benchmarks.zh-CN.md) |
| 配置应用级 Layer 3 合成预设 | [Layer 3 应用预设](../configs/layer3/README.zh-CN.md) | [Layer 3 设计](../renderer/docs/design/layer3-compositing.md) |
| 调整 HiDPI / FreeType 行为 | [HiDPI 实测](rendering/hidpi-benchmarks.zh-CN.md) | [四层模型](rendering/four-layer-model.zh-CN.md) |
| 理解 macOS 字体渲染的移植边界 | [四层模型](rendering/four-layer-model.zh-CN.md) | [渲染器说明](../renderer/README.zh-CN.md) |
| 理解与修改渲染器 | [技术规格](../renderer/docs/spec.md) | [渲染器说明](../renderer/README.zh-CN.md)、[Layer 2 设计](../renderer/docs/design/layer2-smoothing.md)、[Layer 1 设计](../renderer/docs/design/layer1-typography.md)、[Layer 3 设计](../renderer/docs/design/layer3-compositing.md)、[逆向记录](../renderer/docs/re-findings.md) |
| 使用 `hvgl2ot` 或查阅 HVF 格式 | [`hvgl2ot` 说明](../tools/hvgl2ot/README.zh-CN.md) | [HVF/HVGL 逆向记录](../tools/hvgl2ot/docs/re-findings.md) |
| 诊断 Layer 1 调用行为 | [`l1_probe` 说明](../renderer/tools/l1_probe/README.zh-CN.md) | [Layer 1 设计](../renderer/docs/design/layer1-typography.md) |

## 模块索引

### overview — 基线与速查

- [环境基线](overview/environment.md)：宿主与目标版本、运行库、构建工具、逆向工具路径。
- [核心结论速查](overview/cheatsheet.md)：常见结论的派生摘要。

### extraction — 从 macOS 资产到字体文件

- [rootfs / OTA 提取](extraction/rootfs-ota.zh-CN.md)
- [Cryptex 与 CoreText 回退链还原](extraction/cryptex-coretext-fallback.zh-CN.md)
- [MobileAsset 字体下载](extraction/mobileasset-font8.zh-CN.md)

### fonts — 字体盘点与 Linux 取舍

- [系统字体清单](fonts/system-font-catalog.zh-CN.md)
- [回退链参考](fonts/fallback-chain.zh-CN.md)
- [OpenType 审计](fonts/opentype-audit.zh-CN.md)
- [Linux 可用性分级](fonts/linux-usability.zh-CN.md)

### rendering — 渲染模型与实测

- [四层模型与移植边界](rendering/four-layer-model.zh-CN.md)
- [HiDPI 实测](rendering/hidpi-benchmarks.zh-CN.md)

## 项目与数据入口

- [渲染器说明](../renderer/README.zh-CN.md)：构建、安装、运行参数、工具链行为。
- [渲染器技术规格](../renderer/docs/spec.md)：范围、阶段、验收与待办。
- [Layer 2 设计](../renderer/docs/design/layer2-smoothing.md)：Hook、轮廓膨胀、FIR 与主题同步。
- [Layer 1 设计](../renderer/docs/design/layer1-typography.md)：`opsz`、`GRAD`、`YAXS`、`trak` 与合成粗体。
- [Layer 3 设计](../renderer/docs/design/layer3-compositing.md)：`QuartzCore`/Metal 合成与 Linux Toolkit 集成边界。
- [渲染器逆向记录](../renderer/docs/re-findings.md)：符号、地址、公式与实测证据。
- [Fontconfig 配置](../configs/fontconfig/README.zh-CN.md)：模块职责、部署步骤与隐蔽坑点。
- [Layer 3 应用预设](../configs/layer3/README.zh-CN.md)：Firefox、Kitty、Ghostty 与 GTK4 的非侵入式预设。
- [数据清单与迁移记录](../data/fonts/manifests/README.md)：数量、SHA-256、重复审计、路径映射。
- [`l1_probe`](../renderer/tools/l1_probe/README.zh-CN.md)：Layer 1 诊断预加载库。
- [`hvgl2ot` 离线编译器说明](../tools/hvgl2ot/README.zh-CN.md)：构建、CLI 用法与 `glyf`/`VARC` 后端差异。
- [HVF/HVGL 逆向记录](../tools/hvgl2ot/docs/re-findings.md)：`hvgl`/`hvpm` 格式与数学语义。

## 单一事实来源

| 事实类别 | 权威出处 |
|---|---|
| 环境版本、外部工具路径 | [环境基线](overview/environment.md) |
| 数据数量、哈希、去重与迁移记录 | [数据清单说明](../data/fonts/manifests/README.md) |
| 系统字体分类与逐字体介绍 | [系统字体清单](fonts/system-font-catalog.zh-CN.md) |
| CoreText 回退关系 | [回退链参考](fonts/fallback-chain.zh-CN.md) |
| Fontconfig 行为与部署 | [Fontconfig 配置](../configs/fontconfig/README.zh-CN.md) |
| Layer 3 应用级配置预设 | [Layer 3 应用预设](../configs/layer3/README.zh-CN.md) |
| 渲染器运行参数与使用方式 | [渲染器说明](../renderer/README.zh-CN.md) |
| 渲染器设计契约与验收 | [渲染器技术规格](../renderer/docs/spec.md) |
| 渲染器 Layer 1 / Layer 2 / Layer 3 实现设计 | [Layer 1 设计](../renderer/docs/design/layer1-typography.md)、[Layer 2 设计](../renderer/docs/design/layer2-smoothing.md)、[Layer 3 设计](../renderer/docs/design/layer3-compositing.md) |
| 渲染器逆向证据 | [渲染器逆向记录](../renderer/docs/re-findings.md) |
| `hvgl2ot` 离线编译器说明与 CLI | [`hvgl2ot` 说明](../tools/hvgl2ot/README.zh-CN.md) |
| HVF/HVGL 格式与算法 | [工具逆向记录](../tools/hvgl2ot/docs/re-findings.md) |
| 可变字体、私有轴与私有/AAT 表支持边界 | [OpenType 审计](fonts/opentype-audit.zh-CN.md) |

## 文档约定

- 代码块、表格和命令中的路径默认相对仓库根目录；Markdown 链接相对当前文件。
- 一个主题只保留一个权威文件；概览和速查只写结论并链接，不复制长表格。
- `spec.md` 负责设计契约，`re-findings.md` 负责证据，本目录负责跨项目知识。
- 移动或重命名文档时同步更新仓内链接，并检查没有遗留旧路径。
- 语言分层：面向读者的文档默认使用英文，并提供对应的 `*.zh-CN.md` 翻译（以及 `NOTICE` / `NOTICE.zh-CN.md`）；面向维护者与内部工作的文档（`docs/overview/cheatsheet.md`、`docs/overview/environment.md`、`data/fonts/manifests/README.md`、`renderer/docs/spec.md`、`renderer/docs/design/*.md`、`renderer/docs/re-findings.md`、`tools/hvgl2ot/docs/re-findings.md` 以及内部工作区/模块规范）仅维护英文单版本。
