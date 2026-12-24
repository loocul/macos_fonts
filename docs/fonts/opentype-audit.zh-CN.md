# macOS 27 字体 OpenType 审计：可变字体、私有轴与私有 SFNT 表

[English](opentype-audit.md) | **简体中文**

> 范围：对 639 个系统字体快照的轮廓格式、可变字体轴、私有/AAT SFNT 表以及 `SFIndia.ttc` 做结构化盘点。

## 1. 轮廓格式总览（原始系统 639 vs 运行时 640）

| 轮廓类型 | 原始快照 (`macos-system/`, 639) | 运行时合集 (`catalog/`, 640) | 说明 |
|---|---:|---:|---|
| TrueType (`glyf`) | 445 | 454 | 主力桌面与系统 UI 字体（含替换后的非 `hvgl` 可变 `PingFangUI.ttc`） |
| OpenType CFF (`CFF `) | 189 | 183 | `SF-Mono-*.otf`、`STIX*`、`ToppanBunkyu*`、日文手写/圆体 OTF 等 |
| OpenType `CFF2` 可变体 | 3 | 3 | `SFIndia.ttc`（9 face）、`NovemberIndia.otf`、`OctoberIndia.otf` |
| Apple 私有 `hvgl` | **1** | **0** | 原版 `PingFangUI.ttc`（已从运行时替换移除） |
| 纯点阵（`bdat`/`bloc` 无轮廓） | **1** | **0** | `NISC18030.ttf`（已从运行时剔除） |

## 2. 全部 39 个原始可变字体（`fvar`）盘点

OpenType 五大标准注册轴为：`wght`（字重）、`wdth`（字宽）、`opsz`（光学字号）、`ital`（真斜体）、`slnt`（倾斜度）。

### A. 含非标准私有轴的 13 个 Apple 可变字体（共 5 个私有轴）

| 文件名（原始快照） | Face 数 | 私有轴 `[min : def : max]` | `HIDDEN` | 同步包含的标准轴 `[min : def : max]` |
|---|---:|---|---:|---|
| `SFNS.ttf` | 1 | `GRAD [400 : 400 : 1000]` | 是 | `wdth [30:100:150]`, `opsz [17:28:96]`, `wght [1:400:1000]` |
| `SFNSItalic.ttf` | 1 | `YAXS [400 : 400 : 1000]` | 是 | `opsz [17:28:28]`, `wght [1:400:1000]` |
| `SFNSRounded.ttf` | 1 | `GRAD [400 : 400 : 1000]` | 是 | `wght [1:400:1000]` |
| `SFNSMono.ttf` | 1 | `YAXS [294.67 : 294.67 : 900]` | 是 | `wght [294.67:294.67:900]` |
| `SFNSMonoItalic.ttf` | 1 | `YAXS [294.67 : 294.67 : 900]` | 是 | `wght [294.67:294.67:900]` |
| `SFMono-Terminal.ttf` | 1 | `YAXS [294.67 : 294.67 : 900]` | 是 | `wght [294.67:294.67:900]` |
| `SFMonoItalic-Terminal.ttf` | 1 | `YAXS [294.67 : 294.67 : 900]` | 是 | `wght [294.67:294.67:900]` |
| `SFCompact.ttf` | 1 | `GRAD [400 : 400 : 1000]` | 是 | `opsz [19:19:20]`, `wght [1:1000:1000]` |
| `SFCompactItalic.ttf` | 1 | `GRAD [400 : 400 : 1000]` | 是 | `opsz [19:19:19]`, `wght [1:1000:1000]` |
| `NewYork.ttf` | 1 | `GRAD [0 : 0 : 1]` | 是 | `opsz [12:256:256]`, `wght [400:400:1000]` |
| `NewYorkItalic.ttf` | 1 | `GRAD [0 : 0 : 1]` | 是 | `opsz [12:256:256]`, `wght [400:400:1000]` |
| `ADTNumeric.ttc` | 12 | `GRAD [400:400:1000]`（隐藏）、`HGHT [100:100:500]`（**公开**）、`SOFT [0:70:100]`（**公开**） | 见左 | `wdth [30:100:150]`, `wght [1:400:1000]`, `opsz [12:256:256]` |
| **原版** `PingFangUI.ttc`（`hvgl=True`） | 32 | `WDTH [1 : 500 : 1000]`、`HGHT [1 : 500 : 1000]` | 均为是 | `wght [100:501:900]` |

