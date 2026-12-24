# macOS 27 rootfs / OTA Extraction (ipsw + LZRaven + pbzm/YAA1)

**English** | [简体中文](rootfs-ota.zh-CN.md)

> Scope: Extracting and stream-unpacking `pbzm`/`YAA1` from macOS 27 OTA `payloadv2` to recover the rootfs and system fonts in their original directory layout. Applies to: macOS 27 (`26B7131`).

## 1. Format Evolution and Core Dependencies

Standard `ipsw` on Linux cannot directly decompress the inner `LZRaven` and `YAA1` streams inside macOS 27 `payloadv2`. The complete toolchain is: **`ipsw` extracts outer chunks → `liblzraven` decompresses `pbzm` blocks → Python stream-parses `YAA1` directly to disk** (avoiding tens of GB of intermediate `.yaa` files).

Fedora dependency installation (works in both `fish` and `bash`):

```bash
sudo dnf install -y git gcc make cmake xz-devel python3
```

`ipsw` is not in Fedora's default repositories; download a binary from the official releases or build it with Go:

```bash
# 方式 A：从 GitHub Releases 下载对应架构的 Linux 压缩包并放到 PATH 中
# https://github.com/blacktop/ipsw/releases

# 方式 B：Go 编译安装（需提前安装 golang）
go install github.com/blacktop/ipsw/cmd/ipsw@latest
```

## 2. Downloading, Inspecting the OTA, and Extracting `payloadv2` Chunks

```bash
# 1. 查询并下载完整 macOS OTA 资产包（约 15 GB，无后缀哈希文件名）
ipsw download ota --platform macos --show-latest
mkdir -p ~/下载/macos_asset
ipsw download ota --platform macos --output ~/下载/macos_asset

# 2. 查看 OTA 元信息与 payloadv2 内全部文件清单（含补丁包）
ipsw ota info ~/下载/macos_asset/<资产文件名>
ipsw ota ls ~/下载/macos_asset/<资产文件名> | grep -E 'AssetData/payloadv2/'

# 3. 提取外层封装的 payload.000 ~ payload.054 分块
mkdir -p ~/下载/macos_payloads
ipsw ota extract ~/下载/macos_asset/<资产文件名> \
  --pattern 'AssetData/payloadv2/payload\.\d+$' \
  --output ~/下载/macos_payloads
```

> **Common pitfall #1 (extra build-number subdirectory in output path)**: By default, `ipsw ota extract` creates a build-number subdirectory under `--output` (such as `26B7131__MacOS/AssetData/payloadv2/`) instead of extracting directly into the `--output` root.

## 3. Building the `LZRaven` Decoder (`anat0m1a/liblzraven`)

```bash
mkdir -p ~/项目 && cd ~/项目
git clone https://github.com/anat0m1a/liblzraven.git
cd liblzraven
make -j$(nproc)
```

> **Common pitfall #2 (no `CMakeLists.txt`)**: `liblzraven` uses a root-level `Makefile`. Do not create `build/` and run `cmake`; run `make` directly in the repository root.
> **Common pitfall #3 (newer GCC triggers `-Werror=format-truncation`)**: An `snprintf` warning in `tests/c/test_decode.c` can trip `-Werror` and abort the build. At that point `build/liblzraven.a` and the core decoder **`build/lzraven_dec` are usually already built**—verify `./build/lzraven_dec` directly. To finish building the tests as well, override `CFLAGS`:
> ```bash
> make -j$(nproc) CFLAGS="-std=c11 -O2 -Wall -Wextra -Wno-format-truncation -Iinclude -Isrc"
> ```

## 4. `pbzm` Container and `YAA1` Archive Format Breakdown

### `pbzm` Block Format (Big-Endian)

| Offset | Length | Field | Description |
|---:|---:|---|---|
| `0x00` | 4 B | `magic` | Fixed `b"pbzm"` |
| `0x04` | 8 B | `flags` | Nominal decompressed block size (commonly `0x800000` = 8 MB for OTA payloads; `0x100000` = 1 MB for Cryptex patches) |
| From `0x0C` (loop) | 8 B | `unc_size` | `>Q`, decompressed byte length |
| Following | 8 B | `comp_size` | `>Q`, stored byte length |
| Following | `comp_size` | `payload` | If `comp_size == unc_size`, an uncompressed raw block; otherwise an LZRaven-compressed stream decoded via `lzraven_dec --cap <unc_size>` |

### `YAA1` Stream Record Format (Little-Endian)

> **Common pitfall #4 (no usable CLI in `libNeoAppleArchive`)**: On Linux, open-source `0xilis/libNeoAppleArchive` builds only the static library `libNeoAppleArchive.a` by default, leaving `build/usr/bin/` empty. A streaming Python state machine parsing `YAA1` directly is the most practical approach.

