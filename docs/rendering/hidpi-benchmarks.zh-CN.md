# 189.4 PPI HiDPI：FreeType 与 Fontconfig 实测

[English](hidpi-benchmarks.md) | **简体中文**

> 范围：Fedora 45 / `freetype-2.14.3` 在 189.4 PPI 下的 Fontconfig 与 FreeType 实测结果，以及对应的 macOS 对照参数。

## 1. 环境变量实测诊断

| 环境变量配置 | 宿主机实测结果 | 结论与建议 |
|---|---|---|
| `QT_NO_SYNTHESIZED_BOLD="1"` | `libQt6Gui.so.6` (`qt6-qtbase-6.12.1`) **确实识别**（Qt5 不识别）；用于避免可变字体（已含原生 Bold）叠加伪粗体导致糊字（QTBUG-112136） | **推荐保留** |
| `FREETYPE_PROPERTIES` 配在 `hintnone` 下 | `freetype-2.14.3`（20px 实测）：`SFNS`/`PingFangUI`/`MapleMono` **+0.0%（完全无效）**；仅 CFF `SF-Mono.otf` **+13.4%**，造成同屏 TTF/OTF 粗细割裂 | **`hintnone` 下禁止照搬** |
| 网传激进曲线 `500,400,1000,400,2500,400,4000,0`（配 `hintslight`） | 20px–34px 实测：`PingFangUI` 暴涨 **+23%~28%**，`MapleMono` 暴涨 **+26.7%**，在 Linux sRGB 混合下中文糊字、Nerd Font 图标撑变形 | **过激，不建议直接使用** |
| 温和 HiDPI 曲线 `500,200,1000,160,2500,140,4000,0`（配 `hintslight`） | 22px–34px（对应 189.4 PPI 下 8.5–13pt）实测：`SFNS` +2.7%~4.6%、`PingFangUI` +5.0%~8.6%、`SF-Mono` +3.7%~8.8%，TTF/OTF 增幅同步 | 若开启轻度加粗的最优温和曲线 |

## 2. `autohint` 与 `hinting`/`hintstyle` 细微差异实测

1. **`autohint` 必须保持 `false`**：
   - 在 `hintslight`（`FT_LOAD_TARGET_LIGHT`）下，FreeType 对 TrueType（`.ttf`/`.ttc`）已**自动**走 `autofitter`（`autohint=false` 与 `true` 逐像素完全一致），从而吃得到 `autofitter:no-stem-darkening=0`；
   - 反过来，对 OpenType CFF（`.otf`）如果把 `autohint` 改成 `true`（`FT_LOAD_FORCE_AUTOHINT`），会**强制踢掉 Adobe 原生 CFF 引擎**、降级成通用 autofitter 并使 `cff:*` 参数失效。
2. **`hinting=true hintstyle=hintnone` vs `hinting=false hintstyle=hintnone`**：
   - 在 Cairo / Qt / Skia / Firefox 的 `FcPatternGetBool` 读取逻辑里最终均等价于 `FT_LOAD_NO_HINTING`；但老旧或简陋程序可能只查其一，且系统默认 `/etc/fonts/conf.d/10-hinting-slight.conf` 会注入 `hintslight`，因此最稳妥的做法是**显式同时写死 `hinting=false` + `hintstyle=hintnone`**（或开 `hintslight` 时同时写 `hinting=true` + `hintstyle=hintslight`）。

## 3. `hintnone` 下 FreeType stem darkening 基准

以下数据在 `freetype-2.14.3-3.fc45.x86_64` 上直接测得。对应 Fontconfig 配置见 [Fontconfig 配置](../../configs/fontconfig/README.zh-CN.md)。

| 字体（格式） | `hintnone` + `FREETYPE_PROPERTIES` stem darkening | `hintslight` + 激进曲线（`400`） | 问题 |
| :--- | :---: | :---: | :--- |
| `SFNS.ttf`（TTF） | **+0.0%**（被绕过） | +13.6%（20px） | `FT_LOAD_NO_HINTING` 下 autofitter 不生效 |
| `PingFangUI.ttc`（TTF） | **+0.0%**（被绕过） | +25.3%（20px） | `hintnone` 下 autofitter 不生效；`400` 曲线在 `hintslight` 下过粗 |
| `MapleMono-NF-CN-Regular.ttf`（TTF） | **+0.0%**（被绕过） | +26.7%（20px） | 同上 |
| `SF-Mono-Regular.otf`（CFF） | **+13.4%**（生效） | +13.3%（20px） | `hintnone` 下 CFF 引擎仍会加粗，与 TTF 不一致 |

补充结论：

- 在 189.4 PPI 下，10–13 pt 的 UI/正文约为 26–34 物理像素；FreeType 默认的 `(500,400,1000,275,1333,275,2333,0)` 曲线到这个字号范围时，衰减到很小（`2333` = 2.333 px stem width）。
- 切到 `hintslight` 会增加垂直像素网格对齐，并强制 FreeType 走 autofitter，破坏无 hinting 的字形几何。
- 因此渲染器采用 `LD_PRELOAD` 在 `FT_LOAD_NO_HINTING` 路径直接做基于 macOS 推导的轮廓膨胀；设计见 [渲染器技术规格](../../renderer/docs/spec.md) 与 [逆向记录](../../renderer/docs/re-findings.md)。