- **5 个私有轴语义**：
  - `GRAD`（Grade）：不改变前进宽度与排版折行前提下的视觉粗细微调（深色模式补偿、辅助功能加粗、`ADTNumeric` 的 `G1–G4` 档位）；
  - `YAXS`：斜体与等宽 SF 家族的内部纵向/结构比例补偿轴；
  - `HGHT`：锁屏自适应数字（`ADTNumeric.ttc`）及原版 `PingFangUI` 的字框高度调节轴；
  - `SOFT`：仅 `ADTNumeric.ttc` 中的 `.New York Soft Numeric`（4 个字面），调节数字转角圆润度；
  - `WDTH`（全大写）：原版 `PingFangUI.ttc` 专有隐藏宽度轴（标准轴为小写 `wdth`）。
- **运行时替换版 `PingFangUI.ttc` 说明**：`data/fonts/catalog/01_Apple_UI/PingFang_Variable/PingFangUI.ttc` 为外部提取转换的非 `hvgl` 版本（`PingFangUI.tahoe.26.4.1.wght.wdth.ttc`），含 5 个字面（`PingFang UI SC/TC/HK/MO/JA`），仅使用标准 `glyf`/`gvar` 与标准轴 **`wght [100:500:900]`、`wdth [80:100:120]`**，Linux FreeType 完全可读。

### B. 其余 26 个仅含标准轴的可变字体（全量列表）

| 类别 | 文件名 | 含有的标准轴 `[min : def : max]` |
|---|---|---|
| Apple UI / 拉丁 | `ADTGaramond.ttf` | `wght [270:410:1000]`, `opsz [17:40:225]` |
| Apple UI / 拉丁 | `SFProRoundedStatusBar.ttf` | `wght [1:400:1000]`, `wdth [60:100:100]` |
| Apple UI / 拉丁 | `SFCompactRounded.ttf`, `SFCamera.ttf` | `wght [1:400:1000]` |
| Apple UI / 全球文字 | `SFArabic.ttf`, `SFArabicRounded.ttf` | `wght [1:400:1000]`, `opsz [17:28:80]` |
| Apple UI / 全球文字 | `SFArmenian.ttf`, `SFGeorgian.ttf`, `SFHebrew.ttf`, `SFIndia.ttc`（9 face, `CFF2`） | `wght [1:400:1000]`, `opsz [17:28:28]` |
| Apple UI / 全球文字 | `SFArmenianRounded.ttf`, `SFGeorgianRounded.ttf`, `SFHebrewRounded.ttf` | `wght [1:400:1000]` |
| Apple UI / 全球文字 | `ThonburiUI.ttc`（2 face） | `wght [300:400:700]` |
| Apple CoreText | `CJKSymbolsFallback.ttc`（10 face） | `wght [250:542:900]`, `opsz [19:20:20]` |
| 经典可变鼻祖 | `Skia.ttf` | `wght [0.48:1.0:3.2]`, `wdth [0.62:1.0:1.3]`（早期比例值非 CSS 100–900） |
| 数学 / 小语种 / Subsets | `STIXTwoText.ttf`, `STIXTwoText-Italic.ttf`, `Brill-Roman.ttf`*, `Brill-Italic.ttf`* | `wght [400:400:700]` |
| 数学 / 小语种 / Subsets | `KefaIII.ttf` | `wght [300:400:800]` |
| 数学 / 小语种 / Subsets | `NotoSansNagMundari-Regular.ttf` | `wght [400:400:700]` |
| 数学 / 小语种 / Subsets | `NotoSansSyriac-Regular.ttf` | `wght [100:400:900]` |
| 印度语可下载字体* | `NovemberBanglaTraditional.ttf`*, `NovemberIndia.otf`* (`CFF2`), `OctoberIndia.otf`* (`CFF2`) | `wdth [67:100:100]`, `wght [1:400:900]` |

