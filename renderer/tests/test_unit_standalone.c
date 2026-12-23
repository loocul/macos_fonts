/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_BBOX_H
#include FT_BITMAP_H
#include FT_MULTIPLE_MASTERS_H

#include "config.h"
#include "dilation.h"
#include "filter.h"
#include "fir_filter.h"
#include "outline_dilate.h"

#define CHECK(expr)                                                                               \
    do {                                                                                          \
        if (!(expr)) {                                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);                       \
            abort();                                                                              \
        }                                                                                         \
    } while (0)

static void put_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* Build a minimal valid 2-glyph (0=.notdef, 1='A') TrueType font in memory (~350 bytes). */
static size_t build_tiny_ttf(uint8_t *buf, size_t cap) {
    memset(buf, 0, cap);

    /* Table payloads */
    /* 1. cmap: format 4 mapping U+0041 ('A') -> gid 1 */
    uint8_t cmap[40] = {0};
    put_be16(cmap + 0, 0);   /* version */
    put_be16(cmap + 2, 1);   /* numTables */
    put_be16(cmap + 4, 3);   /* platformID = Windows */
    put_be16(cmap + 6, 1);   /* encodingID = Unicode BMP */
    put_be32(cmap + 8, 12);  /* offset */
    put_be16(cmap + 12, 4);  /* format = 4 */
    put_be16(cmap + 14, 28); /* length */
    put_be16(cmap + 16, 0);  /* language */
    put_be16(cmap + 18, 4);  /* segCountX2 = 2*2 */
    put_be16(cmap + 20, 4);  /* searchRange */
    put_be16(cmap + 22, 1);  /* entrySelector */
    put_be16(cmap + 24, 0);  /* rangeShift */
    put_be16(cmap + 26, 'A');
    put_be16(cmap + 28, 0xFFFF);
    put_be16(cmap + 30, 0);
    put_be16(cmap + 32, 'A');
    put_be16(cmap + 34, 0xFFFF);
    put_be16(cmap + 36, (uint16_t)(1 - (int)'A')); /* idDelta */
    put_be16(cmap + 38, 1);
    /* Wait: idRangeOffset needs 4 bytes for 2 segments -> total length 42 bytes */
    uint8_t cmap4[44] = {0};
    memcpy(cmap4, cmap, 38);
    put_be16(cmap4 + 14, 32); /* subtable length = 44 - 12 = 32 */
    put_be16(cmap4 + 38, 1);  /* idDelta[1] = 1 -> 0xFFFF + 1 = 0 */
    put_be16(cmap4 + 40, 0);  /* idRangeOffset[0] */
    put_be16(cmap4 + 42, 0);  /* idRangeOffset[1] */

    /* 2. glyf: glyph 0 empty, glyph 1 square (100,0)-(600,0)-(600,700)-(100,700) */
    uint8_t glyf[28] = {0};
    put_be16(glyf + 0, 1);    /* numberOfContours = 1 */
    put_be16(glyf + 2, 100);  /* xMin */
    put_be16(glyf + 4, 0);    /* yMin */
    put_be16(glyf + 6, 600);  /* xMax */
    put_be16(glyf + 8, 700);  /* yMax */
    put_be16(glyf + 10, 3);   /* endPtsOfContours[0] = 3 */
    put_be16(glyf + 12, 0);   /* instructionLength = 0 */
    /* flags: all 4 points on-curve (0x01), positive/zero 1-byte deltas */
    glyf[14] = 0x01 | 0x02 | 0x10; /* pt0: dx=+100, dy=0 (y_same) */
    glyf[15] = 0x01 | 0x02 | 0x20; /* pt1: dx=+500, dy=0? wait: 0x02=x_short, 0x10=x_pos */
    /* Let's use explicit 16-bit deltas (flag = 0x01 for all 4 points) -> super clean! */
    uint8_t glyf_clean[36] = {0};
    put_be16(glyf_clean + 0, 1);
    put_be16(glyf_clean + 2, 100);
    put_be16(glyf_clean + 4, 0);
    put_be16(glyf_clean + 6, 600);
    put_be16(glyf_clean + 8, 700);
    put_be16(glyf_clean + 10, 3);
    put_be16(glyf_clean + 12, 0);
    glyf_clean[14] = 0x01;
    glyf_clean[15] = 0x01;
    glyf_clean[16] = 0x01;
    glyf_clean[17] = 0x01;
    /* X deltas (int16 BE): +100, +500, 0, -500 */
    put_be16(glyf_clean + 18, 100);
    put_be16(glyf_clean + 20, 500);
    put_be16(glyf_clean + 22, 0);
    put_be16(glyf_clean + 24, (uint16_t)-500);
    /* Y deltas (int16 BE): 0, 0, +700, 0 */
    put_be16(glyf_clean + 26, 0);
    put_be16(glyf_clean + 28, 0);
    put_be16(glyf_clean + 30, 700);
    put_be16(glyf_clean + 32, 0);
    /* padded to 36 bytes */

    /* 3. head (54 bytes) */
    uint8_t head[54] = {0};
    put_be32(head + 0, 0x00010000);
    put_be32(head + 4, 0x00010000);
    put_be32(head + 12, 0x5F0F3CF5);
    put_be16(head + 18, 1000); /* unitsPerEm */
    put_be16(head + 40, 600);  /* xMax */
    put_be16(head + 42, 700);  /* yMax */
    put_be16(head + 46, 8);    /* lowestRecPPEM */
    put_be16(head + 50, 0);    /* indexToLocFormat = 0 (short) */

    /* 4. hhea (36 bytes) */
    uint8_t hhea[36] = {0};
    put_be32(hhea + 0, 0x00010000);
    put_be16(hhea + 4, 800);
    put_be16(hhea + 6, (uint16_t)-200);
    put_be16(hhea + 10, 700); /* advanceWidthMax */
    put_be16(hhea + 34, 2);   /* numberOfHMetrics */

    /* 5. hmtx (8 bytes) */
    uint8_t hmtx[8] = {0};
    put_be16(hmtx + 0, 500);
    put_be16(hmtx + 2, 0);
    put_be16(hmtx + 4, 700);
    put_be16(hmtx + 6, 100);

    /* 6. loca (6 bytes: 0, 0, 36/2=18) */
    uint8_t loca[6] = {0};
    put_be16(loca + 0, 0);
    put_be16(loca + 2, 0);
    put_be16(loca + 4, 18);

    /* 7. maxp (32 bytes) */
    uint8_t maxp[32] = {0};
    put_be32(maxp + 0, 0x00010000);
    put_be16(maxp + 4, 2); /* numGlyphs */
    put_be16(maxp + 6, 4); /* maxPoints */
    put_be16(maxp + 8, 1); /* maxContours */

    struct {
        const char *tag;
        const uint8_t *data;
        uint32_t len;
    } tables[7] = {
        {"cmap", cmap4, sizeof(cmap4)},
        {"glyf", glyf_clean, sizeof(glyf_clean)},
        {"head", head, sizeof(head)},
        {"hhea", hhea, sizeof(hhea)},
        {"hmtx", hmtx, sizeof(hmtx)},
        {"loca", loca, sizeof(loca)},
        {"maxp", maxp, sizeof(maxp)},
    };

    put_be32(buf + 0, 0x00010000);
    put_be16(buf + 4, 7);
    put_be16(buf + 6, 64);
    put_be16(buf + 8, 2);
    put_be16(buf + 10, 48);

    size_t off = 12 + 7 * 16;
    for (int i = 0; i < 7; i++) {
        size_t dir = 12 + (size_t)i * 16;
        memcpy(buf + dir, tables[i].tag, 4);
        put_be32(buf + dir + 4, 0);
        put_be32(buf + dir + 8, (uint32_t)off);
        put_be32(buf + dir + 12, tables[i].len);
        CHECK(off + tables[i].len <= cap);
        memcpy(buf + off, tables[i].data, tables[i].len);
        off += (tables[i].len + 3u) & ~3u;
    }
    return off;
}

