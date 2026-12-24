# macOS 27 rootfs / OTA 提取（ipsw + LZRaven + pbzm/YAA1）

[English](rootfs-ota.md) | **简体中文**

> 范围：从 macOS 27 OTA 的 `payloadv2` 中提取并流式解包 `pbzm`/`YAA1`，得到按原始目录布局的 rootfs 和系统字体。适用版本：macOS 27（`26B7131`）。

## 1. 格式演变与核心依赖

传统 `ipsw`（Linux）无法直接解压 macOS 27 `payloadv2` 内层的 `LZRaven` 与 `YAA1` 数据流。完整工具链为：**`ipsw` 抽外层分块 → `liblzraven` 解压 `pbzm` 块 → Python 流式解析 `YAA1` 直接落盘**（避免生成几十 GB 的中间 `.yaa` 文件）。

Fedora 依赖安装（`fish` / `bash` 通用）：

```bash
sudo dnf install -y git gcc make cmake xz-devel python3
```

`ipsw` 不在 Fedora 默认仓库中，需从官方 Release 下载二进制或用 Go 编译安装：

```bash
# 方式 A：从 GitHub Releases 下载对应架构的 Linux 压缩包并放到 PATH 中
# https://github.com/blacktop/ipsw/releases

# 方式 B：Go 编译安装（需提前安装 golang）
go install github.com/blacktop/ipsw/cmd/ipsw@latest
```

## 2. 下载、检视 OTA 与提取 `payloadv2` 分块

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

> **常见坑 #1（输出路径多一层构建号目录）**：`ipsw ota extract` 默认会在输出目录下自动创建构建号子目录（如 `26B7131__MacOS/AssetData/payloadv2/`），不会直接平铺在 `--output` 根目录。

## 3. 编译 `LZRaven` 解码器 (`anat0m1a/liblzraven`)

```bash
mkdir -p ~/项目 && cd ~/项目
git clone https://github.com/anat0m1a/liblzraven.git
cd liblzraven
make -j$(nproc)
```

> **常见坑 #2（无 `CMakeLists.txt`）**：`liblzraven` 使用根目录 `Makefile`，不要新建 `build/` 跑 `cmake`，直接在根目录执行 `make`。
> **常见坑 #3（新版 GCC 触发 `-Werror=format-truncation`）**：`tests/c/test_decode.c` 的 `snprintf` 警告可能触发 `-Werror` 中断。此时 `build/liblzraven.a` 与核心解码器 **`build/lzraven_dec` 通常已生成**，直接验证 `./build/lzraven_dec` 即可；如需完整编完测试，追加 `CFLAGS`：
> ```bash
> make -j$(nproc) CFLAGS="-std=c11 -O2 -Wall -Wextra -Wno-format-truncation -Iinclude -Isrc"
> ```

## 4. `pbzm` 容器与 `YAA1` 归档格式解析

### `pbzm` 块格式（大端序 Big-Endian）

| 偏移 | 长度 | 字段名 | 说明 |
|---:|---:|---|---|
| `0x00` | 4 B | `magic` | 固定 `b"pbzm"` |
| `0x04` | 8 B | `flags` | 标称解压块大小（OTA payload 常见 `0x800000` = 8 MB；Cryptex patch 常见 `0x100000` = 1 MB） |
| `0x0C` 起循环 | 8 B | `unc_size` | `>Q`，解压后字节数 |
| 紧随 | 8 B | `comp_size` | `>Q`，存储字节数 |
| 紧随 | `comp_size` | `payload` | 若 `comp_size == unc_size`，为未压缩原始块；否则为 LZRaven 压缩流，需调用 `lzraven_dec --cap <unc_size>` |

### `YAA1` 流记录格式（小端序 Little-Endian）

> **常见坑 #4（`libNeoAppleArchive` 无可用 CLI）**：开源 `0xilis/libNeoAppleArchive` 在 Linux 上默认只编出静态库 `libNeoAppleArchive.a`，`build/usr/bin/` 为空，因此用 Python 流式状态机直接解析 `YAA1` 性价比最高。

