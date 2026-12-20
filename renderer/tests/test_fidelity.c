/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <errno.h>
#include <math.h>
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

typedef struct {
    uint32_t codepoint;
    int64_t hori_advance;
    int64_t advance_x;
    int64_t linear_hori_adv;
    int64_t xMin;
    int64_t yMin;
    int64_t xMax;
    int64_t yMax;
    int32_t n_points;
    int32_t n_contours;
    uint64_t coord_hash;
} outline_rec_t;

typedef struct {
    uint32_t codepoint;
    int64_t hori_advance;
    int64_t advance_x;
    int64_t linear_hori_adv;
    uint32_t width;
    uint32_t rows;
    int32_t pitch;
    int32_t left;
    int32_t top;
    uint8_t pixel_mode;
    uint16_t num_grays;
    uint64_t ink_sum;
    uint64_t fnv_hash;
} bitmap_rec_t;

static uint64_t hash_bytes(const void *data, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0; i < len; i++) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static uint64_t hash_bitmap(const FT_Bitmap *bm, uint64_t *ink_out) {
    uint64_t h = 14695981039346656037ULL;
    uint64_t ink = 0;
    int abs_pitch = bm->pitch < 0 ? -bm->pitch : bm->pitch;
    if (bm->buffer && bm->rows > 0 && abs_pitch > 0) {
        for (unsigned int y = 0; y < bm->rows; y++) {
            const unsigned char *row = bm->buffer + (size_t)y * (size_t)abs_pitch;
            for (int x = 0; x < abs_pitch; x++) {
                h ^= row[x];
                h *= 1099511628211ULL;
                ink += row[x];
            }
        }
    }
    *ink_out = ink;
    return h;
}

static int dump_outlines(const char *font_path) {
    static const FT_ULong k_sharp[] = {'M', 'N', 'V', 'W', 'A', 'Z', '<', '>', '7'};
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    assert(FT_New_Face(lib, font_path, 0, &face) == 0);
    assert(FT_Set_Pixel_Sizes(face, 0, 26) == 0);

    for (size_t i = 0; i < sizeof(k_sharp) / sizeof(k_sharp[0]); i++) {
        FT_UInt gid = FT_Get_Char_Index(face, k_sharp[i]);
        assert(gid != 0);
        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING) == 0);
        FT_GlyphSlot slot = face->glyph;
        assert(slot->format == FT_GLYPH_FORMAT_OUTLINE);
        assert(FT_Outline_Check(&slot->outline) == 0);

        FT_BBox bbox;
        assert(FT_Outline_Get_BBox(&slot->outline, &bbox) == 0);

        uint64_t h = 14695981039346656037ULL;
        h ^= hash_bytes(slot->outline.points, (size_t)slot->outline.n_points * sizeof(FT_Vector));
        h ^= hash_bytes(slot->outline.tags, (size_t)slot->outline.n_points);

        outline_rec_t rec = {
            .codepoint = (uint32_t)k_sharp[i],
            .hori_advance = (int64_t)slot->metrics.horiAdvance,
            .advance_x = (int64_t)slot->advance.x,
            .linear_hori_adv = (int64_t)slot->linearHoriAdvance,
            .xMin = (int64_t)bbox.xMin,
            .yMin = (int64_t)bbox.yMin,
            .xMax = (int64_t)bbox.xMax,
            .yMax = (int64_t)bbox.yMax,
            .n_points = slot->outline.n_points,
            .n_contours = slot->outline.n_contours,
            .coord_hash = h,
        };
        fwrite(&rec, sizeof(rec), 1, stdout);
    }

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

