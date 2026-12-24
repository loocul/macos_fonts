# Modular Fontconfig Configuration

**English** | [简体中文](README.zh-CN.md)

This directory uses a `conf.avail/` (module repository) + `conf.d/` (symlink activation) layout tailored to the locally prepared `data/fonts/catalog/` font collection and a **189.4 PPI HiDPI** display.

> This repository does not include font binaries. Before deploying, prepare the local font collection following [rootfs / OTA extraction](../../docs/extraction/rootfs-ota.md) and the [system font catalog](../../docs/fonts/system-font-catalog.md).

## 1. Module Responsibilities and Default State

| Module File | Stage | Default State | Description |
|---|---|---|---|
| `00-rejects.conf` | `scan` | **Enabled** | Rejects `99_Disabled_Conflicts/` (includes a commented toggle to optionally disable `05_Historical_Noto/`) |
| `05-scan-lastresort.conf` | `scan` | **Enabled** | Clears spurious language tags on `.LastResort` and demotes it so it always sinks to the very end of the fallback chain |
| `10-rendering-hidpi.conf` | `font` | **Enabled** | 189.4 PPI HiDPI parameters: `antialias=true`, `hinting=false`, `hintnone`, `rgba=none`, `embeddedbitmap=false` |
| `20-apple-aliases.conf` | `pattern` | **Enabled** | Bridges `-apple-system`, `system-ui`, `SF Pro`, `New York`, `ui-*`, and `Calibri` without hijacking `Arial`, `Helvetica`, or `Times New Roman` |
| `25-compat-windows.conf` | `pattern` | **Enabled** | Maps Windows-specific fonts only (`微软雅黑` (Microsoft YaHei) / `黑体` (SimHei) → `.PingFang UI SC`, `宋体` (SimSun) → `Songti SC`, `楷体` (KaiTi) → `LXGW WenKai`, `Segoe UI`, `Consolas`); ordered before fallback chains so generic families expand cleanly |
| `30-lang-cjk.conf` | `pattern` | **Enabled** | Dynamically selects each locale's preferred CJK font and punctuation fallback layer for `zh-cn`/`zh-sg`/`zh-hans`/`zh-tw`/`zh-hant`/`zh-hk`/`zh-mo`/`ja`/`ko` |
| `31-lang-scripts.conf` | `pattern` | **Enabled** | Script priority rules for Arabic, Urdu (`DecoType`), Hebrew, Georgian, Armenian, Thai (`ThonburiUI`), 9 Indic scripts (`SFIndia`), Tibetan, Myanmar, Khmer, Lao, and Sinhala |
| `40-fallback-sans.conf` | `pattern` | **Enabled** | Full original macOS 27 (`26B7131`) `sans-serif` fallback chain |
| `41-fallback-serif.conf` | `pattern` | **Enabled** | Full `serif` fallback chain (`.New York` → `Times` → `Songti` / `Hiragino Mincho` / `AppleMyungjo`) |
| `42-fallback-mono.conf` | `pattern` | **Enabled** | `monospace` fallback chain (`Maple Mono NF CN` first → `SF Mono` → `Menlo` → CJK → `Ayuthaya` → `common` tail) |
| `43-fallback-cursive-fantasy.conf` | `pattern` | **Enabled** | `cursive` / `fantasy` (`LXGW WenKai` before `Kaiti SC`, completed with the `common` tail) |
| `45-pingfang-variable.conf` | `pattern` | **Enabled** | Mutual toggle A: prefers variable `.PingFang UI SC/TC/HK/MO` (`PingFangUI.ttc`) and normalizes dotless `PingFang UI *` aliases; ordered after fallback chains to override all rules |
| `45-pingfang-static.conf` | `pattern` | Inactive alternative | Mutual toggle B: switches back to static `PingFang SC/TC/HK/MO` (`PingFang.ttc`); ordered after fallback chains so it takes effect cleanly |
| `50-emoji-apple.conf` | `pattern/font` | **Enabled** | Mutual toggle A: prefers `Apple Color Emoji` (explicitly re-enables `embeddedbitmap=true`) → `Noto Color Emoji`, and binds `STIX Two Math` |
| `50-emoji-noto.conf` | `pattern/font` | Inactive alternative | Mutual toggle B: prefers `Noto Color Emoji` (COLRv1) instead |

