# 字体数据清单与迁移记录

本目录保存受 Git 跟踪的文本清单，用于验证 `data/fonts/` 下现存两套字体数据的完整性，并归档已移除下载批次的审计记录。

## 现存数据清单

| 文件 | 对应数据 | 条目数 |
|---|---|---:|
| `catalog.sha256` | `data/fonts/catalog/` | 640 |
| `macos-system.sha256` | `data/fonts/provenance/macos-system/` | 639 |
| `migration-map.tsv` | 整理过程中的路径迁移记录 | 12 |

## 校验方式

在仓库根目录执行：

```bash
(cd data/fonts/catalog && sha256sum -c --quiet ../manifests/catalog.sha256)
(cd data/fonts/provenance/macos-system && sha256sum -c --quiet ../../manifests/macos-system.sha256)
```

清单在迁移前按原始文件生成；完成移动后已再次逐文件校验，全部通过。

## 已移除批次（2026-12-17）

`Downloaded_Fonts/` 对应的 177 个下载文件已在 2026-12-17 完成哈希复核后从 `data/fonts/provenance/downloads/` 删除：

- 177 个文件全部能在 `data/fonts/catalog/` 中找到 SHA-256 相同的副本（`identical` 177，`hash_mismatch` 0，`only_in_downloads` 0）。
- 释放约 1.2G（1,270,929,248 字节）。
- `catalog/` 与 `macos-system/` 未改动；删除前已重新校验两份清单，全部通过。

以下文件仅作为历史审计记录保存在 `archive/`，不能再对现存文件执行 `sha256sum -c`：

| 归档文件 | 含义 | 条目数 |
|---|---|---:|
| `archive/removed-downloads.sha256` | 已删除的 177 个下载文件的 SHA-256 | 177 |
| `archive/removed-downloads-vs-catalog.tsv` | 该批次与 `catalog/` 的逐文件比对结果 | 177 |

如以后重新拉取完整字体，先在临时目录完成校验，再并入 `catalog/`；不要长期保留第二份完整副本。
