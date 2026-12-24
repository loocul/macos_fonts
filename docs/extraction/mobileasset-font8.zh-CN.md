# macOS 27 可选字体下载（com_apple_MobileAsset_Font8）

[English](mobileasset-font8.md) | **简体中文**

> 范围：解析 Apple MobileAsset 字体目录、批量下载并校验 177 个字体资产包，用它们替换 `Subsets/` 中的预览桩。

## 1. 为什么必须拉取可选字体？

`macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/Subsets/` 中的 **176 个文件全是预览桩（Stub）**，例如华文楷体 `Kaiti.ttc`（含 `STKaitiSC`/`STKaitiTC`）、`Yuanti.ttc`、`Lantinghei.ttc`、`Brill`、`NovemberIndia.otf`、`OctoberIndia.otf` 等，每个文件仅含 **9–166 个字形**、体积不超过 207 KB，装到 Linux 上会导致匹配命中却满屏豆腐块（`□`）。

## 2. 官方 MobileAsset 目录接口与结构

苹果字体下载目录通过公开无需鉴权的 plist XML 发布：
- **macOS 27 / Font8 最新目录（已实测，共 363 条资产）**：
  `https://mesu.apple.com/assets/com_apple_MobileAsset_Font8/com_apple_MobileAsset_Font8.xml`
- **旧版 Font7 备用目录**：
  `https://mesu.apple.com/assets/com_apple_MobileAsset_Font7/com_apple_MobileAsset_Font7.xml`

每条 Asset 字典关键字段：
- `__BaseURL` + `__RelativePath` → 拼接即为 `updates.cdn-apple.com` 直链 `.zip`（例：`https://updates.cdn-apple.com/2025/mobileassets/072-04650/.../com_apple_MobileAsset_Font8/<hash>.zip`）
- `_Measurement` + `_MeasurementAlgorithm`：官方 **SHA-1** 摘要字节（可用于下载后严格校验）
- `_DownloadSize` / `_UnarchivedSize`：zip 与解压后体积
- `FontInfo4`（列表）：包含 `PostScriptFontName`、`FontFamilyName`、`LocalizedFamilyNames`、`PlatformDelivery`

## 3. 单字体检索与批量拉取方案

**单字体查询（例：查找 `STKaitiSC` / `Kaiti.ttc`）：**

```python
import plistlib, urllib.request

XML_URL = "https://mesu.apple.com/assets/com_apple_MobileAsset_Font8/com_apple_MobileAsset_Font8.xml"
with urllib.request.urlopen(XML_URL) as r:
    catalog = plistlib.loads(r.read())

for a in catalog.get("Assets", []):
    for info in a.get("FontInfo4", []):
        if "STKaiti" in info.get("PostScriptFontName", "") or "Kaiti" in info.get("FontFamilyName", ""):
            print(info.get("PostScriptFontName"), a["__BaseURL"] + a["__RelativePath"])
```

**全量批量补齐（176 个 Subsets → 177 个官方字体包）：**
1. 解析 `Subsets/*.ttf|*.otf|*.ttc` 全部 face 的 PostScript 名 / Family 名，并与 `com_apple_MobileAsset_Font8.xml` 的 `FontInfo4` 精确匹配，导出 177 个独立资产包清单（总下载约 **749 MB**，解压后约 **1.2 GB**）。
2. 使用并发线程下载至临时目录，逐包校验官方 **SHA-1**，仅提取 zip 内的 `AssetData/*.{ttf,otf,ttc}`；完成 SHA-256 审计后再并入 `data/fonts/catalog/`，不要长期保留第二份完整副本。
3. **验证结果**：177 个文件全部 **0 `hvgl`**、**0 `fc-query` 加载报错**，与 `catalog/` 同名文件 SHA-256 校验 100% 一致。该临时下载批次已在 2026-12-17 完成核对后删除；审计记录保留在 [数据清单说明](../../data/fonts/manifests/README.md)。

### 可直接运行的批量检索/下载脚本（`fetch_mobileasset_fonts.py`）

仅依赖 Python 标准库与系统 `fc-query`（无需 `fontTools`）：

