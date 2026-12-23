# AGENTS.md — macos_fonts 工作区

> 适用于整个仓库。`renderer/AGENTS.md` 在其目录内叠加生效。

## 开始前先读

- [README.md](README.md)：项目概览与快速开始。
- [docs/README.md](docs/README.md)：知识库导航与单一事实来源表。
- [核心结论速查](docs/overview/cheatsheet.md)：常见结论的派生摘要。
- 修改 renderer 前：先读 [renderer/AGENTS.md](renderer/AGENTS.md)，再读 [spec.md](renderer/docs/spec.md)、[Layer 2 设计](renderer/docs/design/layer2-smoothing.md) / [Layer 1 设计](renderer/docs/design/layer1-typography.md)，以及对应源码、测试和 [re-findings.md](renderer/docs/re-findings.md)。
- 数据审计与移动：[数据清单说明](data/fonts/manifests/README.md)。

## 本地工作区数据布局

以下为本机工作区目录约定（其中仅 `manifests/` 与 `coretext/` 受 Git 跟踪，其余均被 `.gitignore` 忽略；数量、SHA-256 与迁移记录见 [数据清单说明](data/fonts/manifests/README.md)）：

| 路径 | Git 状态 | 用途 |
|---|---|---|
| `data/fonts/catalog/` | 忽略 | 运行时唯一字体源；由 Fontconfig 部署使用 |
| `data/fonts/provenance/macos-system/` | 忽略 | macOS 原始系统字体快照；只读 |
| `data/fonts/manifests/` | 跟踪 | 校验和、归档审计与路径迁移记录 |
| `data/coretext/` | 跟踪 | CoreText 回退字典 JSON |
| `data/macos-rootfs/` | 忽略 | 测试与逆向用 rootfs（`renderer/tests/render_compare.py` 支持 `MACSMOOTH_FONT_ROOT` 覆盖） |
| `data/dyld-cache/` | 忽略 | 提取的 dyld shared cache |

> 兼容软链：本机 `renderer/macos_rootfs` 指向 `../data/macos-rootfs`（被 `.gitignore` 忽略），仅用于旧手动命令兼容；Meson 默认通过 `-Dfont_root` 定位字体数据。

## 硬性规则

- `data/fonts/provenance/` 是只读来源区，不修改、不重命名、不删除。
- 字体二进制、rootfs、dyld cache 和构建产物不进入 Git；文本资料纳入版本控制：`data/fonts/manifests/` 清单与迁移记录、`data/coretext/` CoreText 回退字典，以及 `renderer/docs/re-findings.md`、`tools/hvgl2ot/docs/re-findings.md`。提交前查看 `git status`，不要把大文件或本地提取的二进制产物加入索引。
- 不要对 `data/macos-rootfs/`、`data/dyld-cache/`、`data/fonts/catalog/` 做全量文本搜索或遍历；按精确路径检查目标文件。
- 一个事实只保留一个权威出处：
  - 环境版本、外部路径：[docs/overview/environment.md](docs/overview/environment.md)。
  - 数据数量、哈希、迁移：[data/fonts/manifests/README.md](data/fonts/manifests/README.md)。
  - renderer 使用与运行参数：[renderer/README.md](renderer/README.md)。
  - renderer 设计契约与验收：[renderer/docs/spec.md](renderer/docs/spec.md)。
  - 组件实现设计：[Layer 2](renderer/docs/design/layer2-smoothing.md)、[Layer 1](renderer/docs/design/layer1-typography.md)、[Layer 3](renderer/docs/design/layer3-compositing.md)（应用预设见 [configs/layer3/README.md](configs/layer3/README.md)）。
  - Fontconfig 配置与部署：[configs/fontconfig/README.md](configs/fontconfig/README.md)。
  - `hvgl2ot` 离线编译器说明：[tools/hvgl2ot/README.md](tools/hvgl2ot/README.md)。
  - 逆向证据：[renderer/docs/re-findings.md](renderer/docs/re-findings.md) 与 [tools/hvgl2ot/docs/re-findings.md](tools/hvgl2ot/docs/re-findings.md)。
  - 可变字体、Apple 私有表与非标准轴支持边界：[docs/fonts/opentype-audit.md](docs/fonts/opentype-audit.md)。
- 摘要、速查和 README 可以引用结论，但必须链接到权威文档；不要维护第二份长表格。
- 修改文档时同步更新仓内 Markdown 链接；移动文档或数据时更新迁移映射。
- 新增长期知识时先归入 `docs/` 的现有模块并更新 [docs/README.md](docs/README.md)；不要新建大而全的单文件合集。
- 文档语言分层：工作区知识库与 Fontconfig 配置文档（根 `README.md`、`AGENTS.md`、`docs/`、`configs/fontconfig/`）使用中文；源码模块技术文档（`renderer/`、`configs/layer3/`、`tools/hvgl2ot/`）使用英文。
- 面向读者的 `README.md` 与 `docs/README.md` 不放 agent 规约或仅本机存在的目录树；agent 约束与本地数据布局统一维护在 `AGENTS.md` / `renderer/AGENTS.md`。
- renderer 的系统包、`LD_PRELOAD`、FreeType/HarfBuzz 约束见 [renderer/AGENTS.md](renderer/AGENTS.md)；不要绕过这些规则。

## 常用校验

```bash
# renderer
meson compile -C renderer/build
meson test -C renderer/build --print-errorlogs

# hvgl2ot
meson compile -C tools/hvgl2ot/build
meson test -C tools/hvgl2ot/build --print-errorlogs
```

- 代码改动还要满足 [renderer/docs/spec.md](renderer/docs/spec.md) 的验收标准；sanitizer 环境见 [环境基线](docs/overview/environment.md)。
- 只改文档时，检查本地 Markdown 链接和 `git diff --check`。