/* Build a minimal valid 2-glyph variable TTF ('opsz' [12..72 def 20], 'GRAD' [-1..1 def 0]). */
static size_t build_var_ttf(uint8_t *buf, size_t cap) {
    memset(buf, 0, cap);

    uint8_t cmap4[44] = {0};
    put_be16(cmap4 + 2, 1);
    put_be16(cmap4 + 4, 3);
    put_be16(cmap4 + 6, 1);
    put_be32(cmap4 + 8, 12);
    put_be16(cmap4 + 12, 4);
    put_be16(cmap4 + 14, 32);
    put_be16(cmap4 + 18, 4);
    put_be16(cmap4 + 20, 4);
    put_be16(cmap4 + 22, 1);
    put_be16(cmap4 + 26, 'A');
    put_be16(cmap4 + 28, 0xFFFF);
    put_be16(cmap4 + 32, 'A');
    put_be16(cmap4 + 34, 0xFFFF);
    put_be16(cmap4 + 36, (uint16_t)(1 - (int)'A'));
    put_be16(cmap4 + 38, 1);

    uint8_t glyf_clean[36] = {0};
    put_be16(glyf_clean + 0, 1);
    put_be16(glyf_clean + 2, 100);
    put_be16(glyf_clean + 6, 600);
    put_be16(glyf_clean + 8, 700);
    put_be16(glyf_clean + 10, 3);
    glyf_clean[14] = 0x01;
    glyf_clean[15] = 0x01;
    glyf_clean[16] = 0x01;
    glyf_clean[17] = 0x01;
    put_be16(glyf_clean + 18, 100);
    put_be16(glyf_clean + 20, 500);
    put_be16(glyf_clean + 24, (uint16_t)-500);
    put_be16(glyf_clean + 30, 700);

    uint8_t head[54] = {0};
    put_be32(head + 0, 0x00010000);
    put_be32(head + 4, 0x00010000);
    put_be32(head + 12, 0x5F0F3CF5);
    put_be16(head + 18, 1000);
    put_be16(head + 40, 600);
    put_be16(head + 42, 700);
    put_be16(head + 46, 8);

    uint8_t hhea[36] = {0};
    put_be32(hhea + 0, 0x00010000);
    put_be16(hhea + 4, 800);
    put_be16(hhea + 6, (uint16_t)-200);
    put_be16(hhea + 10, 700);
    put_be16(hhea + 34, 2);

    uint8_t hmtx[8] = {0};
    put_be16(hmtx + 0, 500);
    put_be16(hmtx + 4, 700);
    put_be16(hmtx + 6, 100);

    uint8_t loca[6] = {0};
    put_be16(loca + 4, 18);

    uint8_t maxp[32] = {0};
    put_be32(maxp + 0, 0x00010000);
    put_be16(maxp + 4, 2);
    put_be16(maxp + 6, 4);
    put_be16(maxp + 8, 1);

    /* name: 2 records for axisNameID 256 & 257 */
    uint8_t name_tbl[40] = {0};
    put_be16(name_tbl + 0, 0);
    put_be16(name_tbl + 2, 2);
    put_be16(name_tbl + 4, 30);
    put_be16(name_tbl + 6, 3);
    put_be16(name_tbl + 8, 1);
    put_be16(name_tbl + 10, 0x0409);
    put_be16(name_tbl + 12, 256);
    put_be16(name_tbl + 14, 4);
    put_be16(name_tbl + 16, 0);
    put_be16(name_tbl + 18, 3);
    put_be16(name_tbl + 20, 1);
    put_be16(name_tbl + 22, 0x0409);
    put_be16(name_tbl + 24, 257);
    put_be16(name_tbl + 26, 4);
    put_be16(name_tbl + 28, 4);
    name_tbl[31] = 'O';
    name_tbl[33] = 'p';
    name_tbl[35] = 'G';
    name_tbl[37] = 'r';

    /* fvar: 2 axes ('opsz' [12..72 def 20], 'GRAD' [-1..1 def 0]) */
    uint8_t fvar[56] = {0};
    put_be32(fvar + 0, 0x00010000);
    put_be16(fvar + 4, 16);
    put_be16(fvar + 6, 2);
    put_be16(fvar + 8, 2);
    put_be16(fvar + 10, 20);
    put_be16(fvar + 12, 0);
    put_be16(fvar + 14, 12);
    /* axis 0: opsz */
    memcpy(fvar + 16, "opsz", 4);
    put_be32(fvar + 20, 12u << 16);
    put_be32(fvar + 24, 20u << 16);
    put_be32(fvar + 28, 72u << 16);
    put_be16(fvar + 34, 256);
    /* axis 1: GRAD */
    memcpy(fvar + 36, "GRAD", 4);
    put_be32(fvar + 40, (uint32_t)(-1 * 65536));
    put_be32(fvar + 44, 0);
    put_be32(fvar + 48, 1u << 16);
    put_be16(fvar + 54, 257);

    /* gvar: minimal empty variation data for 2 glyphs */
    uint8_t gvar[28] = {0};
    put_be16(gvar + 0, 1);  /* major */
    put_be16(gvar + 2, 0);  /* minor */
    put_be16(gvar + 4, 2);  /* axisCount */
    put_be16(gvar + 6, 0);  /* sharedTupleCount */
    put_be32(gvar + 8, 20); /* sharedTuplesOffset */
    put_be16(gvar + 12, 2); /* glyphCount */
    put_be16(gvar + 14, 0); /* short offsets */
    put_be32(gvar + 16, 26);

    struct {
        const char *tag;
        const uint8_t *data;
        uint32_t len;
    } tables[10] = {
        {"cmap", cmap4, sizeof(cmap4)},
        {"fvar", fvar, sizeof(fvar)},
        {"glyf", glyf_clean, sizeof(glyf_clean)},
        {"gvar", gvar, sizeof(gvar)},
        {"head", head, sizeof(head)},
        {"hhea", hhea, sizeof(hhea)},
        {"hmtx", hmtx, sizeof(hmtx)},
        {"loca", loca, sizeof(loca)},
        {"maxp", maxp, sizeof(maxp)},
        {"name", name_tbl, sizeof(name_tbl)},
    };

    put_be32(buf + 0, 0x00010000);
    put_be16(buf + 4, 10);
    put_be16(buf + 6, 128);
    put_be16(buf + 8, 3);
    put_be16(buf + 10, 32);

    size_t off = 12 + 10 * 16;
    for (int i = 0; i < 10; i++) {
        size_t dir = 12 + (size_t)i * 16;
        memcpy(buf + dir, tables[i].tag, 4);
        put_be32(buf + dir + 4, 0);
        put_be32(buf + dir + 8, (uint32_t)off);
        put_be32(buf + dir + 12, tables[i].len);
        CHECK(off + tables[i].len <= cap);
        memcpy(buf + off, tables[i].data, tables[i].len);
        off += (tables[i].len + 3u) & ~3u;
    }
    return off;
}

