# macOS 27 Cryptex Extraction and CoreText Fallback Chain Recovery

**English** | [简体中文](cryptex-coretext-fallback.zh-CN.md)

> Scope: Locating and extracting `CoreText` from the new delta update packages (`RIDIFF10` / `BXDIFF50`), then losslessly reconstructing the default fallback dictionary and preset cascade table from its Mach-O constant objects.

## 1. Why Can't the Fallback Tables Be Found on Normal Disk Paths?

Searching for `*fallback*.plist` / `*cascade*.plist` under `macos_rootfs/System/Library/` only turns up auxiliary document-import mappings, **not the system-level CoreText UI fallback chain**:
- `OfficeImport.framework/.../FallbackFonts.plist` (Office import fallbacks)
- `TSText.framework/.../TSWPFallbackFonts.plist`, `ReplacementFontMap.plist` (iWork replacement mappings)
- `AppKit.framework/.../RTFFontFamilyMappings.plist` (RTF mappings)
- (`Cascade.plist` is an Apple Intelligence / Siri sync config unrelated to fonts)

Recent macOS releases compile `DefaultFontFallbacks.plist` and `CTPresetFallbacks.plist` **directly into the `CoreText` Mach-O binary** inside `__TEXT.__cstring` and `__AUTH_CONST` compile-time constant objects, and that binary is packaged inside the OTA's Cryptex delta patch.

## 2. Inspecting the Delta Update Packages and Binary Formats (`26B7131`)

### Listing and Extracting Delta Patch Files from the OTA

```bash
# 列出 OTA 包内的 image_patches / basesystem_patches
ipsw ota ls ~/下载/macos_asset/<资产文件名> | grep -E 'patches/'

# 提取 Cryptex 差分补丁（RIDIFF10）与 BaseSystem 差分补丁（BXDIFF50）
ipsw ota extract ~/下载/macos_asset/<资产文件名> \
  --pattern 'AssetData/payloadv2/(image_patches/cryptex-system-arm64e\.x1|basesystem_patches/arm64eBaseSystem\.dmg)$' \
  --output ~/下载/macos_payloads
```

Two patch formats live under `26B7131__MacOS/AssetData/payloadv2/`:

### ① `RIDIFF10` (`image_patches/cryptex-system-arm64e.x1`)

- **Header (first 62 bytes = `0x3e`)**:
  - `0x00..0x08`: magic `b"RIDIFF10"`
  - `0x08..0x0C`: version `(1, 1)` (`<HH`)
  - `0x0E..0x3E` (`6 × u64`): `[0x100000000, 0x3a8000000000000, 0x3e, 0x76352, 0x7637e, 0x59b54ab6]`, giving the exact boundaries of the **3 nested `pbzm` streams** that follow:

| Stream | File Offset Range | `pbzm` Block Size (`flags`) | Observed Contents & Scale |
|---|---|---:|---|
| Stream 1 | `0x0003e .. 0x76352` | `0x100000` (1 MB) | 2 blocks, `1,513,375 B` decompressed (control header / diff header info) |
| Stream 2 | `0x76352 .. 0x7637e` | `0x100000` (1 MB) | Small metadata stream |
| Stream 3 | `0x7637e .. 0x59bcae34` | `0x100000` (1 MB) | `0x59b54ab6` compressed (~1.40 GB) → **7,029 blocks, `6.86 GB` decompressed**; **starts with `0xfeedfacf` (64-bit arm64e Mach-O, raw `dyld_shared_cache` image stream!)** |

### ② `BXDIFF50` (`basesystem_patches/arm64eBaseSystem.dmg`)

- Starts with the 8-byte magic `b"BXDIFF50"` + three `u64` values (`[0x0, 0x5a779800, 0x0]`), immediately followed by a `pbzm` stream (`flags=0x100000`). Decompressing block 0 reveals the GPT partition header **`EFI PART`** at `0x200` and the APFS container magic **`NXSB`** at `0x4420`.

### Generic Delta Patch Inspection Script (`inspect_diff_patch.py`)