```python
import argparse, concurrent.futures, hashlib, os, plistlib, shutil, subprocess, urllib.request, zipfile

XML_URL = "https://mesu.apple.com/assets/com_apple_MobileAsset_Font8/com_apple_MobileAsset_Font8.xml"
FONT_EXTS = (".ttf", ".otf", ".ttc")

def load_catalog(xml_url: str) -> list[dict]:
    with urllib.request.urlopen(xml_url, timeout=60) as r:
        return plistlib.loads(r.read()).get("Assets", [])

def collect_subset_names(subsets_dir: str) -> tuple[set[str], set[str]]:
    ps_names, fam_names = set(), set()
    for root, _, files in os.walk(subsets_dir):
        for fn in files:
            if not fn.lower().endswith(FONT_EXTS):
                continue
            path = os.path.join(root, fn)
            out = subprocess.check_output(
                ["fc-query", "--format=%{postscriptname}\n%{family}\n", path],
                text=True,
                stderr=subprocess.DEVNULL,
            )
            lines = out.splitlines()
            for i in range(0, len(lines), 2):
                ps = lines[i].strip()
                if ps:
                    ps_names.add(ps)
                if i + 1 < len(lines):
                    for fam in lines[i + 1].split(","):
                        fam = fam.strip()
                        if fam:
                            fam_names.add(fam)
    return ps_names, fam_names

def match_assets(assets: list[dict], keyword: str | None, ps_names: set[str], fam_names: set[str]) -> list[dict]:
    matched = []
    kw = keyword.lower() if keyword else None
    for a in assets:
        infos = a.get("FontInfo4", [])
        hit = False
        for info in infos:
            ps = info.get("PostScriptFontName", "")
            fam = info.get("FontFamilyName", "")
            if kw is not None:
                if kw in ps.lower() or kw in fam.lower():
                    hit = True
                    break
            elif ps in ps_names or fam in fam_names:
                hit = True
                break
        if hit and a.get("__BaseURL") and a.get("__RelativePath"):
            matched.append(a)
    return matched

def download_and_extract(asset: dict, out_dir: str, zip_dir: str) -> tuple[str, int, str]:
    url = asset["__BaseURL"] + asset["__RelativePath"]
    zip_name = os.path.basename(asset["__RelativePath"])
    zip_path = os.path.join(zip_dir, zip_name)
    expected_sha1 = bytes(asset.get("_Measurement", b""))

    if not os.path.exists(zip_path):
        tmp_zip = zip_path + ".part"
        with urllib.request.urlopen(url, timeout=120) as r, open(tmp_zip, "wb") as out:
            shutil.copyfileobj(r, out)
        os.replace(tmp_zip, zip_path)

    if expected_sha1:
        algo = asset.get("_MeasurementAlgorithm", "SHA-1").upper()
        if algo == "SHA-1":
            h = hashlib.sha1()
            with open(zip_path, "rb") as f:
                for chunk in iter(lambda: f.read(1 << 20), b""):
                    h.update(chunk)
            if h.digest() != expected_sha1:
                raise RuntimeError(f"SHA-1 mismatch for {zip_name}")

    extracted = 0
    out_abs = os.path.abspath(out_dir)
    with zipfile.ZipFile(zip_path) as zf:
        for member in zf.infolist():
            name = member.filename.replace("\\", "/")
            if not name.startswith("AssetData/") or not name.lower().endswith(FONT_EXTS):
                continue
            base = os.path.basename(name)
            if not base:
                continue
            dst = os.path.normpath(os.path.join(out_abs, base))
            if not dst.startswith(out_abs + os.sep):
                raise RuntimeError(f"Refusing unsafe zip path: {member.filename}")
            with zf.open(member) as src, open(dst, "wb") as out:
                shutil.copyfileobj(src, out)
            extracted += 1
    return zip_name, extracted, url

def main() -> None:
    ap = argparse.ArgumentParser(description="Query and download macOS MobileAsset Font8 packages")
    ap.add_argument("--xml-url", default=XML_URL)
    ap.add_argument("--query", help="Match fonts by family or PostScript keyword (case-insensitive)")
    ap.add_argument("--subsets-dir", help="Match all preview stubs under FontServices/.../Fonts/Subsets")
    ap.add_argument("--download", action="store_true", help="Download and extract matched assets")
    ap.add_argument("--out", help="Output directory for extracted font files")
    ap.add_argument("--zip-dir", help="Optional directory to cache downloaded zips")
    ap.add_argument("--jobs", type=int, default=8)
    args = ap.parse_args()

    if not args.query and not args.subsets_dir:
        ap.error("Specify --query or --subsets-dir")
    if args.download and not args.out:
        ap.error("--out is required with --download")

    assets = load_catalog(args.xml_url)
    ps_names, fam_names = collect_subset_names(args.subsets_dir) if args.subsets_dir else (set(), set())
    matched = match_assets(assets, args.query, ps_names, fam_names)
    total_bytes = sum(int(a.get("_DownloadSize", 0)) for a in matched)
    print(f"Catalog assets: {len(assets)}, matched: {len(matched)}, download size: {total_bytes / (1024 * 1024):.1f} MB")

    for a in matched:
        names = sorted({i.get("FontFamilyName", "") for i in a.get("FontInfo4", []) if i.get("FontFamilyName")})
        sz_mb = int(a.get("_DownloadSize", 0)) / (1024 * 1024)
        print(f"  {sz_mb:6.2f} MB  {', '.join(names[:3])}  {a['__BaseURL'] + a['__RelativePath']}")

    if not args.download:
        return

    os.makedirs(args.out, exist_ok=True)
    zip_dir = args.zip_dir or os.path.join(args.out, "_zips")
    os.makedirs(zip_dir, exist_ok=True)
    total_fonts = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as ex:
        futs = [ex.submit(download_and_extract, a, args.out, zip_dir) for a in matched]
        for fut in concurrent.futures.as_completed(futs):
            zname, n, _ = fut.result()
            total_fonts += n
            print(f"  OK {zname}: extracted {n} font(s)")
    print(f"Done: extracted {total_fonts} font file(s) -> {args.out}")

if __name__ == "__main__":
    main()
```

常用命令示例：

```bash
# 1. 按关键词检索（不下载）
python3 fetch_mobileasset_fonts.py --query Kaiti

# 2. 扫描 Subsets/ 预览桩并预览待下载列表（干跑）
python3 fetch_mobileasset_fonts.py \
  --subsets-dir <out_root>/System/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/Subsets

# 3. 并发下载、SHA-1 校验并仅解压 AssetData/*.{ttf,otf,ttc}
python3 fetch_mobileasset_fonts.py \
  --subsets-dir <out_root>/System/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/Subsets \
  --download --out /tmp/font8_extracted --jobs 8
```
