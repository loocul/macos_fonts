# Layer 3 应用预设（`configs/layer3/`）

[English](README.md) | **简体中文**

> 面向 **Layer 3**（gamma 感知的 alpha 合成与无微调度量控制）的模块化、非侵入式应用预设，搭配 `libft_macsmooth.so`（Layers 1–2）与 [Fontconfig](../fontconfig/README.zh-CN.md)（Layer 4）使用。逆向证据与设计原理见 [Layer 3 设计](../../renderer/docs/design/layer3-compositing.md) 与 [renderer 逆向发现](../../renderer/docs/re-findings.md)。

## 预设文件

| 文件 | 目标应用 | 设置摘要 |
| :--- | :--- | :--- |
| [firefox-user.js](firefox-user.js) | Firefox（`WebRender`） | `gfx.font_rendering.freetype.gamma = 2000`（匹配 CPU `CoreGraphics` `gamma = 2.0`），`enhanced_contrast = 0`（避免双重加黑）。 |
| [kitty.conf](kitty.conf) | Kitty 终端 | `text_composition_strategy 1.0 0`（原生 IEC 61966-2-1 线性混合，零额外对比度增强）。 |
| [ghostty.conf](ghostty.conf) | Ghostty 终端 | `alpha-blending = linear-corrected`（如需更细笔画，亦记录了显式选项 `linear`）。 |
| [gtk4-settings.ini](gtk4-settings.ini) | GTK4（`libgtk-4.so.1`） | `gtk-hint-font-metrics=0`（禁用整数度量对齐；GTK4 的 sRGB 合成行为见 RE-9）。 |

## 安装方式（非侵入式用户集成）

请**不要**盲目覆盖现有应用配置；仅对你实际使用的应用执行合并或 `include`：

### 1. Firefox
将 [firefox-user.js](firefox-user.js) 复制或追加到当前使用的配置目录（`~/.mozilla/firefox/<profile>.default-release/user.js`），或在 `about:config` 中交互式修改这两项键值：

```bash
# Inspect active profile path first:
ls -d ~/.mozilla/firefox/*.default*
```

### 2. Kitty
在 `~/.config/kitty/kitty.conf`（或 `~/.config/kitty/__custom__.conf`）中引入 [kitty.conf](kitty.conf)：

```ini
include /path/to/macos_fonts/configs/layer3/kitty.conf
```

（请将 `/path/to/macos_fonts` 替换为你的本地克隆路径；Kitty 也支持相对 `~/.config/kitty/` 的引入路径。）

### 3. Ghostty
在 `~/.config/ghostty/config.ghostty`（或 `~/.config/ghostty/config`）中添加 `config-file` 行：

```ini
config-file = ?/path/to/macos_fonts/configs/layer3/ghostty.conf
```

### 4. GTK4
将 [gtk4-settings.ini](gtk4-settings.ini) 中的 `gtk-hint-font-metrics=0` 合并至 `~/.config/gtk-4.0/settings.ini` 的 `[Settings]` 节下。

## 已知工具链边界

- **Qt6（`libQt6Gui.so.6`）**：如 [renderer 逆向发现](../../renderer/docs/re-findings.md)（RE-9）所述，Qt 6.12.1 仅对未开启 `cff:no-stem-darkening=1` 的 `CFF` 字体启用 `FontSmoothingGamma` 混合，在编译期即绕过了 TTF/TTC 字体（`SFNS.ttf`、`NewYork.ttf`、`Menlo.ttc`、`PingFangUI.ttc`）的 gamma 混合。因此本目录未包含 Qt6 的运行时配置预设。