static int dump_bitmaps(const char *font_path) {
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    assert(FT_New_Face(lib, font_path, 0, &face) == 0);
    assert(FT_Set_Pixel_Sizes(face, 0, 26) == 0);

    for (FT_ULong cp = 0x20; cp <= 0x7E; cp++) {
        FT_UInt gid = FT_Get_Char_Index(face, cp);
        if (gid == 0) continue;
        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        FT_GlyphSlot slot = face->glyph;
        uint64_t ink = 0;
        uint64_t h = hash_bitmap(&slot->bitmap, &ink);
        bitmap_rec_t rec = {
            .codepoint = (uint32_t)cp,
            .hori_advance = (int64_t)slot->metrics.horiAdvance,
            .advance_x = (int64_t)slot->advance.x,
            .linear_hori_adv = (int64_t)slot->linearHoriAdvance,
            .width = slot->bitmap.width,
            .rows = slot->bitmap.rows,
            .pitch = slot->bitmap.pitch,
            .left = slot->bitmap_left,
            .top = slot->bitmap_top,
            .pixel_mode = slot->bitmap.pixel_mode,
            .num_grays = slot->bitmap.num_grays,
            .ink_sum = ink,
            .fnv_hash = h,
        };
        fwrite(&rec, sizeof(rec), 1, stdout);
    }

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

static int check_fir_split_worker(const char *font_path) {
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    assert(FT_New_Face(lib, font_path, 0, &face) == 0);
    assert(FT_Set_Pixel_Sizes(face, 0, 26) == 0);

    static const FT_ULong cps[] = {'A', 'H', 'e', 'g', 'm', 'W', '0', '8'};
    for (size_t i = 0; i < sizeof(cps) / sizeof(cps[0]); i++) {
        FT_UInt gid = FT_Get_Char_Index(face, cps[i]);
        assert(gid != 0);

        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        uint64_t ink1 = 0;
        uint64_t h1 = hash_bitmap(&face->glyph->bitmap, &ink1);
        unsigned int w1 = face->glyph->bitmap.width;
        unsigned int r1 = face->glyph->bitmap.rows;
        int l1 = face->glyph->bitmap_left;
        int t1 = face->glyph->bitmap_top;

        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING) == 0);
        assert(face->glyph->format == FT_GLYPH_FORMAT_OUTLINE);
        assert(FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0);
        uint64_t ink2 = 0;
        uint64_t h2 = hash_bitmap(&face->glyph->bitmap, &ink2);
        assert(w1 == face->glyph->bitmap.width);
        assert(r1 == face->glyph->bitmap.rows);
        assert(l1 == face->glyph->bitmap_left);
        assert(t1 == face->glyph->bitmap_top);
        assert(ink1 == ink2 && h1 == h2);

        /* Verify MONO mode bypasses FIR cleanly. */
        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING) == 0);
        assert(FT_Render_Glyph(face->glyph, FT_RENDER_MODE_MONO) == 0);
        assert(face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_MONO);
    }

    /* Verify no stale dilated flag leaks onto a bypassed FT_LOAD_DEFAULT glyph. */
    FT_UInt gid_a = FT_Get_Char_Index(face, 'A');
    FT_UInt gid_b = FT_Get_Char_Index(face, 'B');
    assert(FT_Load_Glyph(face, gid_b, FT_LOAD_DEFAULT | FT_LOAD_RENDER) == 0);
    uint64_t ink_b_direct = 0;
    uint64_t h_b_direct = hash_bitmap(&face->glyph->bitmap, &ink_b_direct);

    assert(FT_Load_Glyph(face, gid_a, FT_LOAD_NO_HINTING) == 0); /* dilated, unrendered */
    assert(FT_Load_Glyph(face, gid_b, FT_LOAD_DEFAULT) == 0);    /* bypassed */
    assert(FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0);
    uint64_t ink_b_after = 0;
    uint64_t h_b_after = hash_bitmap(&face->glyph->bitmap, &ink_b_after);
    assert(ink_b_direct == ink_b_after && h_b_direct == h_b_after);

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

typedef struct {
    uint64_t ink_12_2x;
    uint64_t ink_24_id;
    uint64_t ink_rot45;
    uint64_t ink_rot90;
    uint64_t ink_shear;
    uint64_t hash_12_reset;
    uint64_t hash_12_plain;
    uint64_t hash_12_ignore;
} xform_report_t;

