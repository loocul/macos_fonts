# Layer 3 Application Presets (`configs/layer3/`)

**English** | [简体中文](README.zh-CN.md)

> Modular, non-invasive application presets for **Layer 3** (gamma-aware alpha compositing and hint-free metric control) paired with `libft_macsmooth.so` (Layers 1–2) and [Fontconfig](../fontconfig/README.md) (Layer 4). For reverse-engineering evidence and design rationale, see [Layer 3 design](../../renderer/docs/design/layer3-compositing.md) and [renderer re-findings](../../renderer/docs/re-findings.md).

## Preset Files

| File | Target Application | Setting Summary |
| :--- | :--- | :--- |
| [firefox-user.js](firefox-user.js) | Firefox (`WebRender`) | `gfx.font_rendering.freetype.gamma = 2000` (match CPU `CoreGraphics` `gamma = 2.0`), `enhanced_contrast = 0` (avoid double-darkening). |
| [kitty.conf](kitty.conf) | Kitty Terminal | `text_composition_strategy 1.0 0` (native IEC 61966-2-1 linear blending with zero extra contrast boost). |
| [ghostty.conf](ghostty.conf) | Ghostty Terminal | `alpha-blending = linear-corrected` (with `linear` documented as an explicit option if thinner stems are preferred). |
| [gtk4-settings.ini](gtk4-settings.ini) | GTK4 (`libgtk-4.so.1`) | `gtk-hint-font-metrics=0` (disable integer metric snapping; see RE-9 for GTK4 sRGB compositing behavior). |

## Installation (Non-Invasive User Integration)

Do **not** blindly overwrite your existing app configs; merge or `include` only the apps you use:

### 1. Firefox
Copy or append [firefox-user.js](firefox-user.js) into your active profile directory (`~/.mozilla/firefox/<profile>.default-release/user.js`), or set the two keys interactively in `about:config`:

```bash
# Inspect active profile path first:
ls -d ~/.mozilla/firefox/*.default*
```

### 2. Kitty
Include [kitty.conf](kitty.conf) from your `~/.config/kitty/kitty.conf` (or `~/.config/kitty/__custom__.conf`):

```ini
include /path/to/macos_fonts/configs/layer3/kitty.conf
```

(Adjust `/path/to/macos_fonts` to your local clone path; Kitty also accepts relative includes under `~/.config/kitty/`.)

### 3. Ghostty
Add a `config-file` line in `~/.config/ghostty/config.ghostty` (or `~/.config/ghostty/config`):

```ini
config-file = ?/path/to/macos_fonts/configs/layer3/ghostty.conf
```

### 4. GTK4
Merge `gtk-hint-font-metrics=0` from [gtk4-settings.ini](gtk4-settings.ini) under the `[Settings]` section of `~/.config/gtk-4.0/settings.ini`.

## Known Toolkit Boundaries

- **Qt6 (`libQt6Gui.so.6`)**: As verified in [renderer re-findings](../../renderer/docs/re-findings.md) (RE-9), Qt 6.12.1 enables `FontSmoothingGamma` blending only for `CFF` fonts without `cff:no-stem-darkening=1`, bypassing gamma blending on TTF/TTC fonts (`SFNS.ttf`, `NewYork.ttf`, `Menlo.ttc`, `PingFangUI.ttc`) at compile time. No runtime config preset is included for Qt6.
