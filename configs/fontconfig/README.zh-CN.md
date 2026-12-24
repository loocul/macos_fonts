# 模块化 Fontconfig 配置说明

[English](README.md) | **简体中文**

本目录采用 `conf.avail/`（模块仓库）+ `conf.d/`（软链接启用）结构设计，专门匹配本地准备的 `data/fonts/catalog/` 字体集合与 **189.4 PPI HiDPI** 屏幕。

> 本仓库不包含字体二进制；部署前请先参考 [rootfs / OTA 提取](../../docs/extraction/rootfs-ota.zh-CN.md) 与 [系统字体清单](../../docs/fonts/system-font-catalog.zh-CN.md) 在本地准备好字体集合。

## 一、模块职责与启用状态

| 模块文件 | 阶段 | 默认状态 | 职责说明 |
|---|---|---|---|
| `00-rejects.conf` | `scan` | **已启用** | 屏蔽 `99_Disabled_Conflicts/`（内含可选禁用 `05_Historical_Noto/` 的注释开关） |
| `05-scan-lastresort.conf` | `scan` | **已启用** | 清空 `.LastResort` 的虚报语言标记并降权，确保其永远沉在回退链最后一位 |
| `10-rendering-hidpi.conf` | `font` | **已启用** | 189.4 PPI 高分屏参数：`antialias=true`、`hinting=false`、`hintnone`、`rgba=none`、`embeddedbitmap=false` |
| `20-apple-aliases.conf` | `pattern` | **已启用** | 桥接 `-apple-system`、`system-ui`、`SF Pro`、`New York`、`ui-*`、`Calibri`；不劫持 `Arial`/`Helvetica`/`Times New Roman` |
| `25-compat-windows.conf` | `pattern` | **已启用** | 仅映射 Windows 专属字体（`微软雅黑`/`黑体`→`.PingFang UI SC`、`宋体`→`Songti SC`、`楷体`→`LXGW WenKai`、`Segoe UI`、`Consolas`）；排在回退链之前以便泛型族完整展开 |
| `30-lang-cjk.conf` | `pattern` | **已启用** | 按 `zh-cn`/`zh-sg`/`zh-hans`/`zh-tw`/`zh-hant`/`zh-hk`/`zh-mo`/`ja`/`ko` 动态锁定各自首选 CJK 字体与标点回退层 |
| `31-lang-scripts.conf` | `pattern` | **已启用** | 阿拉伯、乌尔都(`DecoType`)、希伯来、格鲁吉亚、亚美尼亚、泰文(`ThonburiUI`)、印度 9 文(`SFIndia`)、藏/缅/高/老/僧语言优先规则 |
| `40-fallback-sans.conf` | `pattern` | **已启用** | `sans-serif` 完整 macOS 27 (`26B7131`) 原版回退链 |
| `41-fallback-serif.conf` | `pattern` | **已启用** | `serif` 完整回退链（`.New York` → `Times` → `Songti` / `Hiragino Mincho` / `AppleMyungjo`） |
| `42-fallback-mono.conf` | `pattern` | **已启用** | `monospace` 回退链（`Maple Mono NF CN` 领衔 → `SF Mono` → `Menlo` → CJK → `Ayuthaya` → `common` 尾部） |
| `43-fallback-cursive-fantasy.conf` | `pattern` | **已启用** | `cursive` / `fantasy`（`LXGW WenKai` 排在 `Kaiti SC` 之前，补齐 `common` 尾部） |
| `45-pingfang-variable.conf` | `pattern` | **已启用** | 互斥开关 A：优先使用可变版 `.PingFang UI SC/TC/HK/MO`（`PingFangUI.ttc`），并统一无点号 `PingFang UI *` 别名；排在回退链之后以便覆盖全部规则 |
| `45-pingfang-static.conf` | `pattern` | 备用未启用 | 互斥开关 B：优先切回静态版 `PingFang SC/TC/HK/MO`（`PingFang.ttc`）；排在回退链之后确保生效 |
| `50-emoji-apple.conf` | `pattern/font` | **已启用** | 互斥开关 A：优先 `Apple Color Emoji`（独立放行 `embeddedbitmap=true`）→ `Noto Color Emoji`，并绑定 `STIX Two Math` |
| `50-emoji-noto.conf` | `pattern/font` | 备用未启用 | 互斥开关 B：改用 `Noto Color Emoji`（COLRv1）优先 |