static uint64_t measure_run_ink(FT_Face face, uint64_t *hash_out) {
    static const char *k_txt = "HAMBURGER012345";
    uint64_t sum = 0;
    uint64_t comb = 14695981039346656037ULL;
    for (const char *p = k_txt; *p; p++) {
        assert(FT_Load_Char(face, (FT_ULong)*p, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        uint64_t ink = 0;
        uint64_t h = hash_bitmap(&face->glyph->bitmap, &ink);
        sum += ink;
        comb ^= h;
        comb *= 1099511628211ULL;
    }
    if (hash_out) *hash_out = comb;
    return sum;
}

static int check_transform_worker(const char *font_path) {
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    assert(FT_New_Face(lib, font_path, 0, &face) == 0);

    xform_report_t rep = {0};

    /* Baseline 12px plain */
    assert(FT_Set_Pixel_Sizes(face, 0, 12) == 0);
    FT_Set_Transform(face, NULL, NULL);
    measure_run_ink(face, &rep.hash_12_plain);

    /* 12px + 2.0x scale matrix */
    FT_Matrix m2x = {2 << 16, 0, 0, 2 << 16};
    FT_Set_Transform(face, &m2x, NULL);
    rep.ink_12_2x = measure_run_ink(face, NULL);

    /* FT_LOAD_IGNORE_TRANSFORM ignores active 2x matrix */
    uint64_t h_ign = 14695981039346656037ULL;
    const char *k_txt = "HAMBURGER012345";
    for (const char *p = k_txt; *p; p++) {
        assert(FT_Load_Char(face, (FT_ULong)*p,
                            FT_LOAD_NO_HINTING | FT_LOAD_RENDER | FT_LOAD_IGNORE_TRANSFORM) == 0);
        uint64_t ink = 0;
        uint64_t h = hash_bitmap(&face->glyph->bitmap, &ink);
        h_ign ^= h;
        h_ign *= 1099511628211ULL;
    }
    rep.hash_12_ignore = h_ign;

    /* Reset transform back to identity */
    FT_Set_Transform(face, NULL, NULL);
    measure_run_ink(face, &rep.hash_12_reset);

    /* 24px + identity */
    assert(FT_Set_Pixel_Sizes(face, 0, 24) == 0);
    rep.ink_24_id = measure_run_ink(face, NULL);

    /* 26px + 45 deg rotation */
    assert(FT_Set_Pixel_Sizes(face, 0, 26) == 0);
    double ang45 = 3.14159265358979323846 / 4.0;
    FT_Matrix m45 = {
        (FT_Fixed)llround(cos(ang45) * 65536.0),
        (FT_Fixed)llround(-sin(ang45) * 65536.0),
        (FT_Fixed)llround(sin(ang45) * 65536.0),
        (FT_Fixed)llround(cos(ang45) * 65536.0),
    };
    FT_Set_Transform(face, &m45, NULL);
    assert(FT_Load_Char(face, 'M', FT_LOAD_NO_HINTING) == 0);
    assert(FT_Outline_Check(&face->glyph->outline) == 0);
    rep.ink_rot45 = measure_run_ink(face, NULL);

    /* 26px + 90 deg rotation */
    FT_Matrix m90 = {0, -(1 << 16), 1 << 16, 0};
    FT_Set_Transform(face, &m90, NULL);
    assert(FT_Load_Char(face, 'M', FT_LOAD_NO_HINTING) == 0);
    assert(FT_Outline_Check(&face->glyph->outline) == 0);
    rep.ink_rot90 = measure_run_ink(face, NULL);

    /* 26px + italic shear */
    FT_Matrix mshear = {1 << 16, (FT_Fixed)llround(0.21 * 65536.0), 0, 1 << 16};
    FT_Set_Transform(face, &mshear, NULL);
    assert(FT_Load_Char(face, 'M', FT_LOAD_NO_HINTING) == 0);
    assert(FT_Outline_Check(&face->glyph->outline) == 0);
    rep.ink_shear = measure_run_ink(face, NULL);

    /* Singular zero matrix: must not crash or NaN */
    FT_Matrix mzero = {0, 0, 0, 0};
    FT_Set_Transform(face, &mzero, NULL);
    assert(FT_Load_Char(face, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);

    fwrite(&rep, sizeof(rep), 1, stdout);

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

typedef struct {
    int64_t hori_advance;
    int64_t vert_advance;
    int64_t adv_x;
    int64_t adv_y;
    int64_t lin_hori_adv;
    int64_t lin_vert_adv;
    uint64_t outline_hash;
    uint64_t bitmap_hash;
    uint64_t ink_sum;
} edge_snap_t;

typedef struct {
    edge_snap_t small_4px;
    edge_snap_t at_1024;
    edge_snap_t at_1025;
    edge_snap_t xform_600_2x;
    edge_snap_t xform_600_2x_ignore;
    edge_snap_t rot45_800;
    edge_snap_t subpx_0;
    edge_snap_t subpx_quarter;
    edge_snap_t reflect_26;
    edge_snap_t vert_yong;
    edge_snap_t vert_zhong;
} edge_report_t;

static edge_snap_t capture_glyph_snap(FT_Face face, FT_ULong cp, FT_Int32 extra_flags,
                                      bool render) {
    FT_UInt gid = FT_Get_Char_Index(face, cp);
    assert(gid != 0);
    assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING | extra_flags) == 0);
    FT_GlyphSlot slot = face->glyph;
    assert(slot->format == FT_GLYPH_FORMAT_OUTLINE);
    assert(FT_Outline_Check(&slot->outline) == 0);

    uint64_t oh = 14695981039346656037ULL;
    oh ^= hash_bytes(slot->outline.points, (size_t)slot->outline.n_points * sizeof(FT_Vector));
    oh ^= hash_bytes(slot->outline.tags, (size_t)slot->outline.n_points);

    edge_snap_t snap = {
        .hori_advance = (int64_t)slot->metrics.horiAdvance,
        .vert_advance = (int64_t)slot->metrics.vertAdvance,
        .adv_x = (int64_t)slot->advance.x,
        .adv_y = (int64_t)slot->advance.y,
        .lin_hori_adv = (int64_t)slot->linearHoriAdvance,
        .lin_vert_adv = (int64_t)slot->linearVertAdvance,
        .outline_hash = oh,
        .bitmap_hash = 0,
        .ink_sum = 0,
    };
    if (render) {
        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING | FT_LOAD_RENDER | extra_flags) == 0);
        snap.bitmap_hash = hash_bitmap(&face->glyph->bitmap, &snap.ink_sum);
    }
    return snap;
}

