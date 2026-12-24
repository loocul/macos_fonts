# AGENTS.md — macos_fonts Workspace

> Applies repository-wide. `renderer/AGENTS.md` layers additional rules within its directory.

## Read Before Starting

- [README.md](README.md): Project overview and quick start.
- [docs/README.md](docs/README.md): Knowledge base navigation and single-source-of-truth table.
- [Core Conclusions Cheatsheet](docs/overview/cheatsheet.md): Derived summary of key findings.
- Before modifying `renderer/`: read [renderer/AGENTS.md](renderer/AGENTS.md), then [spec.md](renderer/docs/spec.md), [Layer 2 design](renderer/docs/design/layer2-smoothing.md) / [Layer 1 design](renderer/docs/design/layer1-typography.md), plus the relevant source files, tests, and [re-findings.md](renderer/docs/re-findings.md).
- Data auditing and moves: [Font Data Manifests](data/fonts/manifests/README.md).

## Local Workspace Data Layout

The following describes the local workspace directory layout (only `manifests/` and `coretext/` are Git-tracked; the rest are ignored by `.gitignore`; see [Font Data Manifests](data/fonts/manifests/README.md) for counts, SHA-256 checksums, and migration records):

| Path | Git Status | Purpose |
|---|---|---|
| `data/fonts/catalog/` | Ignored | Sole runtime font source; deployed via Fontconfig |
| `data/fonts/provenance/macos-system/` | Ignored | Original macOS system font snapshot; read-only |
| `data/fonts/manifests/` | Tracked | Checksums, archive audits, and path migration records |
| `data/coretext/` | Tracked | CoreText fallback dictionary JSON |
| `data/macos-rootfs/` | Ignored | Rootfs for testing and reverse engineering (`renderer/tests/render_compare.py` supports `MACSMOOTH_FONT_ROOT` override) |
| `data/dyld-cache/` | Ignored | Extracted dyld shared cache |

> Compatibility symlink: locally `renderer/macos_rootfs` points to `../data/macos-rootfs` (ignored by `.gitignore`), kept only for legacy manual commands; Meson locates font data via `-Dfont_root` by default.

## Hard Rules

- `data/fonts/provenance/` is a read-only provenance area: do not modify, rename, or delete anything inside it.
- Font binaries, rootfs, dyld cache, and build outputs must not enter Git. Version-controlled text artifacts include `data/fonts/manifests/` manifests and migration records, `data/coretext/` CoreText fallback dictionaries, `renderer/docs/re-findings.md`, and `tools/hvgl2ot/docs/re-findings.md`. Check `git status` before committing and never stage large files or locally extracted binaries.
- Do not run full-text searches or recursive traversals over `data/macos-rootfs/`, `data/dyld-cache/`, or `data/fonts/catalog/`; inspect target files by exact path.
- Keep one authoritative source per fact:
  - Environment versions and external paths: [docs/overview/environment.md](docs/overview/environment.md).
  - Data counts, hashes, and migrations: [data/fonts/manifests/README.md](data/fonts/manifests/README.md).
  - Renderer usage and runtime parameters: [renderer/README.md](renderer/README.md).
  - Renderer design contract and acceptance criteria: [renderer/docs/spec.md](renderer/docs/spec.md).
  - Component implementation designs: [Layer 2](renderer/docs/design/layer2-smoothing.md), [Layer 1](renderer/docs/design/layer1-typography.md), [Layer 3](renderer/docs/design/layer3-compositing.md) (app presets in [configs/layer3/README.md](configs/layer3/README.md)).
  - Fontconfig configuration and deployment: [configs/fontconfig/README.md](configs/fontconfig/README.md).
  - `hvgl2ot` offline compiler docs: [tools/hvgl2ot/README.md](tools/hvgl2ot/README.md).
  - Reverse-engineering evidence: [renderer/docs/re-findings.md](renderer/docs/re-findings.md) and [tools/hvgl2ot/docs/re-findings.md](tools/hvgl2ot/docs/re-findings.md).
  - Variable fonts, Apple private tables, and non-standard axis support boundaries: [docs/fonts/opentype-audit.md](docs/fonts/opentype-audit.md).
- Summaries, cheatsheets, and READMEs may cite conclusions, but must link to the authoritative document instead of maintaining a second long table.
- Update in-repo Markdown links whenever modifying documentation; update migration mappings when moving docs or data.
- Add new long-term knowledge to existing modules under `docs/` and update [docs/README.md](docs/README.md); do not create monolithic catch-all files.
- Documentation language policy:
  - **Human-facing docs** (bilingual): English is the default path with parallel `*.zh-CN.md` translations (and `NOTICE` ↔ `NOTICE.zh-CN.md`), covering `README.md`, `NOTICE`, `configs/fontconfig/README.md`, `configs/layer3/README.md`, `renderer/README.md`, `renderer/tools/l1_probe/README.md`, `tools/hvgl2ot/README.md`, `docs/README.md`, `docs/rendering/*.md`, `docs/extraction/*.md`, and `docs/fonts/*.md`.
  - **Agent, maintainer, and internal docs** (single-version English, no `.zh-CN.md`): `AGENTS.md`, `renderer/AGENTS.md`, `docs/overview/cheatsheet.md`, `docs/overview/environment.md`, `data/fonts/manifests/README.md`, `renderer/docs/spec.md`, `renderer/docs/design/layer1-typography.md`, `renderer/docs/design/layer2-smoothing.md`, `renderer/docs/design/layer3-compositing.md`, `renderer/docs/re-findings.md`, and `tools/hvgl2ot/docs/re-findings.md`.
- Do not place agent rules or local-only directory trees in reader-facing `README.md` or `docs/README.md`; maintain agent constraints and local data layout exclusively in `AGENTS.md` / `renderer/AGENTS.md`.
- Follow the system-package, `LD_PRELOAD`, and FreeType/HarfBuzz rules in [renderer/AGENTS.md](renderer/AGENTS.md); do not bypass them.

## Common Checks

```bash
# renderer
meson compile -C renderer/build
meson test -C renderer/build --print-errorlogs

# hvgl2ot
meson compile -C tools/hvgl2ot/build
meson test -C tools/hvgl2ot/build --print-errorlogs
```

- Code changes must also satisfy the acceptance criteria in [renderer/docs/spec.md](renderer/docs/spec.md); see [Environment Baseline](docs/overview/environment.md) for sanitizer setup.
- For doc-only changes, verify local Markdown links and run `git diff --check`.
