# Knowledge Base

**English** | [简体中文](README.zh-CN.md)

This directory holds cross-project macOS font and rendering knowledge. Each source module keeps its own README, spec, design docs, and reverse-engineering notes inside its own directory; this index links to them without duplicating content.

## Find Docs by Task

| Task | Read First | Then See |
|---|---|---|
| Extract rootfs and system fonts from an OTA | [rootfs / OTA Extraction](extraction/rootfs-ota.md) | [Cryptex and Fallback Chain](extraction/cryptex-coretext-fallback.md) |
| Reconstruct CoreText fallback tables from Cryptex | [Cryptex and CoreText Fallback Reconstruction](extraction/cryptex-coretext-fallback.md) | [Fallback Chain Reference](fonts/fallback-chain.md) |
| Download official full fonts to replace preview stubs | [MobileAsset Font Download](extraction/mobileasset-font8.md) | [Linux Usability Tiers](fonts/linux-usability.md) |
| Audit variable fonts, private axes, and private SFNT tables | [OpenType Audit](fonts/opentype-audit.md) | [Linux Usability Tiers](fonts/linux-usability.md) |
| Browse font inventory and classification | [System Font Catalog](fonts/system-font-catalog.md) | [Fallback Chain Reference](fonts/fallback-chain.md) |
| Look up fallback chains and placeholder mappings | [Fallback Chain Reference](fonts/fallback-chain.md) | — |
| Configure or deploy Fontconfig | [Fontconfig Configuration](../configs/fontconfig/README.md) | [HiDPI Benchmarks](rendering/hidpi-benchmarks.md) |
| Configure app-level Layer 3 compositing presets | [Layer 3 Application Presets](../configs/layer3/README.md) | [Layer 3 Design](../renderer/docs/design/layer3-compositing.md) |
| Tune HiDPI / FreeType behavior | [HiDPI Benchmarks](rendering/hidpi-benchmarks.md) | [Four-Layer Model](rendering/four-layer-model.md) |
| Understand porting boundaries for macOS font rendering | [Four-Layer Model](rendering/four-layer-model.md) | [Renderer Guide](../renderer/README.md) |
| Understand and modify the renderer | [Specification](../renderer/docs/spec.md) | [Renderer Guide](../renderer/README.md), [Layer 2 Design](../renderer/docs/design/layer2-smoothing.md), [Layer 1 Design](../renderer/docs/design/layer1-typography.md), [Layer 3 Design](../renderer/docs/design/layer3-compositing.md), [RE Findings](../renderer/docs/re-findings.md) |
| Use `hvgl2ot` or study the HVF format | [`hvgl2ot` Guide](../tools/hvgl2ot/README.md) | [HVF/HVGL RE Findings](../tools/hvgl2ot/docs/re-findings.md) |
| Diagnose Layer 1 call behavior | [`l1_probe` Guide](../renderer/tools/l1_probe/README.md) | [Layer 1 Design](../renderer/docs/design/layer1-typography.md) |

## Module Index

### overview — Baseline and Cheatsheet

- [Environment Baseline](overview/environment.md): Host and target versions, runtime libraries, build tools, and reverse-engineering tool paths.
- [Core Conclusions Cheatsheet](overview/cheatsheet.md): Derived summary of common findings.

### extraction — From macOS Assets to Font Files

- [rootfs / OTA Extraction](extraction/rootfs-ota.md)
- [Cryptex and CoreText Fallback Reconstruction](extraction/cryptex-coretext-fallback.md)
- [MobileAsset Font Download](extraction/mobileasset-font8.md)

### fonts — Font Inventory and Linux Trade-offs

- [System Font Catalog](fonts/system-font-catalog.md)
- [Fallback Chain Reference](fonts/fallback-chain.md)
- [OpenType Audit](fonts/opentype-audit.md)
- [Linux Usability Tiers](fonts/linux-usability.md)

### rendering — Rendering Model and Benchmarks

- [Four-Layer Model and Porting Boundaries](rendering/four-layer-model.md)
- [HiDPI Benchmarks](rendering/hidpi-benchmarks.md)

## Project and Data Entry Points

