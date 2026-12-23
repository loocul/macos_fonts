# 核心结论速查

> 派生摘要，只用于快速回忆。事实细节以链接到的模块为准；更新结论时先改权威文档，再同步这里。

1. **OTA 解包**：macOS 27 起，`payloadv2` 使用 `pbzm`（LZRaven）和 `YAA1`（Apple Archive）；用 `ipsw` 抽分块，再流式解包避免生成巨大的中间归档。见 [rootfs / OTA 提取](../extraction/rootfs-ota.md)。
2. **Cryptex / 增量包**：`RIDIFF10` 是 62 字节头加 3 段 `pbzm` 流，第 3 段解压后是 arm64e `dyld_shared_cache`；`BXDIFF50` 解压后得到 GPT + APFS。见 [Cryptex 与 CoreText 回退链还原](../extraction/cryptex-coretext-fallback.md)。
3. **回退链位置**：现代 macOS 已删除磁盘上的 `DefaultFontFallbacks.plist` / `CTPresetFallbacks.plist`，改由 `__TEXT.__cstring` 与 `__AUTH_CONST` 常量对象编入 `CoreText` 二进制。见 [回退链参考](../fonts/fallback-chain.md)。
4. **预览桩陷阱**：`FontServices.framework/.../Fonts/Subsets/` 下的 176 个文件只有少量预览字形，必须通过 `com_apple_MobileAsset_Font8` CDN 拉取完整字体。见 [MobileAsset 字体下载](../extraction/mobileasset-font8.md)。
5. **Apple 私有字体与表**：`PingFangUI.ttc` 原版使用私有 `hvgl` 表；`LastResort.otf` 的 `cmap format 13` 会劫持 Fontconfig 回退，必须清空语言标记并压低权重；`Apple Color Emoji` 使用 `sbix`，不能被全局 `embeddedbitmap=false` 误杀。在 5 个私有轴与 34 个非标准/AAT 表中，`GRAD`、`YAXS`（命名实例 + `libft_macsmooth.so` 针对 Pango/GTK4 插值补齐）、`hvgl`（离线）、`sbix`、`LastResort` 及 HarfBuzz 的 `morx`/`kerx`/`ankr`/`trak` 已覆盖桌面实用需求，其余属于离线、布局层、特殊用途或历史遗留/无用表。见 [OpenType 审计](../fonts/opentype-audit.md)、[Linux 可用性分级](../fonts/linux-usability.md) 和 [Fontconfig 配置](../../configs/fontconfig/README.md)。
6. **HiDPI 与 FreeType**：在 `hintnone` 下，`autofitter` 的 stem darkening 对 TTF 无效，而 CFF 仍会生效，造成同屏粗细不一致；字体渲染的完整移植由 `renderer/` 与 [四层模型](../rendering/four-layer-model.md) 处理，相关实测见 [HiDPI 实测](../rendering/hidpi-benchmarks.md)。
7. **工作区约束**：`data/fonts/provenance/` 只读，字体二进制和测试数据不进入 Git；文本清单、`data/coretext/` 回退表与 `re-findings.md` 逆向记录纳入版本控制。数量、哈希与迁移审计以 [数据清单说明](../../data/fonts/manifests/README.md) 为准。