```python
import argparse, os, struct, subprocess, tempfile

def scan_pbzm(f, start, end):
    f.seek(start)
    magic = f.read(4)
    if magic != b"pbzm":
        return None
    flags = struct.unpack(">Q", f.read(8))[0]
    blocks = 0
    total_unc = 0
    total_comp = 0
    first_blk = None
    while f.tell() + 16 <= end:
        hdr = f.read(16)
        unc_sz, comp_sz = struct.unpack(">QQ", hdr)
        if f.tell() + comp_sz > end:
            break
        if first_blk is None:
            first_blk = (unc_sz, comp_sz, f.tell())
        f.seek(comp_sz, os.SEEK_CUR)
        blocks += 1
        total_unc += unc_sz
        total_comp += comp_sz
    return flags, blocks, total_unc, total_comp, first_blk

def dump_magic(f, first_blk, dec):
    unc_sz, comp_sz, off = first_blk
    f.seek(off)
    data = f.read(comp_sz)
    if comp_sz == unc_sz:
        raw = data
    elif dec:
        with tempfile.TemporaryDirectory(prefix="diff_probe_") as td:
            pi, po = os.path.join(td, "b.rav"), os.path.join(td, "b.bin")
            with open(pi, "wb") as ti:
                ti.write(data)
            subprocess.run([dec, "--cap", str(unc_sz), pi, po], check=True)
            with open(po, "rb") as to:
                raw = to.read()
    else:
        return
    print(f"    blk0[0:16]={raw[:16].hex()} ascii={raw[:16]!r}")
    if len(raw) >= 0x208 and raw[0x200:0x208] == b"EFI PART":
        print("    detected GPT header 'EFI PART' at 0x200")
    if len(raw) >= 0x4424 and raw[0x4420:0x4424] == b"NXSB":
        print("    detected APFS superblock 'NXSB' at 0x4420")

ap = argparse.ArgumentParser(description="Inspect RIDIFF10 / BXDIFF50 pbzm patch headers")
ap.add_argument("patch", help="Path to cryptex-system-arm64e.x1 or arm64eBaseSystem.dmg")
ap.add_argument("--dec", help="Optional path to lzraven_dec to decode block 0 magic")
args = ap.parse_args()

fsize = os.path.getsize(args.patch)
with open(args.patch, "rb") as f:
    magic = f.read(8)
    print(f"file={args.patch} size={fsize:,} magic={magic!r}")
    if magic == b"RIDIFF10":
        ver = struct.unpack("<HH", f.read(4))
        f.seek(0x0E)
        vals = struct.unpack("<6Q", f.read(48))
        print(f"  ver={ver} header_u64={[hex(v) for v in vals]}")
        bounds = [(vals[2], vals[3]), (vals[3], vals[4]), (vals[4], fsize)]
        for idx, (s, e) in enumerate(bounds, 1):
            info = scan_pbzm(f, s, e)
            if not info:
                print(f"  stream{idx}: 0x{s:x}..0x{e:x} (not pbzm)")
                continue
            flags, nblk, tunc, tcomp, fb = info
            print(f"  stream{idx}: 0x{s:x}..0x{e:x} flags=0x{flags:x} blocks={nblk} comp={tcomp:,} unc={tunc:,}")
            if fb:
                dump_magic(f, fb, args.dec)
    elif magic == b"BXDIFF50":
        vals = struct.unpack("<3Q", f.read(24))
        print(f"  header_u64={[hex(v) for v in vals]}")
        info = scan_pbzm(f, 32, fsize)
        if info:
            flags, nblk, tunc, tcomp, fb = info
            print(f"  stream: 0x20..0x{fsize:x} flags=0x{flags:x} blocks={nblk} comp={tcomp:,} unc={tunc:,}")
            if fb:
                dump_magic(f, fb, args.dec)
    else:
        raise SystemExit(f"Unsupported patch magic: {magic!r}")
```

Example invocation:

```bash
python3 inspect_diff_patch.py \
  ~/下载/macos_payloads/26B7131__MacOS/AssetData/payloadv2/image_patches/cryptex-system-arm64e.x1 \
  --dec ~/项目/liblzraven/build/lzraven_dec
```

## 3. Multithreaded Streaming Scan and Lossless `CoreText` Fallback Recovery

Instead of writing all 6.86 GB to disk and splitting it with `ipsw`, run a **multithreaded in-memory block scan** directly over Stream 3 (24 threads calling `lzraven_dec` scan all 7,029 blocks in just **14 seconds**):

> **Python 3.15 pitfall**: Launching `multiprocessing` from `python3 - <<'EOF'` (stdin heredoc) crashes on Python 3.15 because `forkserver` / `spawn` tries to re-import `<stdin>`. **Always use `concurrent.futures.ThreadPoolExecutor`** with per-thread temporary files instead.

