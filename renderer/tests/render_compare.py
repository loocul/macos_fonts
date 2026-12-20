#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare FreeType hintnone output with libft_macsmooth.so OFF vs Levels 1..3."""
import ctypes
import json
import os
import subprocess
import sys

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SO_PATH = os.path.join(ROOT, "build", "libft_macsmooth.so")
OUT_PNG = os.path.join(ROOT, "build", "render_compare.png")
OUT_PNG_L3 = os.path.join(ROOT, "build", "render_compare_l3.png")
DATA_ROOT = os.environ.get("MACSMOOTH_FONT_ROOT") or os.path.normpath(
    os.path.join(ROOT, "..", "data", "macos-rootfs")
)

FONTS = [
    ("SFNS.ttf", os.path.join(DATA_ROOT, "System/Library/Fonts/SFNS.ttf")),
    ("NewYork.ttf", os.path.join(DATA_ROOT, "System/Library/Fonts/NewYork.ttf")),
    ("Menlo.ttc", os.path.join(DATA_ROOT, "System/Library/Fonts/Menlo.ttc")),
    (
        "SF-Mono.otf",
        os.path.join(
            DATA_ROOT,
            "System/Applications/Utilities/Terminal.app/Contents/Resources/Fonts/SF-Mono-Regular.otf",
        ),
    ),
]
SIZES = [20, 26, 30, 34]
SAMPLE_TEXT = "Hamburgerfontsiv 0123456789"


