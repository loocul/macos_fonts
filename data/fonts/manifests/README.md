# Font Data Manifests and Migration Records

This directory stores Git-tracked text manifests used to verify the integrity of the two remaining font datasets under `data/fonts/`, and to archive audit records for the removed download batch.

## Active Manifests

| File | Target Data | Entries |
|---|---|---:|
| `catalog.sha256` | `data/fonts/catalog/` | 640 |
| `macos-system.sha256` | `data/fonts/provenance/macos-system/` | 639 |
| `migration-map.tsv` | Path migration records from reorganization | 12 |

## Verification

Run from the repository root:

```bash
(cd data/fonts/catalog && sha256sum -c --quiet ../manifests/catalog.sha256)
(cd data/fonts/provenance/macos-system && sha256sum -c --quiet ../../manifests/macos-system.sha256)
```

The manifests were generated from the original files prior to migration and re-verified file by file after the move; all entries passed.

## Removed Batch (2026-12-17)

The 177 downloaded files corresponding to `Downloaded_Fonts/` were deleted from `data/fonts/provenance/downloads/` on 2026-12-17 after hash verification:

- All 177 files had an identical SHA-256 copy in `data/fonts/catalog/` (`identical` 177, `hash_mismatch` 0, `only_in_downloads` 0).
- Freed approximately 1.2G (1,270,929,248 bytes).
- `catalog/` and `macos-system/` were untouched; both manifests were re-verified before deletion and passed.

The following files are retained under `archive/` for historical audit only and can no longer be checked with `sha256sum -c` against existing files:

| Archive File | Meaning | Entries |
|---|---|---:|
| `archive/removed-downloads.sha256` | SHA-256 hashes of the 177 deleted download files | 177 |
| `archive/removed-downloads-vs-catalog.tsv` | File-by-file comparison of that batch against `catalog/` | 177 |

If full fonts are re-fetched later, verify them in a temporary directory first and then merge into `catalog/`; do not keep a second full copy long term.