static FT_Error wrap_get_bbox(FT_Outline *outline, FT_BBox *abbox) {
    return FT_Outline_Get_BBox(outline, abbox);
}

static void wrap_get_cbox(const FT_Outline *outline, FT_BBox *acbox) {
    FT_Outline_Get_CBox(outline, acbox);
}

static FT_Error wrap_get_bitmap(FT_Library library, FT_Outline *outline,
                                const FT_Bitmap *abitmap) {
    return FT_Outline_Get_Bitmap(library, outline, abitmap);
}

static FT_Error wrap_own_bitmap(FT_GlyphSlot slot) {
    return FT_GlyphSlot_Own_Bitmap(slot);
}

static void test_config_and_dilation(void) {
    setenv("MACSMOOTH_ENABLE", "1", 1);
    setenv("MACSMOOTH_LEVEL", "strong", 1);
    setenv("MACSMOOTH_DARK_LEVEL", "subtle", 1);
    setenv("MACSMOOTH_STRENGTH", "nan", 1);
    setenv("MACSMOOTH_SCALE", "inf", 1);
    setenv("MACSMOOTH_GRADE", "5.0", 1);
    setenv("MACSMOOTH_EXCLUDE", "CustomFontA, CustomFontB", 1);

    const macsmooth_config_t *cfg = macsmooth_config_get();
    CHECK(cfg != NULL);
    CHECK(cfg->enabled);
    CHECK(cfg->yaxs_enable);
    CHECK(cfg->level == 3);
    CHECK(cfg->dark_level == 4);
    CHECK(fabs(cfg->strength - 1.0) < 1e-9);
    CHECK(fabs(cfg->scale_mult - 1.0) < 1e-9);
    CHECK(fabs(cfg->grade - 1.0) < 1e-9);
    CHECK(macsmooth_family_is_excluded(cfg, "My CustomFontA Bold"));
    CHECK(macsmooth_family_is_excluded(cfg, "Symbols Nerd Font Mono"));
    CHECK(!macsmooth_family_is_excluded(cfg, "Inter"));

    macsmooth_dilation_t d_nan = macsmooth_compute_dilation_level(NAN, 2, cfg);
    CHECK(d_nan.x_strength == 0 && d_nan.y_strength == 0);
    macsmooth_dilation_t d_zero = macsmooth_compute_dilation_level(0.0, 2, cfg);
    CHECK(d_zero.x_strength == 0 && d_zero.y_strength == 0);
    macsmooth_dilation_t d_lv0 = macsmooth_compute_dilation_level(26.0, 0, cfg);
    CHECK(d_lv0.x_strength == 0 && d_lv0.y_strength == 0);

    macsmooth_dilation_t d2 = macsmooth_compute_dilation_level(26.0, 2, cfg);
    CHECK(fabs(d2.dx_px - 0.3) < 1e-6);
    CHECK(fabs(d2.dy_px - 0.3) < 1e-6);
    CHECK(d2.x_strength > 0 && d2.y_strength > 0);

    macsmooth_dilation_t d_small = macsmooth_compute_dilation_level(12.0, 2, cfg);
    CHECK(d_small.dx_px > 0.0 && d_small.dx_px < 0.3);
    printf("PASS config_and_dilation\n");
}