static int check_edge_cases_worker(const char *sfns_path, const char *hiragino_path) {
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    FT_Face sfns = NULL;
    assert(FT_New_Face(lib, sfns_path, 0, &sfns) == 0);
    edge_report_t rep = {0};

    /* 1. Small size (< 6 px): 4 px remains active (no lower cutoff) */
    assert(FT_Set_Pixel_Sizes(sfns, 0, 4) == 0);
    rep.small_4px = capture_glyph_snap(sfns, 'H', 0, true);

    /* 2. Upper cutoff: 1024 px dilates, 1025 px bypasses */
    assert(FT_Set_Pixel_Sizes(sfns, 0, 1024) == 0);
    rep.at_1024 = capture_glyph_snap(sfns, 'H', 0, false);

    assert(FT_Set_Pixel_Sizes(sfns, 0, 1025) == 0);
    rep.at_1025 = capture_glyph_snap(sfns, 'H', 0, true);

    /* Transformed L1 span cutoff: 600 px * 2x = 1200 > 1024 bypasses unless FT_LOAD_IGNORE_TRANSFORM */
    assert(FT_Set_Pixel_Sizes(sfns, 0, 600) == 0);
    FT_Matrix m2x = {2 << 16, 0, 0, 2 << 16};
    FT_Set_Transform(sfns, &m2x, NULL);
    rep.xform_600_2x = capture_glyph_snap(sfns, 'H', 0, true);
    rep.xform_600_2x_ignore = capture_glyph_snap(sfns, 'H', FT_LOAD_IGNORE_TRANSFORM, true);

    /* Rotated L1 span cutoff: 800 px * (cos45 + sin45) ~= 1131 > 1024 bypasses */
    assert(FT_Set_Pixel_Sizes(sfns, 0, 800) == 0);
    double ang45 = 3.14159265358979323846 / 4.0;
    FT_Matrix m45 = {
        (FT_Fixed)llround(cos(ang45) * 65536.0),
        (FT_Fixed)llround(-sin(ang45) * 65536.0),
        (FT_Fixed)llround(sin(ang45) * 65536.0),
        (FT_Fixed)llround(cos(ang45) * 65536.0),
    };
    FT_Set_Transform(sfns, &m45, NULL);
    rep.rot45_800 = capture_glyph_snap(sfns, 'H', 0, true);

    /* 3. Fractional subpixel delta preservation at 26 px */
    assert(FT_Set_Pixel_Sizes(sfns, 0, 26) == 0);
    FT_Set_Transform(sfns, NULL, NULL);
    rep.subpx_0 = capture_glyph_snap(sfns, 'H', 0, true);
    FT_Vector delta_q = {16, 0}; /* +0.25 px in 26.6 */
    FT_Set_Transform(sfns, NULL, &delta_q);
    rep.subpx_quarter = capture_glyph_snap(sfns, 'H', 0, true);

    /* 4. Reflection matrix {1, 0, 0, -1} at 26 px */
    FT_Matrix mref = {1 << 16, 0, 0, -(1 << 16)};
    FT_Set_Transform(sfns, &mref, NULL);
    rep.reflect_26 = capture_glyph_snap(sfns, 'R', 0, true);

    FT_Done_Face(sfns);

    /* 5. Vertical layout (FT_LOAD_VERTICAL_LAYOUT) on Hiragino Sans GB.ttc */
    FT_Face hir = NULL;
    assert(FT_New_Face(lib, hiragino_path, 0, &hir) == 0);
    assert(FT_HAS_VERTICAL(hir) != 0);
    assert(FT_Set_Pixel_Sizes(hir, 0, 26) == 0);
    rep.vert_yong = capture_glyph_snap(hir, 0x6C38, FT_LOAD_VERTICAL_LAYOUT, true); /* 永 */
    rep.vert_zhong = capture_glyph_snap(hir, 0x4E2D, FT_LOAD_VERTICAL_LAYOUT, true); /* 中 */
    FT_Done_Face(hir);

    FT_Done_FreeType(lib);
    fwrite(&rep, sizeof(rep), 1, stdout);
    return 0;
}

