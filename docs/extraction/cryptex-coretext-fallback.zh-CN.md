# macOS 27 Cryptex 提取与 CoreText 回退链还原

[English](cryptex-coretext-fallback.md) | **简体中文**

> 范围：从新增量更新包（`RIDIFF10` / `BXDIFF50`）中定位并提取 `CoreText`，再从其 Mach-O 常量对象无损还原默认回退字典和预置级联表。

## 1. 为什么常规磁盘路径找不到回退表？

在 `macos_rootfs/System/Library/` 下搜索 `*fallback*.plist` / `*cascade*.plist` 只能找到文档导入辅助映射，**不是系统级 CoreText UI 回退链**：
- `OfficeImport.framework/.../FallbackFonts.plist`（Office 导入回退）
- `TSText.framework/.../TSWPFallbackFonts.plist`、`ReplacementFontMap.plist`（iWork 替换映射）
- `AppKit.framework/.../RTFFontFamilyMappings.plist`（RTF 映射）
- （`Cascade.plist` 是 Apple Intelligence / Siri 同步配置，与字体无关）

新版 macOS 已将 `DefaultFontFallbacks.plist` 与 `CTPresetFallbacks.plist` **直接编译进 `CoreText` Mach-O 二进制**的 `__TEXT.__cstring` 与 `__AUTH_CONST` 编译期常量对象中，而该二进制打包在 OTA 的 Cryptex 差分补丁里。

## 2. 新增量更新包检视与二进制格式实测（`26B7131`）

### 查看与提取 OTA 中的增量补丁文件

```bash
# 列出 OTA 包内的 image_patches / basesystem_patches
ipsw ota ls ~/下载/macos_asset/<资产文件名> | grep -E 'patches/'

# 提取 Cryptex 差分补丁（RIDIFF10）与 BaseSystem 差分补丁（BXDIFF50）
ipsw ota extract ~/下载/macos_asset/<资产文件名> \
  --pattern 'AssetData/payloadv2/(image_patches/cryptex-system-arm64e\.x1|basesystem_patches/arm64eBaseSystem\.dmg)$' \
  --output ~/下载/macos_payloads
```

在 `26B7131__MacOS/AssetData/payloadv2/` 下有两种补丁格式：

### ① `RIDIFF10`（`image_patches/cryptex-system-arm64e.x1`）

- **文件头（前 62 字节 = `0x3e`）**：
  - `0x00..0x08`：魔数 `b"RIDIFF10"`
  - `0x08..0x0C`：版本号 `(1, 1)`（`<HH`）
  - `0x0E..0x3E`（`6 × u64`）：`[0x100000000, 0x3a8000000000000, 0x3e, 0x76352, 0x7637e, 0x59b54ab6]`，精确标记了紧随其后的 **3 段嵌套 `pbzm` 流边界**：

| 流序号 | 文件偏移区间 | `pbzm` 块大小 (`flags`) | 实测内容与规模 |
|---|---|---:|---|
| Stream 1 | `0x0003e .. 0x76352` | `0x100000` (1 MB) | 2 块，解压后 `1,513,375 B`（控制头 / 差分头信息） |
| Stream 2 | `0x76352 .. 0x7637e` | `0x100000` (1 MB) | 小型元数据流 |
| Stream 3 | `0x7637e .. 0x59bcae34` | `0x100000` (1 MB) | 压缩 `0x59b54ab6` (~1.40 GB) → **7,029 块，解压共 `6.86 GB`**；**首字节即 `0xfeedfacf`（64-bit arm64e Mach-O，`dyld_shared_cache` 原始镜像流！）** |

### ② `BXDIFF50`（`basesystem_patches/arm64eBaseSystem.dmg`）

- 前 8 字节为 `b"BXDIFF50"` + 3 个 `u64`（`[0x0, 0x5a779800, 0x0]`），紧跟 `pbzm` 流（`flags=0x100000`）；解压首块即可在 `0x200` 处直接看到 GPT 分区头 **`EFI PART`**，在 `0x4420` 处看到 APFS 容器魔数 **`NXSB`**。

### 通用增量包检视脚本（`inspect_diff_patch.py`）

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

运行示例：

```bash
python3 inspect_diff_patch.py \
  ~/下载/macos_payloads/26B7131__MacOS/AssetData/payloadv2/image_patches/cryptex-system-arm64e.x1 \
  --dec ~/项目/liblzraven/build/lzraven_dec
```

## 3. 多线程流式扫描与无损还原 `CoreText` 回退字典

不必把 6.86 GB 全量写盘后再用 `ipsw` 切分，直接对 Stream 3 做**多线程内存块扫描**即可（24 线程调用 `lzraven_dec` 扫完全部 7,029 块仅需 **14 秒**）：

> **Python 3.15 避坑**：通过 `python3 - <<'EOF'`（标准输入 heredoc）启动 `multiprocessing` 在 Python 3.15 上会因 `forkserver` / `spawn` 重导入 `<stdin>` 崩溃，**务必改用 `concurrent.futures.ThreadPoolExecutor`** + 线程独立临时文件。

最小多线程扫描示例（仅读取 Stream 3 块偏移并定位包含目标特征串的块索引，不将 6.86 GB 落盘）：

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

定位到 `CoreText` 所在的 Mach-O 块（`blk_00363..00365` 为 `__TEXT`，`blk_01658..01662` 为 `__DATA_CONST`，`blk_01696..01699` 为 `__AUTH_CONST`）后，按如下结构无损重构 JSON：

1. **解析关键节区间**：
   - `__TEXT.__cstring`：`vm=0x18e1ecca0`（所有字体 PostScript 名与语言 key 原始 UTF-8 字符串）
   - `__DATA_CONST.__objc_arraydata`：数组元素指针表（起始例：`0x1e0848910`）
   - `__AUTH_CONST.__cfstring`：`32B/项`（`isa`, `flags=0x7c8/0x7d0`, `cstr_ptr`, `length`）
   - `__AUTH_CONST.__objc_dictobj`：`40B/项`（`isa`, `count`, `keys_ptr`, `vals_ptr`, ...）
   - `__AUTH_CONST.__objc_arrayobj`：`24B/项`（`isa`, `count`, `elements_ptr`）
2. **解码 arm64e `dyld_shared_cache` Chained Fixup 指针**：
   ```python
   def decode_ptr(val: int) -> int:
       if val == 0:
           return 0
       if val & (1 << 63):  # PAC auth pointer
           return 0x180000000 + (val & 0xFFFFFFFF)
       return 0x180000000 + (val & 0x7FFFFFFFFFF)  # non-auth rebase
   ```
3. **输出结果**：完整还原得到 `data/coretext/DefaultFontFallbacks.json`（10 个通用家族键：`default` / `sans-serif` / `serif` / `monospace` / `ui-monospace` / `ui-rounded` / `ui-serif` / `cursive` / `fantasy` / `common`）与 `data/coretext/CTPresetFallbacks.json`（87 个预置字面），两者随仓库跟踪，摘要整理为 [docs/fonts/fallback-chain.zh-CN.md](../fonts/fallback-chain.zh-CN.md)。