static double contour_signed_area_poly(const FT_Vector *pts, size_t start, size_t end) {
    double a = 0.0;
    size_t n = end - start + 1;
    for (size_t i = 0; i < n; i++) {
        FT_Vector p = pts[start + i];
        FT_Vector q = pts[start + (i + 1) % n];
        a += (double)p.x * (double)q.y - (double)q.x * (double)p.y;
    }
    return 0.5 * a;
}

static bool segs_intersect_proper(FT_Vector a, FT_Vector b, FT_Vector c, FT_Vector d) {
    double d1x = (double)(b.x - a.x), d1y = (double)(b.y - a.y);
    double d2x = (double)(d.x - c.x), d2y = (double)(d.y - c.y);
    double denom = d1x * d2y - d1y * d2x;
    if (fabs(denom) < 1e-6) return false;
    double dx = (double)(c.x - a.x), dy = (double)(c.y - a.y);
    double t = (dx * d2y - dy * d2x) / denom;
    double u = (dx * d1y - dy * d1x) / denom;
    return (t > 1e-6 && t < 1.0 - 1e-6 && u > 1e-6 && u < 1.0 - 1e-6);
}

static void check_outline_polygon_clean(const FT_Outline *ol) {
    for (int c = 0; c < ol->n_contours; c++) {
        size_t s = (c == 0) ? 0 : (size_t)ol->contours[c - 1] + 1;
        size_t e = (size_t)ol->contours[c];
        size_t n = e - s + 1;
        for (size_t i = 0; i < n; i++) {
            FT_Vector a = ol->points[s + i];
            FT_Vector b = ol->points[s + (i + 1) % n];
            for (size_t j = i + 2; j < n; j++) {
                if (i == 0 && j == n - 1) continue;
                FT_Vector c1 = ol->points[s + j];
                FT_Vector d1 = ol->points[s + (j + 1) % n];
                CHECK(!segs_intersect_proper(a, b, c1, d1));
            }
        }
    }
}