- [Renderer Guide](../renderer/README.md): Build, install, runtime options, and toolkit behavior.
- [Renderer Specification](../renderer/docs/spec.md): Scope, phases, acceptance criteria, and backlog.
- [Layer 2 Design](../renderer/docs/design/layer2-smoothing.md): Hooks, outline dilation, FIR, and theme sync.
- [Layer 1 Design](../renderer/docs/design/layer1-typography.md): `opsz`, `GRAD`, `YAXS`, `trak`, and synthetic bold.
- [Layer 3 Design](../renderer/docs/design/layer3-compositing.md): `QuartzCore`/Metal compositing and Linux toolkit integration boundaries.
- [Renderer RE Findings](../renderer/docs/re-findings.md): Symbols, addresses, formulas, and empirical evidence.
- [Fontconfig Configuration](../configs/fontconfig/README.md): Module responsibilities, deployment steps, and subtle pitfalls.
- [Layer 3 Application Presets](../configs/layer3/README.md): Non-invasive presets for Firefox, Kitty, Ghostty, and GTK4.
- [Font Data Manifests and Migration Records](../data/fonts/manifests/README.md): Counts, SHA-256 checksums, dedup audits, and path mappings.
- [`l1_probe`](../renderer/tools/l1_probe/README.md): Layer 1 diagnostic preload library.
- [`hvgl2ot` Offline Compiler Guide](../tools/hvgl2ot/README.md): Build, CLI usage, and `glyf`/`VARC` backend differences.
- [HVF/HVGL RE Findings](../tools/hvgl2ot/docs/re-findings.md): `hvgl`/`hvpm` formats and mathematical semantics.

## Single Source of Truth

| Fact Category | Authoritative Source |
|---|---|
| Environment versions and external tool paths | [Environment Baseline](overview/environment.md) |
| Data counts, hashes, dedup, and migration records | [Font Data Manifests](../data/fonts/manifests/README.md) |
| System font classification and per-font notes | [System Font Catalog](fonts/system-font-catalog.md) |
| CoreText fallback relationships | [Fallback Chain Reference](fonts/fallback-chain.md) |
| Fontconfig behavior and deployment | [Fontconfig Configuration](../configs/fontconfig/README.md) |
| Layer 3 application-level configuration presets | [Layer 3 Application Presets](../configs/layer3/README.md) |
| Renderer runtime parameters and usage | [Renderer Guide](../renderer/README.md) |
| Renderer design contract and acceptance criteria | [Renderer Specification](../renderer/docs/spec.md) |
| Renderer Layer 1 / Layer 2 / Layer 3 implementation designs | [Layer 1 Design](../renderer/docs/design/layer1-typography.md), [Layer 2 Design](../renderer/docs/design/layer2-smoothing.md), [Layer 3 Design](../renderer/docs/design/layer3-compositing.md) |
| Renderer reverse-engineering evidence | [Renderer RE Findings](../renderer/docs/re-findings.md) |
| `hvgl2ot` offline compiler guide and CLI | [`hvgl2ot` Guide](../tools/hvgl2ot/README.md) |
| HVF/HVGL format and algorithms | [HVF/HVGL RE Findings](../tools/hvgl2ot/docs/re-findings.md) |
| Variable fonts, private axes, and private/AAT table support boundaries | [OpenType Audit](fonts/opentype-audit.md) |

## Documentation Conventions

- Paths inside code blocks, tables, and commands are relative to the repository root by default; Markdown links are relative to the current file.
- Keep one authoritative document per topic; overviews and cheatsheets summarize conclusions and link out rather than duplicating long tables.
- `spec.md` owns design contracts, `re-findings.md` owns evidence, and this directory owns cross-project knowledge.
- When moving or renaming documents, update in-repo links and verify no stale paths remain.
- Language policy: human-facing docs use English as the default with parallel `*.zh-CN.md` translations (and `NOTICE` / `NOTICE.zh-CN.md`); internal maintainer, specification, design, reverse-engineering, environment, manifest, and cheatsheet documents (`docs/overview/cheatsheet.md`, `docs/overview/environment.md`, `data/fonts/manifests/README.md`, `renderer/docs/spec.md`, `renderer/docs/design/*.md`, `renderer/docs/re-findings.md`, `tools/hvgl2ot/docs/re-findings.md`, and internal workspace/module guidelines) are maintained in English only.