> 提醒：修改 `00-*` 或 `05-*` 后需运行 `fc-cache -f`；修改 `10-*` 至 `50-*` 立即生效。

---

## 二、迁入正式用户目录的操作步骤

1. **备份旧配置与旧字体目录**（防止与原 `~/.config/fontconfig/fonts.conf` 及已有手动字体目录冲突）：
   ```bash
   mv ~/.config/fontconfig ~/.config/fontconfig.bak.$(date +%Y%m%d)
   mkdir -p ~/.local/share/fonts.bak
   # 示例：按你实际存在的旧字体目录名替换
   mv ~/.local/share/fonts/{Apple,Google,MapleMono-NF-CN-unhinted} ~/.local/share/fonts.bak/ 2>/dev/null || true
   ```
2. **部署字体集合与配置**（以下命令均从仓库根目录执行；`data/fonts/catalog` 为你在本地准备好的字体集合目录）：
   ```bash
   cp -a data/fonts/catalog ~/.local/share/fonts/macos_bundle
   cp -a configs/fontconfig ~/.config/fontconfig
   ```
3. **重建缓存并自检**：
   ```bash
   fc-cache -fv
   fc-match "sans-serif:lang=zh-cn"
   fc-match "monospace:lang=zh-cn"
   fc-match "emoji"
   fc-match -s "sans-serif:lang=zh-cn" | tail -n 5
   ```

## 三、如何切换互斥开关

- **切到静态苹方**：
  ```bash
  rm ~/.config/fontconfig/conf.d/45-pingfang-variable.conf
  ln -s ../conf.avail/45-pingfang-static.conf ~/.config/fontconfig/conf.d/45-pingfang-static.conf
  ```
- **切到 Noto Color Emoji (COLRv1)**：
  ```bash
  rm ~/.config/fontconfig/conf.d/50-emoji-apple.conf
  ln -s ../conf.avail/50-emoji-noto.conf ~/.config/fontconfig/conf.d/50-emoji-noto.conf
  ```

## 四、已验证的隐蔽坑点

以下三个问题已在沙箱和真实查询中复现并解决。

1. **Pitfall A：`LANG=zh_CN.UTF-8` 导致所有语言查询被简体中文劫持**
   - **根因**：Fontconfig 会自动把宿主的 `LANG` 环境变量（`zh-cn`）作为第 2 候选语言注入每个查询 Pattern；而默认 `<test name="lang" compare="contains">` 的 `qual` 为 `any`，导致 `fc-match "sans-serif:lang=ja"` 也会命中 `zh-cn` 规则；此外先执行的 `prepend` 会压过后续规则。
   - **解法**：将按语言分流规则（`30-lang-cjk.conf`、`31-lang-scripts.conf`）排在通用回退（`40-fallback-*.conf`）**之前**，并强制使用 `<test qual="first" name="lang" compare="contains">` 只匹配首选请求语言。
2. **Pitfall B：`LastResort.otf` 截断整条回退链**
   - **根因**：`cmap format 13` 让 Fontconfig 在扫描缓存时误以为 `LastResort.otf` 支持全世界所有语言，`fc-match -s` 会直接只返回 1 项并提前终止。
   - **解法**：`05-scan-lastresort.conf` 在 `target="scan"` 阶段覆盖其属性——置空 `lang`（`<langset/>`）、设为 `symbol=true`、`width=ultraexpanded`、`weight=black`、`slant=oblique`。沙箱验证它在 199 个回退候选字体中严格沉底于 `199/199`。
3. **Pitfall C：全局关点阵误杀 `Apple Color Emoji` 与命令行连字符解析**
   - 全局设 `embeddedbitmap=false` 会让基于 `sbix` 的 `Apple Color Emoji` 完全失效，必须在 `50-emoji-apple.conf` 单独赋 `embeddedbitmap=true`。
   - 测试 `-apple-system` 时必须加 `--` 分隔参数（`fc-match -- -apple-system`），否则会被当作 CLI flag 解析。

相关实测数据见 [HiDPI 实测](../../docs/rendering/hidpi-benchmarks.zh-CN.md)。