static void test_counter_and_concave_dilation(const macsmooth_outline_syms_t *osyms) {
    /* 1. CW outer [0,640]x[0,640] + CCW inner counter [192,448]x[192,448] */
    FT_Vector pts[8] = {
        {0, 0},     {0, 640},   {640, 640}, {640, 0},
        {192, 192}, {448, 192}, {448, 448}, {192, 448},
    };
    unsigned char tags[8];
    memset(tags, FT_CURVE_TAG_ON, sizeof(tags));
    macsmooth_ft_contour_t contours[2] = {3, 7};
    FT_Outline ol = {
        .n_contours = 2,
        .n_points = 8,
        .points = pts,
        .tags = tags,
        .contours = contours,
        .flags = 0,
    };
    CHECK(FT_Outline_Check(&ol) == 0);

    macsmooth_outline_buf_t buf;
    memset(&buf, 0, sizeof(buf));
    /* dx = dy = 0.25 px (16 units in 26.6), center_x = true (x_bias=0, y_bias=16) */
    CHECK(macsmooth_outline_dilate_cg(&ol, &buf, 0.25, 0.25, true, osyms));
    CHECK(FT_Outline_Check(&ol) == 0);
    CHECK(ol.n_contours == 2);
    check_outline_polygon_clean(&ol);

    /* Check outer expanded [-16, 656] x [0, 672] and inner shrunk symmetrically [208, 432] x [224, 448] */
    FT_Pos o_xmin = ol.points[0].x, o_xmax = ol.points[0].x;
    FT_Pos o_ymin = ol.points[0].y, o_ymax = ol.points[0].y;
    for (int i = 0; i <= ol.contours[0]; i++) {
        if (ol.points[i].x < o_xmin) o_xmin = ol.points[i].x;
        if (ol.points[i].x > o_xmax) o_xmax = ol.points[i].x;
        if (ol.points[i].y < o_ymin) o_ymin = ol.points[i].y;
        if (ol.points[i].y > o_ymax) o_ymax = ol.points[i].y;
    }
    CHECK(o_xmin == -16 && o_xmax == 656 && o_ymin == 0 && o_ymax == 672);

    int hstart = ol.contours[0] + 1;
    FT_Pos h_xmin = ol.points[hstart].x, h_xmax = ol.points[hstart].x;
    FT_Pos h_ymin = ol.points[hstart].y, h_ymax = ol.points[hstart].y;
    for (int i = hstart; i <= ol.contours[1]; i++) {
        if (ol.points[i].x < h_xmin) h_xmin = ol.points[i].x;
        if (ol.points[i].x > h_xmax) h_xmax = ol.points[i].x;
        if (ol.points[i].y < h_ymin) h_ymin = ol.points[i].y;
        if (ol.points[i].y > h_ymax) h_ymax = ol.points[i].y;
    }
    CHECK(h_xmin == 208 && h_xmax == 432 && h_ymin == 224 && h_ymax == 448);
    CHECK(contour_signed_area_poly(ol.points, (size_t)hstart, (size_t)ol.contours[1]) > 0.0);

    /* 2. Concave 'L' contour: verify zero self-intersection and symmetric thickening */
    FT_Vector l_pts[6] = {
        {0, 0}, {0, 640}, {192, 640}, {192, 192}, {512, 192}, {512, 0},
    };
    macsmooth_ft_contour_t l_cont[1] = {5};
    FT_Outline ol_l = {
        .n_contours = 1,
        .n_points = 6,
        .points = l_pts,
        .tags = tags,
        .contours = l_cont,
        .flags = 0,
    };
    CHECK(macsmooth_outline_dilate_cg(&ol_l, &buf, 0.25, 0.25, true, osyms));
    CHECK(FT_Outline_Check(&ol_l) == 0);
    check_outline_polygon_clean(&ol_l);
    FT_BBox l_box;
    CHECK(FT_Outline_Get_BBox(&ol_l, &l_box) == 0);
    CHECK(l_box.xMin == -16 && l_box.xMax == 528 && l_box.yMin == 0 && l_box.yMax == 672);

    /* 3. Quadratic circular 'O' with counter hole */
    FT_Vector o_pts[16] = {
        /* Outer CW circle radius 320 centered at (320, 320) */
        {320, 640}, {640, 640}, {640, 320}, {640, 0},
        {320, 0},   {0, 0},     {0, 320},   {0, 640},
        /* Inner CCW circle radius 160 centered at (320, 320) */
        {320, 160}, {480, 160}, {480, 320}, {480, 480},
        {320, 480}, {160, 480}, {160, 320}, {160, 160},
    };
    unsigned char o_tags[16] = {
        FT_CURVE_TAG_ON, FT_CURVE_TAG_CONIC, FT_CURVE_TAG_ON, FT_CURVE_TAG_CONIC,
        FT_CURVE_TAG_ON, FT_CURVE_TAG_CONIC, FT_CURVE_TAG_ON, FT_CURVE_TAG_CONIC,
        FT_CURVE_TAG_ON, FT_CURVE_TAG_CONIC, FT_CURVE_TAG_ON, FT_CURVE_TAG_CONIC,
        FT_CURVE_TAG_ON, FT_CURVE_TAG_CONIC, FT_CURVE_TAG_ON, FT_CURVE_TAG_CONIC,
    };
    macsmooth_ft_contour_t o_cont[2] = {7, 15};
    FT_Outline ol_o = {
        .n_contours = 2,
        .n_points = 16,
        .points = o_pts,
        .tags = o_tags,
        .contours = o_cont,
        .flags = 0,
    };
    CHECK(macsmooth_outline_dilate_cg(&ol_o, &buf, 0.25, 0.25, true, osyms));
    CHECK(FT_Outline_Check(&ol_o) == 0);
    CHECK(ol_o.n_contours == 2);
    int oh_start = ol_o.contours[0] + 1;
    FT_Pos oh_xmin = ol_o.points[oh_start].x, oh_xmax = ol_o.points[oh_start].x;
    for (int i = oh_start; i <= ol_o.contours[1]; i++) {
        if (ol_o.points[i].x < oh_xmin) oh_xmin = ol_o.points[i].x;
        if (ol_o.points[i].x > oh_xmax) oh_xmax = ol_o.points[i].x;
    }
    CHECK(oh_xmin >= 174 && oh_xmax <= 466);

    free(buf.points);
    free(buf.tags);
    free(buf.contours);
    printf("PASS counter_and_concave_dilation\n");
}