def worker_render(font_path: str, px: int):
    ft = ctypes.CDLL("libfreetype.so.6")

    class FT_Vector(ctypes.Structure):
        _fields_ = [("x", ctypes.c_long), ("y", ctypes.c_long)]

    class FT_Bitmap(ctypes.Structure):
        _fields_ = [
            ("rows", ctypes.c_uint),
            ("width", ctypes.c_uint),
            ("pitch", ctypes.c_int),
            ("buffer", ctypes.POINTER(ctypes.c_ubyte)),
            ("num_grays", ctypes.c_ushort),
            ("pixel_mode", ctypes.c_ubyte),
            ("palette_mode", ctypes.c_ubyte),
            ("palette", ctypes.c_void_p),
        ]

    class FT_Glyph_Metrics(ctypes.Structure):
        _fields_ = [
            ("width", ctypes.c_long),
            ("height", ctypes.c_long),
            ("horiBearingX", ctypes.c_long),
            ("horiBearingY", ctypes.c_long),
            ("horiAdvance", ctypes.c_long),
            ("vertBearingX", ctypes.c_long),
            ("vertBearingY", ctypes.c_long),
            ("vertAdvance", ctypes.c_long),
        ]

    class FT_Outline(ctypes.Structure):
        _fields_ = [
            ("n_contours", ctypes.c_ushort),
            ("n_points", ctypes.c_ushort),
            ("points", ctypes.c_void_p),
            ("tags", ctypes.c_void_p),
            ("contours", ctypes.c_void_p),
            ("flags", ctypes.c_int),
        ]

    class FT_GlyphSlotRec(ctypes.Structure):
        _fields_ = [
            ("library", ctypes.c_void_p),
            ("face", ctypes.c_void_p),
            ("next", ctypes.c_void_p),
            ("glyph_index", ctypes.c_uint),
            ("generic_data", ctypes.c_void_p),
            ("generic_finalizer", ctypes.c_void_p),
            ("metrics", FT_Glyph_Metrics),
            ("linearHoriAdvance", ctypes.c_long),
            ("linearVertAdvance", ctypes.c_long),
            ("advance", FT_Vector),
            ("format", ctypes.c_uint),
            ("bitmap", FT_Bitmap),
            ("bitmap_left", ctypes.c_int),
            ("bitmap_top", ctypes.c_int),
            ("outline", FT_Outline),
        ]

    class FT_FaceRec(ctypes.Structure):
        _fields_ = [
            ("num_faces", ctypes.c_long),
            ("face_index", ctypes.c_long),
            ("face_flags", ctypes.c_long),
            ("style_flags", ctypes.c_long),
            ("num_glyphs", ctypes.c_long),
            ("family_name", ctypes.c_char_p),
            ("style_name", ctypes.c_char_p),
            ("num_fixed_sizes", ctypes.c_int),
            ("available_sizes", ctypes.c_void_p),
            ("num_charmaps", ctypes.c_int),
            ("charmaps", ctypes.c_void_p),
            ("generic_data", ctypes.c_void_p),
            ("generic_finalizer", ctypes.c_void_p),
            ("bbox", ctypes.c_long * 4),
            ("units_per_EM", ctypes.c_ushort),
            ("ascender", ctypes.c_short),
            ("descender", ctypes.c_short),
            ("height", ctypes.c_short),
            ("max_advance_width", ctypes.c_short),
            ("max_advance_height", ctypes.c_short),
            ("underline_position", ctypes.c_short),
            ("underline_thickness", ctypes.c_short),
            ("glyph", ctypes.POINTER(FT_GlyphSlotRec)),
        ]

    lib = ctypes.c_void_p()
    assert ft.FT_Init_FreeType(ctypes.byref(lib)) == 0
    face = ctypes.POINTER(FT_FaceRec)()
    assert ft.FT_New_Face(lib, font_path.encode(), 0, ctypes.byref(face)) == 0
    assert ft.FT_Set_Pixel_Sizes(face, 0, px) == 0

    FT_LOAD_RENDER = 1 << 2
    FT_LOAD_NO_HINTING = 1 << 1
    flags = FT_LOAD_NO_HINTING | FT_LOAD_RENDER

    glyphs = []
    total_ink = 0
    for ch in SAMPLE_TEXT:
        assert ft.FT_Load_Char(face, ord(ch), flags) == 0
        slot = face.contents.glyph.contents
        bm = slot.bitmap
        w, h, pitch = int(bm.width), int(bm.rows), abs(int(bm.pitch))
        raw = bytes(bm.buffer[: h * pitch]) if (w > 0 and h > 0) else b""
        if raw:
            # Trim pitch padding
            rows_bytes = [raw[r * pitch : r * pitch + w] for r in range(h)]
            trimmed = b"".join(rows_bytes)
        else:
            trimmed = b""
        total_ink += sum(trimmed)
        glyphs.append({
            "w": w,
            "h": h,
            "left": int(slot.bitmap_left),
            "top": int(slot.bitmap_top),
            "adv_x": int(slot.advance.x),
            "hori_adv": int(slot.metrics.horiAdvance),
            "hex": trimmed.hex(),
        })

    ft.FT_Done_Face(face)
    ft.FT_Done_FreeType(lib)
    print(json.dumps({"total_ink": total_ink, "glyphs": glyphs}))


def run_worker(
    font_path: str,
    px: int,
    enable: int,
    level: int,
    dilator: str = "cg",
    fir: int = 1,
    theme: str | None = None,
):
    env = os.environ.copy()
    env["LD_PRELOAD"] = SO_PATH
    env["MACSMOOTH_ENABLE"] = str(enable)
    env["MACSMOOTH_LEVEL"] = str(level)
    env["MACSMOOTH_DILATOR"] = dilator
    env["MACSMOOTH_FIR"] = str(fir)
    if theme is not None:
        env["MACSMOOTH_THEME"] = theme
    env["FREETYPE_PROPERTIES"] = "cff:no-stem-darkening=1"
    out = subprocess.check_output(
        [sys.executable, __file__, "--worker", font_path, str(px)],
        env=env,
        text=True,
    )
    return json.loads(out)


