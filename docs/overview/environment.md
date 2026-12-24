# Environment Baseline

> Scope: host environment, build dependencies, and external tool paths measured in this workspace. Update this file when versions change; other docs link here.

## Host and Target

- **Host OS**: Fedora Linux (`fc46` Rawhide, `x86_64`, Wayland / Niri)
- **Display**: 189.4 PPI HiDPI
- **macOS target**: macOS 27 (`26B7131`, `arm64e`)

## Runtime Libraries and Build Tools

| Component | Measured Version (`fc46`) |
|---|---|
| `freetype` | `2.15.0-2.fc46`; dev headers `freetype2` `26.7.20` |
| `harfbuzz` | `15.2.0-1.fc46`; dev headers `15.2.0` |
| `fontconfig` | `2.18.4-1.fc46`; dev headers `2.18.4` |
| `cairo` | `1.18.6-1.fc46` |
| `qt6-qtbase` | `6.12.1-1.fc46` |
| `gtk4` | `4.25.1-1.fc46` |
| `firefox` | `162.0.2-1.fc46` |
| GCC / Clang | `16.2.1` / `23.1.8` |
| Meson / Ninja / pkg-config | `1.12.1` / `1.13.2` / `2.5.1` |

> Note: Early Phase 0–3 HiDPI benchmarks (see [hidpi-benchmarks.md](../rendering/hidpi-benchmarks.md)) and some toolkit probe records were captured on pre-upgrade `fc45` (`freetype-2.14.3-3.fc45`, `harfbuzz-15.0.0-fc45`, `gtk4-4.24.2-fc45`, `firefox-162.0-fc45`, `Clang 23.1.6`).

## Reverse-Engineering and Extraction Tools

- **`liblzraven` decoder**: `/home/loocul/项目/liblzraven/build/lzraven_dec`
- **Original OTA/rootfs source**: `/home/loocul/下载/macos_rootfs`
- **Cryptex delta patch**: `/home/loocul/下载/macos_rootfs/26B7131__MacOS/AssetData/payloadv2/image_patches/cryptex-system-arm64e.x1`
- `ipsw`, `dsc_extractor`, and `patchelf` are not on the host `PATH`; `dyld_shared_cache` extraction used IDA Pro / `lzraven_dec`.

## Testing and Sanitizers

- GCC sanitizer runtime RPMs (`libasan` / `libubsan` / `libtsan`) are not installed; sanitizer builds use Clang `23.1.8`.
- ASan + UBSan: `CC=clang`, `-Db_sanitize=address,undefined -Db_lundef=false`; when running `LD_PRELOAD` tests, set `ASAN_OPTIONS=verify_asan_link_order=0:halt_on_error=1:abort_on_error=1`.
- TSan: `CC=clang`, `-Db_sanitize=thread -Db_lundef=false`.
- See [renderer README](../../renderer/README.md) for concrete build/test commands and [renderer spec](../../renderer/docs/spec.md) for acceptance criteria.

## Related Workflows

- Rootfs construction and font extraction: [rootfs / OTA Extraction](../extraction/rootfs-ota.md)
- CoreText fallback chain reconstruction: [Cryptex and Fallback Chain](../extraction/cryptex-coretext-fallback.md)
- HiDPI benchmark parameters: [FreeType and Fontconfig Benchmarks](../rendering/hidpi-benchmarks.md)

See the root [README](../../README.md) for project structure and quick start, and [Font Data Manifests](../../data/fonts/manifests/README.md) for font checksum manifests.