static void test_synthetic_outline_and_fir(const uint8_t *ttf, size_t ttf_len) {
    FT_Library lib = NULL;
    CHECK(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    CHECK(FT_New_Memory_Face(lib, ttf, (FT_Long)ttf_len, 0, &face) == 0);
    CHECK(FT_Set_Pixel_Sizes(face, 0, 26) == 0);
    CHECK(FT_Load_Char(face, 'A', FT_LOAD_NO_HINTING) == 0);
    CHECK(face->glyph->format == FT_GLYPH_FORMAT_OUTLINE);

    /* Synthetic square + cubic curve in 26.6 px space */
    FT_Vector pts[10] = {
        {2 * 64, 2 * 64},     {12 * 64, 2 * 64},    {12 * 64, 12 * 64},   {2 * 64, 12 * 64},
        {14 * 64, 2 * 64},    {22 * 64, 2 * 64},    {22 * 64, 12 * 64},   {18 * 64, 16 * 64},
        {14 * 64, 12 * 64},   {14 * 64, 8 * 64},
    };
    unsigned char tags[10] = {
        FT_CURVE_TAG_ON,    FT_CURVE_TAG_ON,    FT_CURVE_TAG_ON,    FT_CURVE_TAG_ON,
        FT_CURVE_TAG_ON,    FT_CURVE_TAG_ON,    FT_CURVE_TAG_CUBIC, FT_CURVE_TAG_CUBIC,
        FT_CURVE_TAG_ON,    FT_CURVE_TAG_ON,
    };
    macsmooth_ft_contour_t contours[2] = {3, 9};

    FT_Outline ol = {
        .n_contours = 2,
        .n_points = 10,
        .points = pts,
        .tags = tags,
        .contours = contours,
        .flags = 0,
    };
    CHECK(FT_Outline_Check(&ol) == 0);

    FT_BBox bbox_before;
    CHECK(FT_Outline_Get_BBox(&ol, &bbox_before) == 0);

    macsmooth_outline_syms_t osyms = {
        .FT_Outline_Decompose = FT_Outline_Decompose,
        .FT_Outline_Get_BBox = wrap_get_bbox,
        .FT_Outline_Get_CBox = wrap_get_cbox,
    };
    macsmooth_outline_buf_t buf;
    memset(&buf, 0, sizeof(buf));
    CHECK(macsmooth_outline_dilate_cg(&ol, &buf, 0.3, 0.3, true, &osyms));
    CHECK(FT_Outline_Check(&ol) == 0);

    FT_BBox bbox_after;
    CHECK(FT_Outline_Get_BBox(&ol, &bbox_after) == 0);
    CHECK(bbox_after.xMin <= bbox_before.xMin - 18);
    CHECK(bbox_after.xMax >= bbox_before.xMax + 18);
    CHECK(bbox_after.yMin >= bbox_before.yMin - 2);
    CHECK(bbox_after.yMax >= bbox_before.yMax + 36);

    /* Render real face->glyph using the macOS _mKernel FIR */
    macsmooth_fir_syms_t fsyms = {
        .FT_Outline_Get_BBox = wrap_get_bbox,
        .FT_Outline_Get_CBox = wrap_get_cbox,
        .FT_Outline_Get_Bitmap = wrap_get_bitmap,
        .FT_GlyphSlot_Own_Bitmap = wrap_own_bitmap,
    };
    CHECK(macsmooth_render_fir(face->glyph, FT_RENDER_MODE_NORMAL, true, &fsyms) == 0);
    CHECK(face->glyph->format == FT_GLYPH_FORMAT_BITMAP);
    CHECK(face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY);
    CHECK(face->glyph->bitmap.num_grays == 256);
    CHECK(face->glyph->bitmap.width > 0 && face->glyph->bitmap.rows > 0);

    /* Extreme coordinate rejection (overflow defense) */
    FT_Vector huge_pts[3] = {
        {0, 0},
        {(FT_Pos)2000000L * 64L, 0},
        {0, (FT_Pos)2000000L * 64L},
    };
    unsigned char huge_tags[3] = {FT_CURVE_TAG_ON, FT_CURVE_TAG_ON, FT_CURVE_TAG_ON};
    macsmooth_ft_contour_t huge_contours[1] = {2};
    CHECK(FT_Load_Char(face, 'A', FT_LOAD_NO_HINTING) == 0);
    FT_Outline saved = face->glyph->outline;
    face->glyph->outline.n_contours = 1;
    face->glyph->outline.n_points = 3;
    face->glyph->outline.points = huge_pts;
    face->glyph->outline.tags = huge_tags;
    face->glyph->outline.contours = huge_contours;
    face->glyph->outline.flags &= ~FT_OUTLINE_OWNER;
    CHECK(macsmooth_render_fir(face->glyph, FT_RENDER_MODE_NORMAL, true, &fsyms) != 0);
    face->glyph->outline = saved;

    free(buf.points);
    free(buf.tags);
    free(buf.contours);
    test_counter_and_concave_dilation(&osyms);
    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    printf("PASS synthetic_outline_and_fir\n");
}

typedef struct {
    const uint8_t *ttf;
    size_t len;
} mem_font_t;

static void *fork_stress_thread(void *arg) {
    const mem_font_t *mf = (const mem_font_t *)arg;
    FT_Library lib = NULL;
    if (FT_Init_FreeType(&lib) != 0) return NULL;
    FT_Face face = NULL;
    if (FT_New_Memory_Face(lib, mf->ttf, (FT_Long)mf->len, 0, &face) == 0) {
        FT_Set_Pixel_Sizes(face, 0, 24);
        for (int i = 0; i < 40; i++) {
            FT_Load_Char(face, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER);
        }
        FT_Done_Face(face);
    }
    FT_Done_FreeType(lib);
    return NULL;
}

static int preload_worker(void) {
    uint8_t ttf[512];
    size_t ttf_len = build_tiny_ttf(ttf, sizeof(ttf));

    FT_Library lib = NULL;
    CHECK(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    CHECK(FT_New_Memory_Face(lib, ttf, (FT_Long)ttf_len, 0, &face) == 0);
    CHECK(FT_Set_Pixel_Sizes(face, 0, 26) == 0);
    CHECK(FT_Set_Charmap(face, face->charmap) == 0);

    /* 1. Regression for C1: FT_Reference_Face + FT_Done_Face must NOT UAF outline_buf */
    FT_UInt gid = FT_Get_Char_Index(face, 'A');
    CHECK(gid == 1);
    CHECK(FT_Reference_Face(face) == 0);
    CHECK(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING) == 0);
    CHECK(face->glyph->format == FT_GLYPH_FORMAT_OUTLINE);
    CHECK(FT_Done_Face(face) == 0); /* drops refcount 2 -> 1 */
    CHECK(FT_Outline_Check(&face->glyph->outline) == 0);
    CHECK(FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0);
    CHECK(face->glyph->bitmap.width > 0 && face->glyph->bitmap.rows > 0);
    CHECK(FT_Done_Face(face) == 0); /* final drop 1 -> 0 */

    /* 2. Regression for H2: FT_Done_FreeType without explicit FT_Done_Face */
    FT_Face f2 = NULL;
    CHECK(FT_New_Memory_Face(lib, ttf, (FT_Long)ttf_len, 0, &f2) == 0);
    CHECK(FT_Set_Pixel_Sizes(f2, 0, 26) == 0);
    CHECK(FT_Load_Glyph(f2, gid, FT_LOAD_NO_HINTING) == 0);
    FT_Done_FreeType(lib);

    /* 3. Regression for M3: charmap == NULL */
    CHECK(FT_Init_FreeType(&lib) == 0);
    FT_Face f3 = NULL;
    CHECK(FT_New_Memory_Face(lib, ttf, (FT_Long)ttf_len, 0, &f3) == 0);
    CHECK(FT_Set_Pixel_Sizes(f3, 0, 26) == 0);
    f3->charmap = NULL;
    CHECK(FT_Load_Char(f3, gid, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    CHECK(f3->glyph->bitmap.width > 0 && f3->glyph->bitmap.rows > 0);
    FT_Done_Face(f3);
    FT_Done_FreeType(lib);

    /* 4. Regression for H3: multithreaded fork() must never deadlock */
    mem_font_t mf = {ttf, ttf_len};
    pthread_t th[4];
    for (int i = 0; i < 4; i++) {
        CHECK(pthread_create(&th[i], NULL, fork_stress_thread, &mf) == 0);
    }
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        _exit(0);
    }
    int st = 0;
    CHECK(waitpid(child, &st, 0) == child);
    CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0);
    for (int i = 0; i < 4; i++) {
        pthread_join(th[i], NULL);
    }

    /* 5. Standalone variable TTF opsz mapping across 72/96/144 dpi and pixel-size skip */
    uint8_t vttf[1024];
    size_t vttf_len = build_var_ttf(vttf, sizeof(vttf));
    FT_Library vlib = NULL;
    CHECK(FT_Init_FreeType(&vlib) == 0);
    FT_Face vf = NULL;
    CHECK(FT_New_Memory_Face(vlib, vttf, (FT_Long)vttf_len, 0, &vf) == 0);
    CHECK(FT_HAS_MULTIPLE_MASTERS(vf));
    FT_Fixed vcoords[2] = {0};
    CHECK(FT_Set_Char_Size(vf, 0, 48 * 64, 72, 72) == 0);
    CHECK(FT_Get_Var_Design_Coordinates(vf, 2, vcoords) == 0);
    CHECK(fabs((double)vcoords[0] / 65536.0 - 36.0) < 0.01);
    CHECK(FT_Set_Char_Size(vf, 0, 48 * 64, 96, 96) == 0);
    CHECK(FT_Get_Var_Design_Coordinates(vf, 2, vcoords) == 0);
    CHECK(fabs((double)vcoords[0] / 65536.0 - 48.0) < 0.01);
    CHECK(FT_Set_Char_Size(vf, 0, 48 * 64, 144, 144) == 0);
    CHECK(FT_Get_Var_Design_Coordinates(vf, 2, vcoords) == 0);
    CHECK(fabs((double)vcoords[0] / 65536.0 - 48.0) < 0.01);

    FT_Face vf_px = NULL;
    CHECK(FT_New_Memory_Face(vlib, vttf, (FT_Long)vttf_len, 0, &vf_px) == 0);
    CHECK(FT_Set_Pixel_Sizes(vf_px, 0, 48) == 0);
    CHECK(FT_Get_Var_Design_Coordinates(vf_px, 2, vcoords) == 0);
    CHECK(fabs((double)vcoords[0] / 65536.0 - 20.0) < 0.01);

    vcoords[0] = 30 << 16;
    vcoords[1] = 0;
    CHECK(FT_Set_Var_Design_Coordinates(vf_px, 2, vcoords) == 0);
    CHECK(FT_Set_Char_Size(vf_px, 0, 48 * 64, 72, 72) == 0);
    CHECK(FT_Get_Var_Design_Coordinates(vf_px, 2, vcoords) == 0);
    CHECK(fabs((double)vcoords[0] / 65536.0 - 30.0) < 0.01);
    CHECK(FT_Set_Var_Design_Coordinates(vf_px, 0, NULL) == 0);
    CHECK(FT_Set_Char_Size(vf_px, 0, 48 * 64, 72, 72) == 0);
    CHECK(FT_Get_Var_Design_Coordinates(vf_px, 2, vcoords) == 0);
    CHECK(fabs((double)vcoords[0] / 65536.0 - 36.0) < 0.01);
    FT_Done_Face(vf_px);
    FT_Done_Face(vf);
    FT_Done_FreeType(vlib);

    return 0;
}

static void test_preload_regressions(const char *self, const char *lib_path) {
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        setenv("LD_PRELOAD", lib_path, 1);
        setenv("MACSMOOTH_ENABLE", "1", 1);
        setenv("MACSMOOTH_THEME_SYNC", "1", 1);
        setenv("FREETYPE_PROPERTIES", "cff:no-stem-darkening=1", 1);
        execl(self, self, "--preload-worker", (char *)NULL);
        _exit(127);
    }
    int st = 0;
    CHECK(waitpid(pid, &st, 0) == pid);
    CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0);
    printf("PASS preload_regressions (synthetic in-memory TTF)\n");
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--preload-worker") == 0) {
        return preload_worker();
    }
    uint8_t ttf[512];
    size_t ttf_len = build_tiny_ttf(ttf, sizeof(ttf));

    test_config_and_dilation();
    test_synthetic_outline_and_fir(ttf, ttf_len);

    {
        const macsmooth_yaxs_pt_t pts[4] = {
            { 400 << 16, 400 << 16 },
            { 508 << 16, 436 << 16 },
            { 590 << 16, 420 << 16 },
            { 700 << 16, 430 << 16 },
        };
        const FT_Fixed ymin = 400 << 16;
        const FT_Fixed ymax = 1000 << 16;
        CHECK(macsmooth_yaxs_eval_table(NULL, 0, 500 << 16, ymin, ymax) == ymin);
        CHECK(macsmooth_yaxs_eval_table(pts, 4, 200 << 16, ymin, ymax) == (400 << 16));
        CHECK(macsmooth_yaxs_eval_table(pts, 4, 400 << 16, ymin, ymax) == (400 << 16));
        CHECK(macsmooth_yaxs_eval_table(pts, 4, 454 << 16, ymin, ymax) == (418 << 16));
        CHECK(macsmooth_yaxs_eval_table(pts, 4, 508 << 16, ymin, ymax) == (436 << 16));
        CHECK(macsmooth_yaxs_eval_table(pts, 4, 549 << 16, ymin, ymax) == (428 << 16));
        CHECK(macsmooth_yaxs_eval_table(pts, 4, 900 << 16, ymin, ymax) == (430 << 16));
        const macsmooth_yaxs_pt_t clamped[1] = { { 400 << 16, 1200 << 16 } };
        CHECK(macsmooth_yaxs_eval_table(clamped, 1, 400 << 16, ymin, ymax) == ymax);
        printf("PASS yaxs_eval_table\n");
    }

    const char *lib_path = getenv("MACSMOOTH_LIB");
    if (lib_path && *lib_path) {
        test_preload_regressions(argv[0], lib_path);
    }
    return 0;
}