> 注：带 `*` 的 5 个文件在原始系统快照的 `Subsets/` 中仅有名字预览，在 `catalog/` 中已替换为从 CDN 拉取的完整字体（`catalog/` 合计含 33 个可变字体文件：新增可变 `PingFangUI.ttc`、拉取了完整的 `November*`/`October*`/`Brill*`，同时去除了 `SFCompact*`/`SFCamera`/`ADTNumeric`/`SFProRoundedStatusBar` 等非桌面字体）。

## 3. 全部 34 个非标准 / Apple 私有 / AAT SFNT 表盘点（639 文件扫描）

按 OpenType 标准外实测检出的 34 个表标签分类如下：

1. **直接决定 Linux 兼容性的 Apple 私有 / 特殊字形表**：
   - `hvgl` + `cidg`（1 个：原版 `PingFangUI.ttc`）：Hierarchical Variable Glyphs，Linux FreeType < 2.15 无法解析。
   - `sbix` + `bgcl` + `cntr`（1 个：`Apple Color Emoji.ttc`）：Apple 嵌入式 PNG 位图彩色 Emoji；Fontconfig 若全局关闭 `embeddedbitmap=false`，必须对它单独设 `embeddedbitmap=true`，否则 Emoji 无法显示。
   - `COLR`（1 个：`SFCash-Chiseled.otf`）：Apple Pay/Cash 专用矢量彩色字体（系统内置唯一的 COLR 字体）。
   - `bdat` / `bloc` / `bhed`（6 个：`NISC18030.ttf` 仅此纯点阵表无矢量轮廓；其余 5 个为 `Geneva.ttf`、`Monaco.ttf`、`AppleMyungjo.ttf`、`Cochin.ttc`、`Courier New.ttf` 内嵌小字号清晰点阵）。
   - `cmap format 13`（1 个：`LastResort.otf`）：仅 7 个缺字占位框却映射几乎全部 Unicode 码位，Fontconfig 若不处理会直接截断 `fc-match -s` 回退链。
   - `strk`（1 个：`MacintoshSkeletal.otf`）：开机「hello」单线骨架动画字体，无正常封闭填充轮廓。
   - `CFF2`（3 个：`SFIndia.ttc`、`NovemberIndia.otf`、`OctoberIndia.otf`）：现代 CFF2 可变轮廓，FreeType + HarfBuzz 可正常渲染。
2. **Apple AAT 排版扩展表**（16 个标签，Linux 下现代 HarfBuzz 支持核心 `morx`/`kerx`/`trak`/`feat`/`ankr` 等，部分旧表如 `just`/`opbd`/`Zapf` 仅 CoreText 完整利用）：
   - `morx`（127）、`feat`（119）、`prop`（59）、`Zapf`（50）、`just`（45）、`trak`（37）、`bsln`（28）、`ltag`（25）、`fdsc`（18）、`kerx`（18）、`ankr`（13）、`fmtx`（5）、`lcar`（2）、`opbd`（2）、`xref`（2）、`clas`（1：`Skia.ttf`）。
3. **工具 / 历史遗留私有标签**（6 组）：
   - `FFTM`（33：FontForge 时间戳，`STIX*`）、`fond`（33：Classic Mac FOND 遗留表）、`TSIV`（6）、`MTfn`（3：Monotype）、`BUSG`/`SOPG`（1：`Futura.ttc`）、`CVTM`/`TPNM`（1：`AppleMyungjo.ttf`）、`LCCL`/`LCCN`（1：`Type Embellishments One LET.ttf`）。

## 4. `SFIndia.ttc` 专题结论

`SFIndia.ttc`（2.16 MB，`© 2025 Apple Inc.`，`CFF2`）是 macOS 新引入的印度多文字统一 UI 可变字体合集，包含 9 个家族名以 `.` 开头的字面，均带 `wght [1:400:1000]` + `opsz [17:28:28]` 与完整 9 档命名实例：