Minimal multithreaded scan example (reads only Stream 3 block offsets and locates block indices containing target signatures, without writing 6.86 GB to disk):

```python
import concurrent.futures, os, struct, subprocess, tempfile, threading

patch = os.path.expanduser(
    "~/下载/macos_payloads/26B7131__MacOS/AssetData/payloadv2/image_patches/cryptex-system-arm64e.x1"
)
dec = os.path.expanduser("~/项目/liblzraven/build/lzraven_dec")
needles = (b"DefaultFontFallbacks", b"CTPresetFallbacks", b".AppleSimplifiedChineseFont-Regular")

# 1. 读取 Stream 3 全部块索引（offset, unc_sz, comp_sz）
entries = []
with open(patch, "rb") as f:
    f.seek(0x0E)
    vals = struct.unpack("<6Q", f.read(48))
    stream3_start = vals[4]
    f.seek(stream3_start)
    assert f.read(4) == b"pbzm"
    f.read(8)  # flags
    fsize = os.path.getsize(patch)
    while f.tell() + 16 <= fsize:
        unc_sz, comp_sz = struct.unpack(">QQ", f.read(16))
        off = f.tell()
        if off + comp_sz > fsize:
            break
        entries.append((len(entries), off, unc_sz, comp_sz))
        f.seek(comp_sz, os.SEEK_CUR)

# 2. 多线程按块解压并检索关键词
tls = threading.local()
def worker(item, td):
    idx, off, unc_sz, comp_sz = item
    if not hasattr(tls, "in_path"):
        tid = threading.get_ident()
        tls.in_path = os.path.join(td, f"{tid}.rav")
        tls.out_path = os.path.join(td, f"{tid}.bin")
    with open(patch, "rb") as f:
        f.seek(off)
        data = f.read(comp_sz)
    if comp_sz == unc_sz:
        raw = data
    else:
        with open(tls.in_path, "wb") as ti:
            ti.write(data)
        subprocess.run([dec, "--cap", str(unc_sz), tls.in_path, tls.out_path], check=True)
        with open(tls.out_path, "rb") as to:
            raw = to.read()
    hits = [n.decode() for n in needles if n in raw]
    return (idx, hits) if hits else None

with tempfile.TemporaryDirectory(prefix="cryptex_scan_") as td:
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 8) as ex:
        for res in ex.map(lambda it: worker(it, td), entries):
            if res:
                print(f"blk_{res[0]:05d}: {res[1]}")
```

After locating the Mach-O blocks containing `CoreText` (`blk_00363..00365` for `__TEXT`, `blk_01658..01662` for `__DATA_CONST`, and `blk_01696..01699` for `__AUTH_CONST`), reconstruct the JSON losslessly as follows:

1. **Parse key section ranges**:
   - `__TEXT.__cstring`: `vm=0x18e1ecca0` (raw UTF-8 strings for all font PostScript names and language keys)
   - `__DATA_CONST.__objc_arraydata`: array element pointer table (example start: `0x1e0848910`)
   - `__AUTH_CONST.__cfstring`: `32B/entry` (`isa`, `flags=0x7c8/0x7d0`, `cstr_ptr`, `length`)
   - `__AUTH_CONST.__objc_dictobj`: `40B/entry` (`isa`, `count`, `keys_ptr`, `vals_ptr`, ...)
   - `__AUTH_CONST.__objc_arrayobj`: `24B/entry` (`isa`, `count`, `elements_ptr`)
2. **Decode arm64e `dyld_shared_cache` chained fixup pointers**:
   ```python
   def decode_ptr(val: int) -> int:
       if val == 0:
           return 0
       if val & (1 << 63):  # PAC auth pointer
           return 0x180000000 + (val & 0xFFFFFFFF)
       return 0x180000000 + (val & 0x7FFFFFFFFFF)  # non-auth rebase
   ```
3. **Output**: Produces `data/coretext/DefaultFontFallbacks.json` (10 generic family keys: `default` / `sans-serif` / `serif` / `monospace` / `ui-monospace` / `ui-rounded` / `ui-serif` / `cursive` / `fantasy` / `common`) and `data/coretext/CTPresetFallbacks.json` (87 preset typefaces). Both files are tracked in Git; a summary is maintained in [docs/fonts/fallback-chain.md](../fonts/fallback-chain.md).