> Note: Run `fc-cache -f` after modifying `00-*` or `05-*`. Changes to `10-*` through `50-*` take effect immediately.

---

## 2. Installing into Your User Directory

1. **Back up existing Fontconfig settings and font directories** (to avoid conflicts with an existing `~/.config/fontconfig/fonts.conf` or manual font folders):
   ```bash
   mv ~/.config/fontconfig ~/.config/fontconfig.bak.$(date +%Y%m%d)
   mkdir -p ~/.local/share/fonts.bak
   # Example: replace with the actual names of your existing font directories
   mv ~/.local/share/fonts/{Apple,Google,MapleMono-NF-CN-unhinted} ~/.local/share/fonts.bak/ 2>/dev/null || true
   ```
2. **Deploy the font collection and configuration** (run from the repository root; `data/fonts/catalog` is your locally prepared font collection directory):
   ```bash
   cp -a data/fonts/catalog ~/.local/share/fonts/macos_bundle
   cp -a configs/fontconfig ~/.config/fontconfig
   ```
3. **Rebuild the font cache and verify**:
   ```bash
   fc-cache -fv
   fc-match "sans-serif:lang=zh-cn"
   fc-match "monospace:lang=zh-cn"
   fc-match "emoji"
   fc-match -s "sans-serif:lang=zh-cn" | tail -n 5
   ```

## 3. Switching Mutually Exclusive Toggles

- **Switch to static PingFang**:
  ```bash
  rm ~/.config/fontconfig/conf.d/45-pingfang-variable.conf
  ln -s ../conf.avail/45-pingfang-static.conf ~/.config/fontconfig/conf.d/45-pingfang-static.conf
  ```
- **Switch to Noto Color Emoji (COLRv1)**:
  ```bash
  rm ~/.config/fontconfig/conf.d/50-emoji-apple.conf
  ln -s ../conf.avail/50-emoji-noto.conf ~/.config/fontconfig/conf.d/50-emoji-noto.conf
  ```

## 4. Verified Subtle Pitfalls

The following three issues were reproduced and resolved in sandbox and live queries.

1. **Pitfall A: `LANG=zh_CN.UTF-8` hijacks all locale queries with Simplified Chinese**
   - **Root cause**: Fontconfig automatically injects the host `LANG` environment variable (`zh-cn`) as the second candidate language in every query pattern; the default `qual` of `<test name="lang" compare="contains">` is `any`, so `fc-match "sans-serif:lang=ja"` also matches `zh-cn` rules. In addition, earlier `prepend` edits override later rules.
   - **Fix**: Place per-language dispatch rules (`30-lang-cjk.conf`, `31-lang-scripts.conf`) **before** generic fallbacks (`40-fallback-*.conf`), and force `<test qual="first" name="lang" compare="contains">` so only the primary requested language is matched.
2. **Pitfall B: `LastResort.otf` truncates the entire fallback chain**
   - **Root cause**: `cmap format 13` causes Fontconfig's cache scanner to believe `LastResort.otf` covers every language in the world, making `fc-match -s` return only 1 entry and terminate early.
   - **Fix**: `05-scan-lastresort.conf` overrides its attributes at `target="scan"` — clearing `lang` (`<langset/>`), setting `symbol=true`, `width=ultraexpanded`, `weight=black`, and `slant=oblique`. Sandbox verification confirmed it strictly sinks to position `199/199` in the fallback candidate list.
3. **Pitfall C: Global `embeddedbitmap=false` breaks `Apple Color Emoji`, and leading hyphen CLI parsing**
   - Setting `embeddedbitmap=false` globally disables `sbix`-based `Apple Color Emoji` completely, so `50-emoji-apple.conf` must re-enable `embeddedbitmap=true` specifically for it.
   - When testing `-apple-system`, pass `--` before the pattern (`fc-match -- -apple-system`) so it is not parsed as a CLI flag.

See [HiDPI benchmarks](../../docs/rendering/hidpi-benchmarks.md) for measured results.
