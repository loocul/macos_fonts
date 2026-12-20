# AGENTS.md — macos_fonts 工作区

> 适用于整个仓库。`renderer/AGENTS.md` 在其目录内叠加生效。

## 开始前先读

- [README.md](README.md)：目录地图、数据层、快速开始。
- [docs/README.md](docs/README.md)：知识库导航与单一事实来源表。
- 修改 renderer 前：先读 [renderer/AGENTS.md](renderer/AGENTS.md)，再读 [spec.md](renderer/docs/spec.md)、[Layer 2 设计](renderer/docs/design/layer2-smoothing.md) / [Layer 1 设计](renderer/docs/design/layer1-typography.md)，以及对应源码、测试和 [re-findings.md](renderer/docs/re-findings.md)。
- 数据审计与移动：[数据清单说明](data/fonts/manifests/README.md)。

## 硬性规则

- `data/fonts/provenance/` 是只读来源区，不修改、不重命名、不删除。
- 字体二进制、rootfs、dyld cache 和构建产物不进入 Git；文本资料纳入版本控制：`data/fonts/manifests/` 清单与迁移记录、`data/coretext/` CoreText 回退字典，以及 `renderer/docs/re-findings.md`、`tools/hvgl2ot/docs/re-findings.md`。提交前查看 `git status`，不要把大文件或本地提取的二进制产物加入索引。
- 不要对 `data/macos-rootfs/`、`data/dyld-cache/`、`data/fonts/catalog/` 做全量文本搜索或遍历；按精确路径检查目标文件。
- 一个事实只保留一个权威出处：
  - 环境版本、外部路径：[docs/overview/environment.md](docs/overview/environment.md)。
  - 数据数量、哈希、迁移：[data/fonts/manifests/README.md](data/fonts/manifests/README.md)。
  - renderer 使用与运行参数：[renderer/README.md](renderer/README.md)。
  - renderer 设计契约与验收：[renderer/docs/spec.md](renderer/docs/spec.md)。
  - 组件实现设计：[Layer 2](renderer/docs/design/layer2-smoothing.md)、[Layer 1](renderer/docs/design/layer1-typography.md)。
  - 逆向证据：[renderer/docs/re-findings.md](renderer/docs/re-findings.md) 与 [tools/hvgl2ot/docs/re-findings.md](tools/hvgl2ot/docs/re-findings.md)。
- 摘要、速查和 README 可以引用结论，但必须链接到权威文档；不要维护第二份长表格。
- 修改文档时同步更新仓内 Markdown 链接；移动文档或数据时更新迁移映射。
- 新增长期知识时先归入 `docs/` 的现有模块并更新 [docs/README.md](docs/README.md)；不要新建大而全的单文件合集。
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
