# 环境基线

> 范围：本工作区实测过的宿主环境、构建依赖和外部工具路径。版本变化时更新本文件，其他文档链接到这里。

## 主机与目标

- **宿主系统**：Fedora Linux（`fc46` Rawhide，`x86_64`，Wayland / Niri）
- **显示**：189.4 PPI HiDPI
- **macOS 目标**：macOS 27（`26B7131`，`arm64e`）

## 运行库与构建工具

| 组件 | 当前实测版本（`fc46`） |
|---|---|
| `freetype` | `2.15.0-2.fc46`；开发头文件 `freetype2` `26.7.20` |
| `harfbuzz` | `15.2.0-1.fc46`；开发头文件 `15.2.0` |
| `fontconfig` | `2.18.4-1.fc46`；开发头文件 `2.18.4` |
| `cairo` | `1.18.6-1.fc46` |
| `qt6-qtbase` | `6.12.1-1.fc46` |
| `gtk4` | `4.25.1-2.fc46` |
| `firefox` | `162.0.2-1.fc46` |
| GCC / Clang | `16.2.1` / `23.1.8` |
| Meson / Ninja / pkg-config | `1.12.1` / `1.13.2` / `2.5.1` |

> 注：早期 Phase 0–3 的 HiDPI 基准测试（见 [hidpi-benchmarks.md](../rendering/hidpi-benchmarks.md)）及部分工具包探针记录采自升级前的 `fc45`（`freetype-2.14.3-3.fc45`、`harfbuzz-15.0.0-2.fc45`、`gtk4-4.24.2-2.fc45`、`firefox-162.0-1.fc45`、`Clang 23.1.6`）。

## 逆向与提取工具

- **`liblzraven` 解码器**：`/home/loocul/项目/liblzraven/build/lzraven_dec`
- **原始 OTA/rootfs 来源**：`/home/loocul/下载/macos_rootfs`
- **Cryptex 增量包**：`/home/loocul/下载/macos_rootfs/26B7131__MacOS/AssetData/payloadv2/image_patches/cryptex-system-arm64e.x1`
- `ipsw`、`dsc_extractor`、`patchelf` 不在宿主 `PATH` 中；`dyld_shared_cache` 提取使用了 IDA Pro / `lzraven_dec`。

## 测试与 Sanitizer

- GCC sanitizer runtime RPM（`libasan` / `libubsan` / `libtsan`）未安装；sanitizer 构建使用 Clang `23.1.8`。
- Asan + UBSan：`CC=clang`，`-Db_sanitize=address,undefined -Db_lundef=false`；运行 LD_PRELOAD 测试时设置 `ASAN_OPTIONS=verify_asan_link_order=0:halt_on_error=1:abort_on_error=1`。
- TSan：`CC=clang`，`-Db_sanitize=thread -Db_lundef=false`。
- 具体构建与测试命令见 [renderer README](../../renderer/README.md)，验收条目见 [renderer spec](../../renderer/docs/spec.md)。

## 相关工作流

- 构建 rootfs 与字体提取：[rootfs / OTA 提取](../extraction/rootfs-ota.md)
- CoreText 回退链还原：[Cryptex 与回退链](../extraction/cryptex-coretext-fallback.md)
- HiDPI 实测参数：[FreeType 与 Fontconfig 实测](../rendering/hidpi-benchmarks.md)

项目结构与快速开始见根 [README](../../README.md)，字体校验清单见 [数据清单说明](../../data/fonts/manifests/README.md)。