| Face | 家族名 | Unicode 区块 | 主区块覆盖 | 总字形数 |
|---:|---|---|---:|---:|
| 0 | `.SF Bangla` | `0980–09FF` | 94/96 (97.9%) | 637 |
| 1 | `.SF Devanagari` | `0900–097F` | 128/128 (100%) | 1,035 |
| 2 | `.SF Gujarati` | `0A80–0AFF` | 91/91 (100%) | 711 |
| 3 | `.SF Gurmukhi` | `0A00–0A7F` | 80/80 (100%) | 184 |
| 4 | `.SF Kannada` | `0C80–0CFF` | 90/92 (97.8%) | 602 |
| 5 | `.SF Malayalam` | `0D00–0D7F` | 118/118 (100%) | 199 |
| 6 | `.SF Odia` | `0B00–0B7F` | 91/91 (100%) | 517 |
| 7 | `.SF Tamil` | `0B80–0BFF` | 72/72 (+2 新码位) | 178 |
| 8 | `.SF Telugu` | `0C00–0C7F` | 100/101 (99.0%) | 880 |

关键特性：**零拉丁字母/数字**（ASCII 仅含空格 `U+0020` 与冒号 `U+003A`），必须作为后备层挂载在西文字体后；采用标准 OpenType `GSUB`/`GPOS` 而非 AAT `morx`，Linux HarfBuzz 可直接正常整形。

## 5. Linux 支持状态、Hook 可行性与无用表分级

> 本节为本工作区关于 Apple 私有表与非标准轴 Linux 支持状态及 `LD_PRELOAD` Hook 边界的权威出处；其他文档仅引用本节结论。

### 5.1 5 个非标准私有轴的支持与 Hook 边界

