# macOS 27 Optional Font Downloads (com_apple_MobileAsset_Font8)

**English** | [简体中文](mobileasset-font8.zh-CN.md)

> Scope: Parsing Apple's MobileAsset font catalog, batch-downloading and verifying 177 font asset packages, and using them to replace the preview stubs in `Subsets/`.

## 1. Why Must Optional Fonts Be Fetched?

All **176 files** under `macos-system/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Fonts/Subsets/` are **preview stubs**, including `Kaiti.ttc` (`STKaitiSC`/`STKaitiTC`), `Yuanti.ttc`, `Lantinghei.ttc`, `Brill`, `NovemberIndia.otf`, `OctoberIndia.otf`, etc. Each file contains only **9–166 glyphs** and is no larger than 207 KB; installing them on Linux causes font matching to succeed while rendering screens full of tofu boxes (`□`).

## 2. Official MobileAsset Catalog Endpoint and Structure

Apple publishes font download catalogs as public, unauthenticated plist XML files:
- **Latest macOS 27 / Font8 catalog (verified, 363 assets total)**:
  `https://mesu.apple.com/assets/com_apple_MobileAsset_Font8/com_apple_MobileAsset_Font8.xml`
- **Legacy Font7 fallback catalog**:
  `https://mesu.apple.com/assets/com_apple_MobileAsset_Font7/com_apple_MobileAsset_Font7.xml`

Key fields in each Asset dictionary:
- `__BaseURL` + `__RelativePath` → concatenates into a direct `updates.cdn-apple.com` `.zip` URL (e.g. `https://updates.cdn-apple.com/2025/mobileassets/072-04650/.../com_apple_MobileAsset_Font8/<hash>.zip`)
- `_Measurement` + `_MeasurementAlgorithm`: official **SHA-1** digest bytes (for strict post-download verification)
- `_DownloadSize` / `_UnarchivedSize`: zip and extracted sizes
- `FontInfo4` (list): contains `PostScriptFontName`, `FontFamilyName`, `LocalizedFamilyNames`, and `PlatformDelivery`

## 3. Single-Font Lookup and Batch Fetching

**Single-font query (e.g. finding `STKaitiSC` / `Kaiti.ttc`):**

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

**Full batch backfill (176 Subsets → 177 official font packages):**
1. Parse the PostScript / Family names of every face in `Subsets/*.ttf|*.otf|*.ttc`, match them against `FontInfo4` in `com_apple_MobileAsset_Font8.xml`, and export a list of 177 distinct asset packages (~**749 MB** total download, ~**1.2 GB** extracted).
2. Download concurrently into a temporary directory, verify each package against the official **SHA-1**, and extract only `AssetData/*.{ttf,otf,ttc}` from each zip; complete the SHA-256 audit before merging into `data/fonts/catalog/`, without keeping a second full copy long-term.
3. **Verification result**: all 177 files had **0 `hvgl`** and **0 `fc-query` load errors**, and matched identically sized/named files in `catalog/` 100% by SHA-256. That temporary download batch was deleted after verification on 2026-12-17; the audit record is preserved in [Data Manifest Documentation](../../data/fonts/manifests/README.md).

### Ready-to-Run Batch Query/Download Script (`fetch_mobileasset_fonts.py`)

Uses only the Python standard library and system `fc-query` (no `fontTools` required):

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

Common command examples:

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