Each record header consists of the 4-byte magic `b"YAA1"` + a 2-byte `<H` total header length `hdr_size`, followed by `(hdr_size - 6)` bytes containing `3B key + 1B ftype` fields:

| `ftype` | Payload Length | Meaning | Common Keys |
|---|---|---|---|
| `*` | 0 B | Empty placeholder marker | — |
| `F` | 0 B | Valueless boolean flag | — |
| `1` / `2` / `4` / `8` | 1 / 2 / 4 / 8 B | Unsigned little-endian integer | `TYP` (`D` directory / `F` file / `L` symlink), `MOD`, `UID`, `GID` |
| `P` | `2B len` + `len B` | UTF-8 path/string | `PAT` (relative path), `LNK` (symlink target) |
| `A` / `B` / `C` | 2 / 4 / 8 B | Length of a binary blob immediately following the header | `DAT` (file content data block) |
| `S` | 8 B | `u64` (e.g., symbolic/special numeric value) | — |
| `T` | **12 B** | `u64` seconds + `u32` nanoseconds timestamp | `MTM` / `CTM` (modification time) |
| `H` | 32 B | SHA-256 hash digest | — |

## 5. Full Streaming Unpack Script and System Font Extraction

> **Common pitfall #5 (`fish` shell syntax)**: `fish` does not support `cat << 'EOF'` heredocs. Write multiline scripts via `bash -c "cat << 'EOF' > ..."` or as a standalone `.py` file.
> **Common pitfall #6 (Python syntax check)**: Check script syntax with `python3 -m py_compile /tmp/unpack_macos.py`, not `-n`.

Core logic of `unpack_macos.py` (accepts CLI arguments for the decoder, payload directory, and output root):

```python
import argparse, glob, os, struct, subprocess, tempfile

ap = argparse.ArgumentParser(description="Stream-unpack macOS pbzm/YAA1 OTA payloadv2")
ap.add_argument("--dec", required=True, help="Path to lzraven_dec binary")
ap.add_argument("--payload-dir", required=True, help="Directory containing payload.000..NNN")
ap.add_argument("--out-root", required=True, help="Destination rootfs directory")
args = ap.parse_args()

dec = os.path.expanduser(args.dec)
payload_dir = os.path.expanduser(args.payload_dir)
out_root = os.path.abspath(os.path.expanduser(args.out_root))
files = sorted(glob.glob(os.path.join(payload_dir, "payload.[0-9][0-9][0-9]")))
if not files:
    raise SystemExit(f"No payload.NNN files found in {payload_dir}")

os.makedirs(out_root, exist_ok=True)
tmpdir = tempfile.TemporaryDirectory(prefix="pbzm_unpack_")
tmp_in = os.path.join(tmpdir.name, "blk.rav")
tmp_out = os.path.join(tmpdir.name, "blk.bin")

class Stream:
    def __init__(self, gen):
        self.gen = gen
        self.buf = bytearray()
        self.pos = 0
        self.eof = False

    def read(self, n):
        while len(self.buf) - self.pos < n and not self.eof:
            if self.pos > 0:
                del self.buf[:self.pos]
                self.pos = 0
            try:
                self.buf.extend(next(self.gen))
            except StopIteration:
                self.eof = True
        end = min(self.pos + n, len(self.buf))
        res = bytes(self.buf[self.pos:end])
        self.pos = end
        return res

    def skip(self, n):
        while n > 0:
            avail = len(self.buf) - self.pos
            if avail >= n:
                self.pos += n
                return
            n -= avail
            self.buf.clear()
            self.pos = 0
            try:
                self.buf.extend(next(self.gen))
            except StopIteration:
                self.eof = True
                return

def block_gen():
    for path in files:
        with open(path, "rb") as f:
            if f.read(4) != b"pbzm":
                raise ValueError(f"bad magic in {path}")
            f.read(8)  # flags
            while True:
                hdr = f.read(16)
                if not hdr:
                    break
                unc_size, comp_size = struct.unpack(">QQ", hdr)
                data = f.read(comp_size)
                if comp_size == unc_size:
                    yield data
                else:
                    with open(tmp_in, "wb") as ti:
                        ti.write(data)
                    subprocess.run([dec, "--cap", str(unc_size), tmp_in, tmp_out], check=True)
                    with open(tmp_out, "rb") as to:
                        yield to.read()

st = Stream(block_gen())
while True:
    magic = st.read(4)
    if not magic:
        break
    if magic != b"YAA1":
        raise ValueError(f"unexpected magic: {magic!r}")
    hdr_size = struct.unpack("<H", st.read(2))[0]
    hdr = st.read(hdr_size - 6)

    i, fields, blobs = 0, {}, []
    while i < len(hdr):
        key, ftype = hdr[i:i+3].decode("ascii", "ignore"), chr(hdr[i+3])
        i += 4
        if ftype == "*":
            continue
        elif ftype == "1": val = hdr[i]; i += 1
        elif ftype == "2": val = struct.unpack("<H", hdr[i:i+2])[0]; i += 2
        elif ftype == "4": val = struct.unpack("<I", hdr[i:i+4])[0]; i += 4
        elif ftype == "8": val = struct.unpack("<Q", hdr[i:i+8])[0]; i += 8
        elif ftype == "P":
            slen = struct.unpack("<H", hdr[i:i+2])[0]; i += 2
            val = hdr[i:i+slen].decode("utf-8", "surrogateescape"); i += slen
        elif ftype in ("A", "B", "C"):
            w = {"A": 2, "B": 4, "C": 8}[ftype]
            val = int.from_bytes(hdr[i:i+w], "little"); i += w
            blobs.append((key, val))
        elif ftype == "S": val = struct.unpack("<Q", hdr[i:i+8])[0]; i += 8
        elif ftype == "T": val = struct.unpack("<QI", hdr[i:i+12]); i += 12
        elif ftype == "F": val = True
        elif ftype == "H": val = hdr[i:i+32]; i += 32
        else: raise ValueError(f"unknown field type {ftype!r} for {key!r}")
        fields[key] = val

    typ = chr(fields.get("TYP", 0))
    rel = fields.get("PAT", "").lstrip("/")
    target = os.path.normpath(os.path.join(out_root, rel)) if rel else out_root
    if target != out_root and not target.startswith(out_root + os.sep):
        for _, blen in blobs: st.skip(blen)
        continue

    if typ == "D":
        os.makedirs(target, exist_ok=True)
        for _, blen in blobs: st.skip(blen)
    elif typ == "F":
        os.makedirs(os.path.dirname(target), exist_ok=True)
        wrote = False
        for key, blen in blobs:
            if key == "DAT" and not wrote:
                with open(target, "wb") as out:
                    rem = blen
                    while rem > 0:
                        chunk = st.read(min(rem, 1048576))
                        out.write(chunk)
                        rem -= len(chunk)
                wrote = True
            else:
                st.skip(blen)
        if not wrote:
            open(target, "wb").close()
    elif typ == "L":
        os.makedirs(os.path.dirname(target), exist_ok=True)
        lnk = fields.get("LNK", "")
        if lnk:
            if os.path.lexists(target): os.unlink(target)
            os.symlink(lnk, target)
        for _, blen in blobs: st.skip(blen)
    else:
        for _, blen in blobs: st.skip(blen)

tmpdir.cleanup()
```