def render_line_image(glyphs, width=760, height=52, baseline_y=36) -> Image.Image:
    # Black text on white background in linear-ish preview (gamma 2.0 on white)
    img = Image.new("L", (width, height), 255)
    pen_x = 12.0
    for g in glyphs:
        w, h = g["w"], g["h"]
        if w > 0 and h > 0:
            data = bytes.fromhex(g["hex"])
            gx = int(round(pen_x)) + g["left"]
            gy = baseline_y - g["top"]
            for row in range(h):
                py = gy + row
                if py < 0 or py >= height:
                    continue
                for col in range(w):
                    px = gx + col
                    if px < 0 or px >= width:
                        continue
                    cov = data[row * w + col] / 255.0
                    # Layer 3 gamma=2.0 dark-on-light compositing preview
                    out_lin = (1.0 - cov) * 1.0
                    val = int(round((out_lin ** 0.5) * 255.0))
                    cur = img.getpixel((px, py))
                    if val < cur:
                        img.putpixel((px, py), val)
        pen_x += g["adv_x"] / 64.0
    return img


def _srgb_to_linear(c: float) -> float:
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def _linear_to_srgb(c: float) -> float:
    return c * 12.92 if c <= 0.0031308 else 1.055 * (c ** (1.0 / 2.4)) - 0.055


# Analytical 32-entry dual-polarity coverage compensation curves (gamma = 1.666).
BLACK_ON_WHITE_MAP = tuple(
    int(round(255.0 * (1.0 - (1.0 - k / 31.0) ** (1.0 / 1.666)))) for k in range(32)
)
WHITE_ON_BLACK_MAP = tuple(
    int(round(255.0 * (1.0 - (1.0 - k / 31.0) ** 1.666))) for k in range(32)
)


def _blend_pixel_l3(bg: float, fg: float, cov8: int, mode: str) -> float:
    if cov8 <= 0:
        return bg
    cov = cov8 / 255.0
    if mode == "srgb_naive":
        return bg * (1.0 - cov) + fg * cov
    if mode == "quartzcore_lut":
        lut = BLACK_ON_WHITE_MAP if fg < bg else WHITE_ON_BLACK_MAP
        eff = lut[min(31, cov8 >> 3)] / 255.0
        return bg * (1.0 - eff) + fg * eff
    if mode == "cg_gamma2":
        bg_l = bg * bg
        fg_l = fg * fg
        return (bg_l * (1.0 - cov) + fg_l * cov) ** 0.5
    if mode == "iec_srgb_linear":
        bg_l = _srgb_to_linear(bg)
        fg_l = _srgb_to_linear(fg)
        return _linear_to_srgb(bg_l * (1.0 - cov) + fg_l * cov)
    raise ValueError(f"Unknown Layer 3 mode: {mode}")


def render_line_image_l3(
    glyphs,
    mode: str,
    fg_u8: int,
    bg_u8: int,
    width: int = 760,
    height: int = 52,
    baseline_y: int = 36,
) -> tuple[Image.Image, float]:
    img = Image.new("L", (width, height), bg_u8)
    fg = fg_u8 / 255.0
    pen_x = 12.0
    for g in glyphs:
        w, h = g["w"], g["h"]
        if w > 0 and h > 0:
            data = bytes.fromhex(g["hex"])
            gx = int(round(pen_x)) + g["left"]
            gy = baseline_y - g["top"]
            for row in range(h):
                py = gy + row
                if py < 0 or py >= height:
                    continue
                for col in range(w):
                    px = gx + col
                    if px < 0 or px >= width:
                        continue
                    cov8 = data[row * w + col]
                    if cov8 == 0:
                        continue
                    cur = img.getpixel((px, py)) / 255.0
                    out = _blend_pixel_l3(cur, fg, cov8, mode)
                    img.putpixel((px, py), max(0, min(255, int(round(out * 255.0)))))
        pen_x += g["adv_x"] / 64.0
    total_contrast = sum(abs(p - bg_u8) for p in img.tobytes())
    return img, total_contrast / (width * height)


