# `hvgl2ot` — 离线 `hvgl` → OpenType 编译器

[English](README.md) | **简体中文**

独立的离线编译器，将 Apple 私有的分层可变字形（`hvgl` / `hvpm`，见于原版 macOS 27 `PingFangUI.ttc`）转换为标准 OpenType **`glyf` + `gvar`** 或 ISO OFF Ed. 5 **`VARC`** 字体。

> **隔离边界**：`hvgl2ot` 与 `renderer/`（`libft_macsmooth.so`）完全独立，无任何构建或运行时依赖。见 [../../renderer/docs/spec.md](../../renderer/docs/spec.md) §1。

## 构建与测试

### 前置依赖（Fedora）

```bash
sudo dnf install meson gcc pkg-config
# Optional (enables --verify, backend_glyf, and backend_varc real-font checks):
sudo dnf install freetype-devel harfbuzz-devel
```

### 构建并运行测试

在仓库根目录执行：

```bash
meson setup tools/hvgl2ot/build tools/hvgl2ot
meson compile -C tools/hvgl2ot/build
meson test -C tools/hvgl2ot/build --print-errorlogs
```

测试通过 `-Dfont_root` 定位 `PingFangUI.ttc`（默认 `../../data/macos-rootfs`，相对于 `tools/hvgl2ot/`）。若资产位于其他路径，可用 `-Dfont_root=/absolute/path/to/macos-rootfs` 覆盖。

## CLI 用法

`hvgl2ot` 构建时设置 `install: false`（二进制位于 `tools/hvgl2ot/build/hvgl2ot`）。在仓库根目录执行：

```bash
# Inspect hvgl/hvpm header, part statistics, and fvar axes
./tools/hvgl2ot/build/hvgl2ot --info -i <input.ttc|ttf>

# Evaluate and dump a single glyph outline at normalized coordinates
./tools/hvgl2ot/build/hvgl2ot --dump-glyph <gid> [--coords c0,c1,...] -i <input.ttc|ttf>

# Compile hvgl -> OpenType (glyf+gvar or VARC)
./tools/hvgl2ot/build/hvgl2ot --format <glyf|varc> -i <input.ttc|ttf> -o <output.ttc|ttf> \
  [--gvar-tol 1.0] [--varc-tol 1.0] [--glyph-limit N] \
  [--verify] [--verify-tol 6.0] [--verify-samples 256]
```

- `--verify`、`--verify-tol` 与 `--verify-samples` 需要链接 `freetype2`（`VARC` 交叉校验还需 `harfbuzz`）。

## 后端对比（`glyf` vs `varc`）

| 后端 | 输出格式 | 兼容性与权衡 |
| :--- | :--- | :--- |
| **`glyf`** | 标准 `glyf` + `gvar` | 广泛兼容 FreeType、HarfBuzz、Fontconfig 及各大浏览器。针对非线性 `BlendType` / 螺旋运动（screw-motion）数学运算，采用自适应一维中间 tuple 细化将中点误差控制在容差以内。 |
| **`varc`** | ISO OFF Ed. 5 `VARC` | 通过 DAG 紧凑复用内部组件。面向 FreeType 2.15+ / HarfBuzz 原生 `VARC` 支持；以 `HIDDEN_AXIS` 私有轴扩展 `fvar`、`avar` 与 `HVAR`/`VVAR`/`MVAR` 的 `VariationRegionList`，确保 FreeType 准确索引叶子轴。 |

## 参考资料

- 二进制格式、`libhvf.dylib` 符号、数学公式及 `PingFangUI.ttc` 实测发现：[docs/re-findings.md](docs/re-findings.md)。
- 工作区私有表与钩子边界：[../../docs/fonts/opentype-audit.zh-CN.md](../../docs/fonts/opentype-audit.zh-CN.md) §5。
- Renderer 验收与路线图追踪：[../../renderer/docs/spec.md](../../renderer/docs/spec.md)。