| 私有轴 | 涉及字体 | Linux 支持状态 | `LD_PRELOAD` Hook 可行性与结论 |
|---|---|---|---|
| `GRAD` | `SFNS*`、`NewYork*`、`SFCompact*`、`ADTNumeric.ttc` | **运行时完整支持** | 已在 `libft_macsmooth.so` 中归一化自动驱动，兼容异构设计范围（如 `[400..1000]` 与 `[0..1]`），联动深色/高对比度主题，并尊重调用方显式坐标与命名实例。 |
| `YAXS` | `SFNSItalic.ttf`、`SFNSMono*.ttf`、`SFMono*-Terminal.ttf` | **运行时完整支持** | 8 大 macOS 27 框架（`AppKit`/`CoreGraphics`/`CoreText`/`CoreUI`/`SwiftUI`/`UIFoundation`/`libFontParser`/`libhvf`）均无硬编码引用；实际为纯纵向字重补偿轴，直接烘焙在 `fvar` 命名实例中（见 [RE-10](../../renderer/docs/re-findings.md#re-10-private-variation-axes-wdth-hght-yaxs-across-8-macos-27-frameworks--linux-toolkit-audit)）。Qt6 通过命名实例原生生效；`libft_macsmooth.so`（`MACSMOOTH_YAXS=1`）为绕过命名实例的 Pango/Cairo/GTK4 调用方自动从 `fvar` 命名实例表分段线性插值补齐。 |
| `WDTH`（全大写） | 原版 `PingFangUI.ttc` | 仅离线保留 | 8 大 macOS 27 框架均为 **0 命中**（`CoreText` 仅映射小写 `'wdth'`）；仅在调用方显式传 FourCC 时经 `libFontParser` 按 `F2Dot14` 索引透传给 `HVF_set_axis_value`。离线由 [hvgl2ot](../../tools/hvgl2ot/docs/re-findings.md) 保留；运行时字体集已换用标准小写 `wdth` 转换版 `PingFangUI.ttc`，无需运行时 Hook。 |
| `HGHT` | `ADTNumeric.ttc`、原版 `PingFangUI.ttc` | 仅离线保留 / 无自动驱动 | 8 大 macOS 27 框架均为 **0 命中**（`libFontParser` 已知轴名表亦不含 `WDTH`/`HGHT`/`YAXS`）；仅在锁屏 UI 或调用方显式传 FourCC 时经通用可变字体管线生效（`ADTNumeric.ttc` 配套 `gvar`/`HVAR`/`VVAR`/`MVAR` 并已从运行时字体集剔除；原版 `PingFangUI.ttc` 仅改轮廓纵向比例且命名实例均固定为 `500`）。不适合底层 Hook。 |
| `SOFT` | `ADTNumeric.ttc` | 无自动驱动（字体已剔除） | 锁屏数字圆润度滑块，同属 UI 主动传入参数且对应字体已从运行时字体集剔除；不适合通过底层 Hook 驱动。 |

### 5.2 34 个非标准 / Apple 私有 / AAT 表的分级与 Hook 边界

1. **已解决或由 Linux 上游原生支持**：
   - `hvgl` / `hvpm`：离线由 [hvgl2ot](../../tools/hvgl2ot/docs/re-findings.md) 完整编译为 `glyf+gvar` 或 `VARC`；运行时 Hook 需拦截 `FT_Open_Face` 伪造占位 `glyf`/`loca`，且会被 Fontconfig 扫描、HarfBuzz 直读 SFNT 和静态链接应用（Chrome/Firefox/Electron）击穿，因此明确不做运行时 Hook（见 [renderer/AGENTS.md](../../renderer/AGENTS.md)）。
   - `sbix`（`Apple Color Emoji.ttc`）：FreeType 原生解码，配合 [Fontconfig 配置](../../configs/fontconfig/README.zh-CN.md) 单独开启 `embeddedbitmap=true`，并在 `libft_macsmooth.so` 通过 `FT_HAS_COLOR` 跳过轮廓膨胀。
   - `cmap format 13`（`LastResort.otf`）：由 `05-scan-lastresort.conf` 清空虚报语言标记并沉底，避免截断回退链。
   - `CFF2`（`SFIndia.ttc`、`NovemberIndia.otf`、`OctoberIndia.otf`）：FreeType + HarfBuzz 原生渲染。
   - `morx` / `feat` / `kerx`（实测 18 个字体全为 v2/v3，0 个 v4）/ `ankr`（13 个字体，v0）/ `trak`（37 个字体）：Linux HarfBuzz 15 已原生支持（验证细节见 [renderer/docs/re-findings.md](../../renderer/docs/re-findings.md) RE-4/RE-8）。动态链接 `libharfbuzz.so.0` 且漏传 `hb_font_set_ptem` 的应用理论上可 Hook 补齐，但 GTK4/Qt6 已传 `ptem`，而静态内置 HarfBuzz 的 Firefox 无法通过 `LD_PRELOAD` 拦截。
2. **架构上无法通过 FreeType / HarfBuzz Hook 完整实现（上层排版 / 编辑器 / 元数据层）**：
   - 段落与行布局表：`just`（45 字体，含 `TFont::GetTrackingFloor`）、`opbd`（2 字体）、`bsln`（28 字体）、`lcar`（2 字体）——依赖断行、行宽、跨 run 基线对齐或编辑器光标选区上下文，底层渲染 Hook 无法介入。
   - 查询与已被替代的元数据表：`Zapf`（50 字体，字形元数据索引）、`prop`（59 字体，Linux 统一由 Unicode/FriBidi/ICU/HarfBuzz 处理双向与镜像属性）、`ltag`（25 字体，旧式语言标签映射）。
3. **Apple 特殊场景专用（非通用 Linux 桌面文本渲染）**：
   - `strk`（`MacintoshSkeletal.otf` 开机 “hello” 单线骨架动画）、`bgcl` / `cntr`（`Apple Color Emoji.ttc` 私有辅助元数据，不影响 `sbix` PNG 渲染）、`cidg`（原版 `PingFangUI.ttc` 伴生索引，转码后无需保留）、`COLR`（系统内仅 `SFCash-Chiseled.otf` Apple Pay 专用彩色数字）。
4. **纯历史遗留与构建工具残留（对现代 Linux 渲染无用）**：
   - Classic Mac / 早期 AAT：`fond`（33）、`clas`（1：`Skia.ttf`）、`fdsc`（18）、`fmtx`（5）、`xref`（2）、`bdat` / `bloc` / `bhed`（纯点阵 `NISC18030.ttf` 已剔除；其余 5 字体内嵌低分屏点阵在 HiDPI 下由 `embeddedbitmap=false` 关闭，且 FreeType 本身已原生支持，无需 Hook）。
   - 工具与厂商残留：`FFTM`（33）、`TSIV`（6）、`MTfn`（3）、`BUSG` / `SOPG`（1）、`CVTM` / `TPNM`（1）、`LCCL` / `LCCN`（1）。