def run_layer3_compare():
    l3_fonts = [
        ("SFNS.ttf", FONTS[0][1]),
        ("Menlo.ttc", FONTS[2][1]),
    ]
    px = 26
    modes = ("srgb_naive", "quartzcore_lut", "cg_gamma2", "iec_srgb_linear")
    polarities = (
        ("Dark-on-Light", "light", 0, 255, 255, 64),
        ("Light-on-Dark", "dark", 255, 0, 16, 224),
    )

    print("| Font | Polarity | Mode | Mean |px - bg| |")
    print("| :--- | :--- | :--- | :---: |")

    strips = []
    for fname, fpath in l3_fonts:
        for pol_name, theme, fg_u8, bg_u8, panel_bg, label_fg in polarities:
            res = run_worker(fpath, px, enable=1, level=2, theme=theme)
            for mode in modes:
                im, mean_delta = render_line_image_l3(
                    res["glyphs"], mode=mode, fg_u8=fg_u8, bg_u8=bg_u8
                )
                print(f"| {fname} {px}px | {pol_name} | {mode} | {mean_delta:.2f} |")
                strips.append((f"{fname} {pol_name[:5]} {mode}", panel_bg, label_fg, im))

    row_h = 52
    canvas = Image.new("L", (1000, row_h * len(strips)), 255)
    draw = ImageDraw.Draw(canvas)
    for idx, (lbl, panel_bg, label_fg, im) in enumerate(strips):
        y = idx * row_h
        draw.rectangle([0, y, 1000, y + row_h - 1], fill=panel_bg)
        draw.text((8, y + 18), lbl, fill=label_fg)
        canvas.paste(im, (240, y))
    canvas.save(OUT_PNG_L3)
    print(f"\nSaved Layer 3 visual comparison to {OUT_PNG_L3}")


def main():
    if len(sys.argv) == 4 and sys.argv[1] == "--worker":
        worker_render(sys.argv[2], int(sys.argv[3]))
        return

    if not os.path.exists(SO_PATH):
        print(f"Missing {SO_PATH}", file=sys.stderr)
        sys.exit(1)

    if len(sys.argv) == 2 and sys.argv[1] == "--layer3":
        run_layer3_compare()
        return

    print("| Font | Size | OFF ink | L1 delta | L2 (CG+FIR) | L2 (FT+noFIR) | L3 delta | Max adv diff |")
    print("| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |")

    strips = []
    for fname, fpath in FONTS:
        for px in SIZES:
            base = run_worker(fpath, px, enable=0, level=2)
            l1 = run_worker(fpath, px, enable=1, level=1)
            l2 = run_worker(fpath, px, enable=1, level=2)
            l2_ft = run_worker(fpath, px, enable=1, level=2, dilator="ft", fir=0)
            l3 = run_worker(fpath, px, enable=1, level=3)

            max_adv_diff = max(
                abs(a["hori_adv"] - b["hori_adv"])
                for res in (l1, l2, l2_ft, l3)
                for a, b in zip(base["glyphs"], res["glyphs"])
            )
            assert max_adv_diff == 0, f"Advance mismatch on {fname}@{px}: {max_adv_diff}"

            b_ink = base["total_ink"]
            d1 = 100.0 * (l1["total_ink"] - b_ink) / b_ink
            d2 = 100.0 * (l2["total_ink"] - b_ink) / b_ink
            d2_ft = 100.0 * (l2_ft["total_ink"] - b_ink) / b_ink
            d3 = 100.0 * (l3["total_ink"] - b_ink) / b_ink
            print(f"| {fname} | {px} px | {b_ink} | +{d1:.1f}% | +{d2:.1f}% | +{d2_ft:.1f}% | +{d3:.1f}% | {max_adv_diff} |")

            if px in (26, 30):
                strips.append((f"{fname} {px}px OFF", render_line_image(base["glyphs"])))
                strips.append((f"{fname} {px}px FT ", render_line_image(l2_ft["glyphs"])))
                strips.append((f"{fname} {px}px CG ", render_line_image(l2["glyphs"])))

    row_h = 52
    canvas = Image.new("L", (960, row_h * len(strips)), 255)
    draw = ImageDraw.Draw(canvas)
    for idx, (lbl, im) in enumerate(strips):
        y = idx * row_h
        draw.text((8, y + 18), lbl, fill=64)
        canvas.paste(im, (200, y))
    canvas.save(OUT_PNG)
    print(f"\nSaved visual comparison to {OUT_PNG}")


if __name__ == "__main__":
    main()