每条记录头格式：4 字节魔数 `b"YAA1"` + 2 字节 `<H` 总头长 `hdr_size`，随后 `(hdr_size - 6)` 字节由多个 `3B key + 1B ftype` 字段组成：

| `ftype` | 负载长度 | 含义 | 常见 Key |
|---|---|---|---|
| `*` | 0 B | 空占位标记 | — |
| `F` | 0 B | 无负载布尔 Flag | — |
| `1` / `2` / `4` / `8` | 1 / 2 / 4 / 8 B | 无符号小端整数 | `TYP`（`D` 目录 / `F` 文件 / `L` 软链）、`MOD`、`UID`、`GID` |
| `P` | `2B len` + `len B` | UTF-8 路径/字符串 | `PAT`（相对路径）、`LNK`（软链目标） |
| `A` / `B` / `C` | 2 / 4 / 8 B | 紧跟在记录头后的二进制 Blob 长度 | `DAT`（文件内容数据块） |
| `S` | 8 B | `u64`（如符号/特殊数值） | — |
| `T` | **12 B** | `u64` 秒 + `u32` 纳秒时间戳 | `MTM` / `CTM`（修改时间） |
| `H` | 32 B | SHA-256 哈希摘要 | — |

## 5. 流式解包完整脚本与系统字体提取

> **常见坑 #5（`fish` shell 语法）**：`fish` 不支持 `cat << 'EOF'` heredoc，多行脚本需通过 `bash -c "cat << 'EOF' > ..."` 或独立 `.py` 文件写入。
> **常见坑 #6（Python 语法校验）**：检查脚本语法应使用 `python3 -m py_compile /tmp/unpack_macos.py`，不是 `-n`。

`unpack_macos.py` 核心逻辑（支持命令行参数指定解码器、payload 目录和输出根目录）：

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

运行示例：

```bash
python3 unpack_macos.py \
  --dec ~/项目/liblzraven/build/lzraven_dec \
  --payload-dir ~/下载/macos_payloads/26B7131__MacOS/AssetData/payloadv2 \
  --out-root <out_root>
```

从还原后的 `<out_root>` 按原路径结构复制全部系统字体文件：

```bash
mkdir -p <fonts_out>
cd <out_root> && \
find . -type f \( -iname "*.ttf" -o -iname "*.otf" -o -iname "*.ttc" \) \
  -exec cp --parents -a {} <fonts_out>/ \;
```

> **常见坑 #7（未先 `cd` 就执行 `find .`）**：若在 `~` 误跑 `find . -exec cp --parents`，会把宿主 `~/.local` 等字体一起扫入目标目录甚至引起自递归复制，必须先 `cd` 进解包根目录。

### 5.1 转换 `hvgl` 可变字体（`PingFangUI.ttc`）

原版 `PingFangUI.ttc` 使用 Apple 私有 `hvgl`/`hvpm` 表，Linux 下无法直接加载。使用仓库自带的 `tools/hvgl2ot` 离线转换：

```bash
# 构建 hvgl2ot（首次）
meson setup tools/hvgl2ot/build tools/hvgl2ot
meson compile -C tools/hvgl2ot/build

# 转换为标准 glyf+gvar 可变 TTC（并自动校验）
tools/hvgl2ot/build/hvgl2ot --format glyf --verify \
  -i <out_root>/System/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/PingFangUI.ttc \
  -o <fonts_out>/PingFangUI_glyf.ttc
```

> **为什么推荐 `--format glyf`**：同时兼容 Linux 下的 Chromium/Skia、Firefox/Gecko 与 FreeType，且编译器会自动为原版仅含 `(0, 4)` 的 `cmap` 子表补充 Windows `(3, 10)` 编码记录（避免 Firefox 误判为空字符集）。若需实验性 `VARC` 输出，将 `--format glyf` 换为 `--format varc`。