Example invocation:

```bash
python3 unpack_macos.py \
  --dec ~/项目/liblzraven/build/lzraven_dec \
  --payload-dir ~/下载/macos_payloads/26B7131__MacOS/AssetData/payloadv2 \
  --out-root <out_root>
```

Copy all system font files from the extracted `<out_root>` while preserving their original path hierarchy:

```bash
mkdir -p <fonts_out>
cd <out_root> && \
find . -type f \( -iname "*.ttf" -o -iname "*.otf" -o -iname "*.ttc" \) \
  -exec cp --parents -a {} <fonts_out>/ \;
```

> **Common pitfall #7 (running `find .` before `cd`)**: Accidentally running `find . -exec cp --parents` from `~` will sweep in host fonts such as `~/.local` and can even cause self-recursive copying. Always `cd` into the unpacked root first.

### 5.1 Converting `hvgl` Variable Fonts (`PingFangUI.ttc`)

The original `PingFangUI.ttc` uses Apple-private `hvgl`/`hvpm` tables and cannot be loaded directly on Linux. Convert it offline with the bundled `tools/hvgl2ot` tool:

```bash
# 构建 hvgl2ot（首次）
meson setup tools/hvgl2ot/build tools/hvgl2ot
meson compile -C tools/hvgl2ot/build

# 转换为标准 glyf+gvar 可变 TTC（并自动校验）
tools/hvgl2ot/build/hvgl2ot --format glyf --verify \
  -i <out_root>/System/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/PingFangUI.ttc \
  -o <fonts_out>/PingFangUI_glyf.ttc
```

> **Why `--format glyf` is recommended**: It works across Chromium/Skia, Firefox/Gecko, and FreeType on Linux, and the compiler automatically adds a Windows `(3, 10)` encoding record to `cmap` subtables that originally only had `(0, 4)` (preventing Firefox from treating the font as having an empty character set). For experimental `VARC` output, replace `--format glyf` with `--format varc`.