static size_t spawn_read2(const char *self, const char *mode, const char *arg1, const char *arg2,
                          const char *preload, const char *enable, const char *dilator,
                          const char *fir, void *out, size_t max_bytes) {
    int fds[2];
    assert(pipe(fds) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDOUT_FILENO);
        close(fds[1]);
        if (preload && *preload) setenv("LD_PRELOAD", preload, 1);
        else unsetenv("LD_PRELOAD");
        setenv("MACSMOOTH_ENABLE", enable, 1);
        setenv("MACSMOOTH_OPSZ", "0", 1);
        setenv("MACSMOOTH_DILATOR", dilator, 1);
        setenv("MACSMOOTH_FIR", fir, 1);
        setenv("FREETYPE_PROPERTIES", "cff:no-stem-darkening=1", 1);
        execl(self, self, mode, arg1, arg2, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    size_t total = 0;
    unsigned char *dst = (unsigned char *)out;
    while (total < max_bytes) {
        ssize_t n = read(fds[0], dst + total, max_bytes - total);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        total += (size_t)n;
    }
    close(fds[0]);
    int st = 0;
    assert(waitpid(pid, &st, 0) == pid);
    assert(WIFEXITED(st) && WEXITSTATUS(st) == 0);
    return total;
}

static size_t spawn_read(const char *self, const char *mode, const char *font_path,
                         const char *preload, const char *enable, const char *dilator,
                         const char *fir, void *out, size_t max_bytes) {
    int fds[2];
    assert(pipe(fds) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDOUT_FILENO);
        close(fds[1]);
        if (preload && *preload) setenv("LD_PRELOAD", preload, 1);
        else unsetenv("LD_PRELOAD");
        setenv("MACSMOOTH_ENABLE", enable, 1);
        setenv("MACSMOOTH_OPSZ", "0", 1);
        setenv("MACSMOOTH_DILATOR", dilator, 1);
        setenv("MACSMOOTH_FIR", fir, 1);
        setenv("FREETYPE_PROPERTIES", "cff:no-stem-darkening=1", 1);
        execl(self, self, mode, font_path, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    size_t total = 0;
    unsigned char *dst = (unsigned char *)out;
    while (total < max_bytes) {
        ssize_t n = read(fds[0], dst + total, max_bytes - total);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        total += (size_t)n;
    }
    close(fds[0]);
    int st = 0;
    assert(waitpid(pid, &st, 0) == pid);
    assert(WIFEXITED(st) && WEXITSTATUS(st) == 0);
    return total;
}

static void test_font_fidelity(const char *self, const char *lib_path, const char *font_path,
                               const char *label) {
    outline_rec_t out_off[16], out_cg[16], out_ft[16];
    size_t n1 = spawn_read(self, "--dump-outlines", font_path, lib_path, "0", "cg", "0",
                           out_off, sizeof(out_off));
    size_t n2 = spawn_read(self, "--dump-outlines", font_path, lib_path, "1", "cg", "0",
                           out_cg, sizeof(out_cg));
    size_t n3 = spawn_read(self, "--dump-outlines", font_path, lib_path, "1", "ft", "0",
                           out_ft, sizeof(out_ft));
    assert(n1 > 0 && n1 == n2 && n1 == n3);
    size_t cnt = n1 / sizeof(outline_rec_t);

    int diff_vs_ft = 0;
    for (size_t i = 0; i < cnt; i++) {
        assert(out_off[i].codepoint == out_cg[i].codepoint);
        assert(out_cg[i].hori_advance == out_off[i].hori_advance);
        assert(out_cg[i].advance_x == out_off[i].advance_x);
        assert(out_cg[i].linear_hori_adv == out_off[i].linear_hori_adv);
        /* At 26px Level 2: dx = dy = 0.3px = 19.2 (26.6). Assert zero miter overshoot. */
        assert(out_cg[i].xMin >= out_off[i].xMin - 24);
        assert(out_cg[i].xMax <= out_off[i].xMax + 24);
        assert(out_cg[i].yMin >= out_off[i].yMin - 4);
        assert(out_cg[i].yMax <= out_off[i].yMax + 42);
        if (out_cg[i].coord_hash != out_ft[i].coord_hash ||
            out_cg[i].n_points != out_ft[i].n_points) {
            diff_vs_ft++;
        }
    }
    assert(diff_vs_ft > 0);

    bitmap_rec_t bm_off[128], bm_nofir[128], bm_fir[128];
    size_t b1 = spawn_read(self, "--dump-bitmaps", font_path, lib_path, "0", "cg", "0",
                           bm_off, sizeof(bm_off));
    size_t b2 = spawn_read(self, "--dump-bitmaps", font_path, lib_path, "1", "cg", "0",
                           bm_nofir, sizeof(bm_nofir));
    size_t b3 = spawn_read(self, "--dump-bitmaps", font_path, lib_path, "1", "cg", "1",
                           bm_fir, sizeof(bm_fir));
    assert(b1 > 0 && b1 == b2 && b1 == b3);
    size_t bcnt = b1 / sizeof(bitmap_rec_t);

    uint64_t ink_off = 0, ink_nofir = 0, ink_fir = 0;
    int fir_diffs = 0;
    for (size_t i = 0; i < bcnt; i++) {
        assert(bm_fir[i].hori_advance == bm_off[i].hori_advance);
        assert(bm_fir[i].advance_x == bm_off[i].advance_x);
        assert(bm_fir[i].linear_hori_adv == bm_off[i].linear_hori_adv);
        if (bm_fir[i].width > 0 && bm_fir[i].rows > 0) {
            assert(bm_fir[i].pixel_mode == FT_PIXEL_MODE_GRAY);
            assert(bm_fir[i].num_grays == 256);
        }
        ink_off += bm_off[i].ink_sum;
        ink_nofir += bm_nofir[i].ink_sum;
        ink_fir += bm_fir[i].ink_sum;
        if (bm_fir[i].fnv_hash != bm_nofir[i].fnv_hash) fir_diffs++;
    }
    assert(fir_diffs > 0);
    double fir_vs_nofir_pct = 100.0 * ((double)ink_fir - (double)ink_nofir) / (double)ink_nofir;
    double cg_vs_off_pct = 100.0 * ((double)ink_fir - (double)ink_off) / (double)ink_off;
    assert(fabs(fir_vs_nofir_pct) < 10.0);
    assert(cg_vs_off_pct > 3.0);

    spawn_read(self, "--check-fir-split", font_path, lib_path, "1", "cg", "1", NULL, 0);

    printf("PASS %-24s sharp_diff=%d/%zu fir_diffs=%d/%zu ink_delta=+%.2f%% (fir_shift=%+.2f%%)\n",
           label, diff_vs_ft, cnt, fir_diffs, bcnt, cg_vs_off_pct, fir_vs_nofir_pct);
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "--dump-outlines") == 0) return dump_outlines(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--dump-bitmaps") == 0) return dump_bitmaps(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--check-fir-split") == 0) return check_fir_split_worker(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--check-transform") == 0) return check_transform_worker(argv[2]);
    if (argc == 4 && strcmp(argv[1], "--check-edge-cases") == 0) {
        return check_edge_cases_worker(argv[2], argv[3]);
    }

    const char *lib_path = getenv("MACSMOOTH_LIB");
    if (!lib_path || !*lib_path) {
        fprintf(stderr, "MACSMOOTH_LIB must point to libft_macsmooth.so\n");
        return 2;
    }
    const char *root = getenv("MACSMOOTH_FONT_ROOT");
    if (!root || !*root) root = "macos_rootfs";

    char p_sfns[1024], p_ny[1024], p_menlo[1024], p_sfmono[1024], p_hir[1024];
    snprintf(p_sfns, sizeof(p_sfns), "%s/System/Library/Fonts/SFNS.ttf", root);
    snprintf(p_ny, sizeof(p_ny), "%s/System/Library/Fonts/NewYork.ttf", root);
    snprintf(p_menlo, sizeof(p_menlo), "%s/System/Library/Fonts/Menlo.ttc", root);
    snprintf(p_sfmono, sizeof(p_sfmono),
             "%s/System/Applications/Utilities/Terminal.app/Contents/Resources/Fonts/SF-Mono-Regular.otf",
             root);
    snprintf(p_hir, sizeof(p_hir), "%s/System/Library/Fonts/Hiragino Sans GB.ttc", root);

    if (access(p_sfns, R_OK) != 0 || access(p_ny, R_OK) != 0 ||
        access(p_menlo, R_OK) != 0 || access(p_sfmono, R_OK) != 0 ||
        access(p_hir, R_OK) != 0) {
        printf("SKIP: reference fonts not found under %s\n", root);
        return 77;
    }

    test_font_fidelity(argv[0], lib_path, p_sfns, "SFNS.ttf");
    test_font_fidelity(argv[0], lib_path, p_ny, "NewYork.ttf");
    test_font_fidelity(argv[0], lib_path, p_menlo, "Menlo.ttc");
    test_font_fidelity(argv[0], lib_path, p_sfmono, "SF-Mono.otf");

    /* Affine transform tests on SFNS.ttf */
    xform_report_t x_off = {0}, x_on = {0};
    assert(spawn_read(argv[0], "--check-transform", p_sfns, lib_path, "0", "cg", "1",
                      &x_off, sizeof(x_off)) == sizeof(x_off));
    assert(spawn_read(argv[0], "--check-transform", p_sfns, lib_path, "1", "cg", "1",
                      &x_on, sizeof(x_on)) == sizeof(x_on));

    assert(x_on.ink_12_2x > x_off.ink_12_2x);
    double diff_2x_24 = fabs((double)x_on.ink_12_2x - (double)x_on.ink_24_id) / (double)x_on.ink_24_id;
    assert(diff_2x_24 < 0.01);
    assert(x_on.ink_rot45 > x_off.ink_rot45);
    assert(x_on.ink_rot90 > x_off.ink_rot90);
    assert(x_on.ink_shear > x_off.ink_shear);
    assert(x_on.hash_12_reset == x_on.hash_12_plain);
    assert(x_on.hash_12_ignore == x_on.hash_12_plain);

    printf("PASS %-24s 12px*2x==24px (diff=%.4f%%) rot45/rot90/shear/reset/ignore OK\n",
           "FT_Set_Transform", diff_2x_24 * 100.0);

    /* Layer 2 edge-case suite: 4px, 1024/1025px + L1 span cutoffs, subpixel delta, reflect, vertical */
    edge_report_t e_off = {0}, e_on = {0};
    assert(spawn_read2(argv[0], "--check-edge-cases", p_sfns, p_hir, lib_path, "0", "cg", "1",
                       &e_off, sizeof(e_off)) == sizeof(e_off));
    assert(spawn_read2(argv[0], "--check-edge-cases", p_sfns, p_hir, lib_path, "1", "cg", "1",
                       &e_on, sizeof(e_on)) == sizeof(e_on));

    /* 1. 4px active */
    assert(e_on.small_4px.ink_sum > e_off.small_4px.ink_sum);
    assert(e_on.small_4px.hori_advance == e_off.small_4px.hori_advance);

    /* 2. 1024px active, 1025px & transformed L1 > 1024 bypassed */
    assert(e_on.at_1024.outline_hash != e_off.at_1024.outline_hash);
    assert(e_on.at_1024.hori_advance == e_off.at_1024.hori_advance);
    assert(e_on.at_1025.outline_hash == e_off.at_1025.outline_hash);
    assert(e_on.at_1025.bitmap_hash == e_off.at_1025.bitmap_hash);
    assert(e_on.xform_600_2x.outline_hash == e_off.xform_600_2x.outline_hash);
    assert(e_on.xform_600_2x.bitmap_hash == e_off.xform_600_2x.bitmap_hash);
    assert(e_on.xform_600_2x_ignore.outline_hash != e_off.xform_600_2x_ignore.outline_hash);
    assert(e_on.xform_600_2x_ignore.bitmap_hash != e_off.xform_600_2x_ignore.bitmap_hash);
    assert(e_on.rot45_800.outline_hash == e_off.rot45_800.outline_hash);
    assert(e_on.rot45_800.bitmap_hash == e_off.rot45_800.bitmap_hash);

    /* 3. Fractional subpixel delta preservation */
    assert(e_on.subpx_0.bitmap_hash != e_on.subpx_quarter.bitmap_hash);
    assert(e_on.subpx_0.hori_advance == e_on.subpx_quarter.hori_advance);

    /* 4. Reflection matrix */
    assert(e_on.reflect_26.ink_sum > e_off.reflect_26.ink_sum);
    assert(e_on.reflect_26.hori_advance == e_off.reflect_26.hori_advance);

    /* 5. Vertical layout (FT_LOAD_VERTICAL_LAYOUT) */
    const edge_snap_t *v_on[2] = {&e_on.vert_yong, &e_on.vert_zhong};
    const edge_snap_t *v_off[2] = {&e_off.vert_yong, &e_off.vert_zhong};
    for (int i = 0; i < 2; i++) {
        assert(v_on[i]->ink_sum > v_off[i]->ink_sum);
        assert(v_on[i]->hori_advance == v_off[i]->hori_advance);
        assert(v_on[i]->vert_advance == v_off[i]->vert_advance);
        assert(v_on[i]->adv_x == v_off[i]->adv_x);
        assert(v_on[i]->adv_y == v_off[i]->adv_y);
        assert(v_on[i]->lin_hori_adv == v_off[i]->lin_hori_adv);
        assert(v_on[i]->lin_vert_adv == v_off[i]->lin_vert_adv);
    }

    printf("PASS %-24s 4px=OK 1024/1025+L1=OK subpx_delta=OK reflect=OK vertical=OK\n",
           "Layer2EdgeCases");
    return 0;
}
