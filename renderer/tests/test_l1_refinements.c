/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_SYNTHESIS_H

typedef struct {
    double sf_grad_def;
    double ny_grad_def;
    double sf_opsz;
    double ny_opsz;
    double sf_grad;
    double ny_grad;
    double rnd_grad;
    double sf_wght_kept;
    double sf_grad_after_wght;
    double sf_grad_explicit;
    double sf_grad_reset;
    double sf_grad_blend_reset;
    double sf_grad_after_named_inst;
    double sf_wght_after_named_inst;
    double ny_grad_named_explicit;
    double ny_grad_named_default;
    double ny_grad_named_reset0;
    uint64_t sf_ink;
    uint64_t ny_ink;
} grad_report_t;

typedef struct {
    uint32_t codepoint;
    int64_t hori_advance;
    int64_t advance_x;
    int64_t linear_hori_adv;
    uint64_t ink_sum;
    uint64_t fnv_hash;
} glyph_snap_t;

static void find_var_axes(FT_Face face, FT_UInt *num_axes, FT_UInt *opsz_idx,
                          FT_UInt *wght_idx, FT_UInt *grad_idx) {
    FT_MM_Var *mm = NULL;
    assert(FT_Get_MM_Var(face, &mm) == 0 && mm != NULL);
    *num_axes = mm->num_axis;
    *opsz_idx = (FT_UInt)-1;
    *wght_idx = (FT_UInt)-1;
    *grad_idx = (FT_UInt)-1;
    for (FT_UInt i = 0; i < mm->num_axis; i++) {
        if (mm->axis[i].tag == FT_MAKE_TAG('o', 'p', 's', 'z')) *opsz_idx = i;
        if (mm->axis[i].tag == FT_MAKE_TAG('w', 'g', 'h', 't')) *wght_idx = i;
        if (mm->axis[i].tag == FT_MAKE_TAG('G', 'R', 'A', 'D')) *grad_idx = i;
    }
    FT_Done_MM_Var(face->glyph->library, mm);
}

static double read_axis(FT_Face face, FT_UInt num_axes, FT_UInt idx) {
    FT_Fixed coords[32];
    assert(num_axes <= 32);
    assert(FT_Get_Var_Design_Coordinates(face, num_axes, coords) == 0);
    return (double)coords[idx] / 65536.0;
}

static void assert_close(double got, double expected, const char *label) {
    if (fabs(got - expected) > 0.02) {
        fprintf(stderr, "FAIL %s: expected %.4f, got %.4f\n", label, expected, got);
        abort();
    }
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

static uint64_t measure_text_ink(FT_Face face, const char *text) {
    uint64_t total = 0;
    for (const char *p = text; *p; p++) {
        assert(FT_Load_Char(face, (FT_ULong)*p, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        uint64_t ink = 0;
        hash_bitmap(&face->glyph->bitmap, &ink);
        total += ink;
    }
    return total;
}

static int worker_grad(const char *root) {
    char p_sfns[1024], p_ny[1024], p_rnd[1024];
    snprintf(p_sfns, sizeof(p_sfns), "%s/System/Library/Fonts/SFNS.ttf", root);
    snprintf(p_ny, sizeof(p_ny), "%s/System/Library/Fonts/NewYork.ttf", root);
    snprintf(p_rnd, sizeof(p_rnd), "%s/System/Library/Fonts/SFNSRounded.ttf", root);

    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    FT_Face sf = NULL, ny = NULL, rnd = NULL;
    assert(FT_New_Face(lib, p_sfns, 0, &sf) == 0);
    assert(FT_New_Face(lib, p_ny, 0, &ny) == 0);
    assert(FT_New_Face(lib, p_rnd, 0, &rnd) == 0);

    FT_UInt sf_n = 0, sf_opsz = 0, sf_wght = 0, sf_grad = 0;
    FT_UInt ny_n = 0, ny_opsz = 0, ny_wght = 0, ny_grad = 0;
    FT_UInt rnd_n = 0, rnd_opsz = 0, rnd_wght = 0, rnd_grad = 0;
    find_var_axes(sf, &sf_n, &sf_opsz, &sf_wght, &sf_grad);
    find_var_axes(ny, &ny_n, &ny_opsz, &ny_wght, &ny_grad);
    find_var_axes(rnd, &rnd_n, &rnd_opsz, &rnd_wght, &rnd_grad);
    assert(sf_opsz != (FT_UInt)-1 && sf_wght != (FT_UInt)-1 && sf_grad != (FT_UInt)-1);
    assert(ny_opsz != (FT_UInt)-1 && ny_grad != (FT_UInt)-1);
    assert(rnd_opsz == (FT_UInt)-1 && rnd_grad != (FT_UInt)-1);

    grad_report_t rep = {0};
    rep.sf_grad_def = read_axis(sf, sf_n, sf_grad);
    rep.ny_grad_def = read_axis(ny, ny_n, ny_grad);

    /* Combined auto opsz + auto GRAD via FT_Set_Char_Size */
    assert(FT_Set_Char_Size(sf, 0, 16 * 64, 72, 72) == 0);
    assert(FT_Set_Char_Size(ny, 0, 16 * 64, 72, 72) == 0);
    rep.sf_opsz = read_axis(sf, sf_n, sf_opsz);
    rep.ny_opsz = read_axis(ny, ny_n, ny_opsz);
    rep.sf_grad = read_axis(sf, sf_n, sf_grad);
    rep.ny_grad = read_axis(ny, ny_n, ny_grad);

    /* FT_Set_Pixel_Sizes on SFNSRounded (no opsz axis, GRAD applied on pixel size / load) */
    assert(FT_Set_Pixel_Sizes(rnd, 0, 26) == 0);
    assert(FT_Load_Char(rnd, 'H', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.rnd_grad = read_axis(rnd, rnd_n, rnd_grad);

    /* Rendered ink at 26px */
    assert(FT_Set_Pixel_Sizes(sf, 0, 26) == 0);
    assert(FT_Set_Pixel_Sizes(ny, 0, 26) == 0);
    rep.sf_ink = measure_text_ink(sf, "Hamburgerfontsiv 0123456789");
    rep.ny_ink = measure_text_ink(ny, "Hamburgerfontsiv 0123456789");

    /* Caller sets wght=700 while GRAD is still at default -> GRAD re-applies and wght=700 stays */
    FT_Face sf_w = NULL;
    assert(FT_New_Face(lib, p_sfns, 0, &sf_w) == 0);
    FT_Fixed coords[32];
    assert(FT_Get_Var_Design_Coordinates(sf_w, sf_n, coords) == 0);
    coords[sf_wght] = 700 << 16;
    assert(FT_Set_Var_Design_Coordinates(sf_w, sf_n, coords) == 0);
    assert(FT_Set_Char_Size(sf_w, 0, 24 * 64, 72, 72) == 0);
    assert(FT_Load_Char(sf_w, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.sf_wght_kept = read_axis(sf_w, sf_n, sf_wght);
    rep.sf_grad_after_wght = read_axis(sf_w, sf_n, sf_grad);
    FT_Done_Face(sf_w);

    /* Caller explicit GRAD=700.0 preserved across FT_Set_Char_Size and FT_Load_Char */
    assert(FT_Get_Var_Design_Coordinates(sf, sf_n, coords) == 0);
    coords[sf_grad] = 700 << 16;
    assert(FT_Set_Var_Design_Coordinates(sf, sf_n, coords) == 0);
    assert(FT_Set_Char_Size(sf, 0, 24 * 64, 72, 72) == 0);
    assert(FT_Load_Char(sf, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.sf_grad_explicit = read_axis(sf, sf_n, sf_grad);

    /* Design NULL reset resumes auto-GRAD */
    assert(FT_Set_Var_Design_Coordinates(sf, 0, NULL) == 0);
    assert(FT_Set_Char_Size(sf, 0, 24 * 64, 72, 72) == 0);
    rep.sf_grad_reset = read_axis(sf, sf_n, sf_grad);

    /* Blend override + NULL reset resumes auto-GRAD */
    FT_Fixed blend[32] = {0};
    assert(FT_Set_Var_Blend_Coordinates(sf, sf_n, blend) == 0);
    assert(FT_Set_Char_Size(sf, 0, 24 * 64, 72, 72) == 0);
    assert_close(read_axis(sf, sf_n, sf_grad), 400.0, "blend blocks auto GRAD");
    assert(FT_Set_Var_Blend_Coordinates(sf, 0, NULL) == 0);
    assert(FT_Set_Char_Size(sf, 0, 24 * 64, 72, 72) == 0);
    rep.sf_grad_blend_reset = read_axis(sf, sf_n, sf_grad);

    /* Named instance on SFNS (inst 6: Semibold wght=590, GRAD=400) re-applies auto-GRAD */
    assert(FT_Set_Named_Instance(sf, 6) == 0);
    assert(FT_Load_Char(sf, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.sf_wght_after_named_inst = read_axis(sf, sf_n, sf_wght);
    rep.sf_grad_after_named_inst = read_axis(sf, sf_n, sf_grad);

    /* Named instance with explicit non-default GRAD (NewYork inst 2: GRAD=0.03) preserved */
    assert(FT_Set_Named_Instance(ny, 2) == 0);
    assert(FT_Load_Char(ny, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.ny_grad_named_explicit = read_axis(ny, ny_n, ny_grad);

    /* Named instance with default GRAD (NewYork inst 6: Medium wght=496, GRAD=0.0) re-applies */
    assert(FT_Set_Named_Instance(ny, 6) == 0);
    assert(FT_Load_Char(ny, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.ny_grad_named_default = read_axis(ny, ny_n, ny_grad);

    /* Reset to instance 0 re-applies auto-GRAD */
    assert(FT_Set_Named_Instance(ny, 0) == 0);
    assert(FT_Load_Char(ny, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.ny_grad_named_reset0 = read_axis(ny, ny_n, ny_grad);

    FT_Done_Face(rnd);
    FT_Done_Face(ny);
    FT_Done_Face(sf);
    FT_Done_FreeType(lib);

    fwrite(&rep, sizeof(rep), 1, stdout);
    return 0;
}

static FT_Long find_menlo_face_index(FT_Library lib, const char *p_menlo, int want_bold) {
    FT_Face probe = NULL;
    assert(FT_New_Face(lib, p_menlo, -1, &probe) == 0);
    FT_Long num = probe->num_faces;
    FT_Done_Face(probe);

    for (FT_Long i = 0; i < num; i++) {
        FT_Face f = NULL;
        assert(FT_New_Face(lib, p_menlo, i, &f) == 0);
        int is_bold = (f->style_flags & FT_STYLE_FLAG_BOLD) != 0;
        FT_Done_Face(f);
        if (is_bold == want_bold) return i;
    }
    abort();
    return 0;
}

static int worker_dump_snap(const char *font_path, int face_mode, int call_embolden) {
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    FT_Long face_idx = 0;
    if (face_mode == 1) face_idx = find_menlo_face_index(lib, font_path, 0);
    else if (face_mode == 2) face_idx = find_menlo_face_index(lib, font_path, 1);

    FT_Face face = NULL;
    assert(FT_New_Face(lib, font_path, face_idx, &face) == 0);
    assert(FT_Set_Pixel_Sizes(face, 0, 26) == 0);

    for (FT_ULong cp = 0x20; cp <= 0x7E; cp++) {
        assert(FT_Load_Char(face, cp, FT_LOAD_NO_HINTING) == 0);
        if (call_embolden) {
            FT_GlyphSlot_Embolden(face->glyph);
        }
        assert(FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0);
        uint64_t ink = 0;
        uint64_t h = hash_bitmap(&face->glyph->bitmap, &ink);
        glyph_snap_t s = {
            .codepoint = (uint32_t)cp,
            .hori_advance = (int64_t)face->glyph->metrics.horiAdvance,
            .advance_x = (int64_t)face->glyph->advance.x,
            .linear_hori_adv = (int64_t)face->glyph->linearHoriAdvance,
            .ink_sum = ink,
            .fnv_hash = h,
        };
        fwrite(&s, sizeof(s), 1, stdout);
    }

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

static size_t spawn_worker(const char *self, const char *mode, const char *arg, const char *arg2,
                           const char *arg3, const char *preload, const char *enable,
                           const char *grade, const char *no_synth_bold, void *out, size_t max_b) {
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
        setenv("MACSMOOTH_OPSZ", strcmp(mode, "--worker-snap") == 0 ? "0" : "1", 1);
        if (grade) setenv("MACSMOOTH_GRADE", grade, 1);
        else unsetenv("MACSMOOTH_GRADE");
        if (no_synth_bold) setenv("MACSMOOTH_NO_SYNTH_BOLD", no_synth_bold, 1);
        else unsetenv("MACSMOOTH_NO_SYNTH_BOLD");
        setenv("FREETYPE_PROPERTIES", "cff:no-stem-darkening=1", 1);
        if (arg3) execl(self, self, mode, arg, arg2, arg3, (char *)NULL);
        else execl(self, self, mode, arg, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    size_t total = 0;
    unsigned char *dst = (unsigned char *)out;
    while (total < max_b) {
        ssize_t n = read(fds[0], dst + total, max_b - total);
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

static void compare_snaps(const glyph_snap_t *a, const glyph_snap_t *b, size_t n,
                          const char *label, int expect_equal) {
    int pixel_diffs = 0;
    uint64_t ink_a = 0, ink_b = 0;
    for (size_t i = 0; i < n; i++) {
        assert(a[i].codepoint == b[i].codepoint);
        if (expect_equal) {
            assert(a[i].hori_advance == b[i].hori_advance);
            assert(a[i].advance_x == b[i].advance_x);
            assert(a[i].linear_hori_adv == b[i].linear_hori_adv);
        }
        ink_a += a[i].ink_sum;
        ink_b += b[i].ink_sum;
        if (a[i].fnv_hash != b[i].fnv_hash) pixel_diffs++;
    }
    if (expect_equal) {
        if (pixel_diffs != 0) {
            fprintf(stderr, "FAIL %s: expected 0 pixel diffs, got %d\n", label, pixel_diffs);
            abort();
        }
        printf("PASS %-36s pixel_diffs=0 adv_diff=0\n", label);
    } else {
        assert(pixel_diffs > 0 && ink_b > ink_a);
        double pct = 100.0 * ((double)ink_b - (double)ink_a) / (double)ink_a;
        printf("PASS %-36s allowed ink_delta=+%.2f%% pixel_diffs=%d\n", label, pct, pixel_diffs);
    }
}

typedef struct {
    double ital_opsz_kept;
    double ital_yaxs_400;
    double ital_yaxs_500;
    double ital_yaxs_508;
    double ital_yaxs_590_8;
    double ital_yaxs_700;
    double ital_yaxs_1000;
    double ital_yaxs_explicit;
    double ital_yaxs_inst5;
    double ital_yaxs_after_reset0;
    double ital_yaxs_blend_blocked;
    double ital_yaxs_blend_reset;

    double mono_yaxs_400;
    double mono_yaxs_683;
    double mono_yaxs_900;
    double mono_qt_inst2_kept;
    int64_t mono_adv_400;
    uint64_t mono_ink_400;
} yaxs_report_t;

static void find_yaxs_axes(FT_Face face, FT_UInt *num_axes, FT_UInt *opsz_idx,
                           FT_UInt *wght_idx, FT_UInt *yaxs_idx) {
    FT_MM_Var *mm = NULL;
    assert(FT_Get_MM_Var(face, &mm) == 0 && mm != NULL);
    *num_axes = mm->num_axis;
    *opsz_idx = (FT_UInt)-1;
    *wght_idx = (FT_UInt)-1;
    *yaxs_idx = (FT_UInt)-1;
    for (FT_UInt i = 0; i < mm->num_axis; i++) {
        if (mm->axis[i].tag == FT_MAKE_TAG('o', 'p', 's', 'z')) *opsz_idx = i;
        if (mm->axis[i].tag == FT_MAKE_TAG('w', 'g', 'h', 't')) *wght_idx = i;
        if (mm->axis[i].tag == FT_MAKE_TAG('Y', 'A', 'X', 'S')) *yaxs_idx = i;
    }
    FT_Done_MM_Var(face->glyph->library, mm);
}

static void set_ital_pango_coords(FT_Face f, FT_UInt n, FT_UInt opsz_i, FT_UInt yaxs_i,
                                  FT_UInt wght_i, double wght) {
    FT_Fixed c[32] = {0};
    c[opsz_i] = (FT_Fixed)llround(14.0 * 65536.0);
    c[yaxs_i] = (FT_Fixed)llround(400.0 * 65536.0);
    c[wght_i] = (FT_Fixed)llround(wght * 65536.0);
    assert(FT_Set_Var_Design_Coordinates(f, n, c) == 0);
}

static void set_mono_pango_coords(FT_Face f, FT_UInt n, FT_UInt yaxs_i, FT_UInt wght_i,
                                  double wght) {
    FT_Fixed c[32] = {0};
    c[yaxs_i] = (FT_Fixed)llround(294.673 * 65536.0);
    c[wght_i] = (FT_Fixed)llround(wght * 65536.0);
    assert(FT_Set_Var_Design_Coordinates(f, n, c) == 0);
}

static int worker_yaxs(const char *root) {
    char p_ital[1024], p_mono[1024];
    snprintf(p_ital, sizeof(p_ital), "%s/System/Library/Fonts/SFNSItalic.ttf", root);
    snprintf(p_mono, sizeof(p_mono), "%s/System/Library/Fonts/SFNSMono.ttf", root);

    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    FT_Face fi = NULL, fm = NULL, fm_qt = NULL;
    assert(FT_New_Face(lib, p_ital, 0, &fi) == 0);
    assert(FT_New_Face(lib, p_mono, 0, &fm) == 0);
    assert(FT_New_Face(lib, p_mono, (2L << 16), &fm_qt) == 0);

    FT_UInt fi_n = 0, fi_opsz = 0, fi_wght = 0, fi_yaxs = 0;
    FT_UInt fm_n = 0, fm_opsz = 0, fm_wght = 0, fm_yaxs = 0;
    find_yaxs_axes(fi, &fi_n, &fi_opsz, &fi_wght, &fi_yaxs);
    find_yaxs_axes(fm, &fm_n, &fm_opsz, &fm_wght, &fm_yaxs);
    assert(fi_opsz != (FT_UInt)-1 && fi_wght != (FT_UInt)-1 && fi_yaxs != (FT_UInt)-1);
    assert(fm_opsz == (FT_UInt)-1 && fm_wght != (FT_UInt)-1 && fm_yaxs != (FT_UInt)-1);

    yaxs_report_t rep = {0};

    /* 1. Pango-style reused FT_Face sequence on SFNSItalic.ttf */
    set_ital_pango_coords(fi, fi_n, fi_opsz, fi_yaxs, fi_wght, 400.0);
    rep.ital_yaxs_400 = read_axis(fi, fi_n, fi_yaxs);
    set_ital_pango_coords(fi, fi_n, fi_opsz, fi_yaxs, fi_wght, 500.0);
    rep.ital_opsz_kept = read_axis(fi, fi_n, fi_opsz);
    rep.ital_yaxs_500 = read_axis(fi, fi_n, fi_yaxs);
    set_ital_pango_coords(fi, fi_n, fi_opsz, fi_yaxs, fi_wght, 508.0);
    rep.ital_yaxs_508 = read_axis(fi, fi_n, fi_yaxs);
    set_ital_pango_coords(fi, fi_n, fi_opsz, fi_yaxs, fi_wght, 590.8);
    rep.ital_yaxs_590_8 = read_axis(fi, fi_n, fi_yaxs);
    set_ital_pango_coords(fi, fi_n, fi_opsz, fi_yaxs, fi_wght, 700.0);
    rep.ital_yaxs_700 = read_axis(fi, fi_n, fi_yaxs);
    set_ital_pango_coords(fi, fi_n, fi_opsz, fi_yaxs, fi_wght, 1000.0);
    rep.ital_yaxs_1000 = read_axis(fi, fi_n, fi_yaxs);

    /* Explicit caller YAXS=600.0 preserved */
    FT_Fixed exp_c[32] = {0};
    exp_c[fi_opsz] = (FT_Fixed)llround(14.0 * 65536.0);
    exp_c[fi_yaxs] = (FT_Fixed)llround(600.0 * 65536.0);
    exp_c[fi_wght] = (FT_Fixed)llround(508.0 * 65536.0);
    assert(FT_Set_Var_Design_Coordinates(fi, fi_n, exp_c) == 0);
    assert(FT_Set_Pixel_Sizes(fi, 0, 26) == 0);
    assert(FT_Load_Char(fi, 'H', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.ital_yaxs_explicit = read_axis(fi, fi_n, fi_yaxs);

    /* Named instance 5 (Medium Italic) preserved; instance 0 resets auto-YAXS */
    assert(FT_Set_Named_Instance(fi, 5) == 0);
    assert(FT_Load_Char(fi, 'H', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.ital_yaxs_inst5 = read_axis(fi, fi_n, fi_yaxs);
    assert(FT_Set_Named_Instance(fi, 0) == 0);
    set_ital_pango_coords(fi, fi_n, fi_opsz, fi_yaxs, fi_wght, 508.0);
    rep.ital_yaxs_after_reset0 = read_axis(fi, fi_n, fi_yaxs);

    /* Blend override blocks auto-YAXS; NULL resumes */
    FT_Fixed blend[32] = {0};
    assert(FT_Set_Var_Blend_Coordinates(fi, fi_n, blend) == 0);
    assert(FT_Load_Char(fi, 'H', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.ital_yaxs_blend_blocked = read_axis(fi, fi_n, fi_yaxs);
    assert(FT_Set_Var_Blend_Coordinates(fi, 0, NULL) == 0);
    set_ital_pango_coords(fi, fi_n, fi_opsz, fi_yaxs, fi_wght, 508.0);
    rep.ital_yaxs_blend_reset = read_axis(fi, fi_n, fi_yaxs);

    /* 2. Pango-style sequence on SFNSMono.ttf */
    set_mono_pango_coords(fm, fm_n, fm_yaxs, fm_wght, 400.0);
    rep.mono_yaxs_400 = read_axis(fm, fm_n, fm_yaxs);
    assert(FT_Set_Pixel_Sizes(fm, 0, 26) == 0);
    rep.mono_ink_400 = measure_text_ink(fm, "HOnxHOnxHOnx");
    rep.mono_adv_400 = (int64_t)fm->glyph->metrics.horiAdvance;

    set_mono_pango_coords(fm, fm_n, fm_yaxs, fm_wght, 683.293);
    rep.mono_yaxs_683 = read_axis(fm, fm_n, fm_yaxs);
    set_mono_pango_coords(fm, fm_n, fm_yaxs, fm_wght, 900.0);
    rep.mono_yaxs_900 = read_axis(fm, fm_n, fm_yaxs);

    /* 3. Qt6-style named instance open (FT_New_Face(..., 2 << 16)) stays preserved */
    assert(FT_Set_Pixel_Sizes(fm_qt, 0, 26) == 0);
    assert(FT_Load_Char(fm_qt, 'H', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    FT_Fixed qt_c[32] = {0};
    assert(FT_Get_Var_Design_Coordinates(fm_qt, fm_n, qt_c) == 0);
    qt_c[fm_wght] = (FT_Fixed)llround(550.0 * 65536.0);
    assert(FT_Set_Var_Design_Coordinates(fm_qt, fm_n, qt_c) == 0);
    assert(FT_Load_Char(fm_qt, 'H', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    rep.mono_qt_inst2_kept = read_axis(fm_qt, fm_n, fm_yaxs);

    FT_Done_Face(fm_qt);
    FT_Done_Face(fm);
    FT_Done_Face(fi);
    FT_Done_FreeType(lib);

    fwrite(&rep, sizeof(rep), 1, stdout);
    return 0;
}

static size_t spawn_worker_yaxs(const char *self, const char *root, const char *preload,
                                const char *yaxs_env, void *out, size_t max_b) {
    int fds[2];
    assert(pipe(fds) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDOUT_FILENO);
        close(fds[1]);
        setenv("LD_PRELOAD", preload, 1);
        setenv("MACSMOOTH_ENABLE", "1", 1);
        setenv("MACSMOOTH_OPSZ", "1", 1);
        setenv("MACSMOOTH_YAXS", yaxs_env, 1);
        setenv("MACSMOOTH_GRADE", "0", 1);
        setenv("FREETYPE_PROPERTIES", "cff:no-stem-darkening=1", 1);
        execl(self, self, "--worker-yaxs", root, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    size_t total = 0;
    unsigned char *dst = (unsigned char *)out;
    while (total < max_b) {
        ssize_t n = read(fds[0], dst + total, max_b - total);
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

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "--worker-grad") == 0) {
        return worker_grad(argv[2]);
    }
    if (argc == 3 && strcmp(argv[1], "--worker-yaxs") == 0) {
        return worker_yaxs(argv[2]);
    }
    if (argc == 5 && strcmp(argv[1], "--worker-snap") == 0) {
        return worker_dump_snap(argv[2], atoi(argv[3]), atoi(argv[4]));
    }

    const char *lib_path = getenv("MACSMOOTH_LIB");
    if (!lib_path || !*lib_path) {
        fprintf(stderr, "MACSMOOTH_LIB must point to libft_macsmooth.so\n");
        return 2;
    }
    const char *root = getenv("MACSMOOTH_FONT_ROOT");
    if (!root || !*root) root = "macos_rootfs";

    char p_chk_sfns[1024], p_chk_ny[1024], p_chk_rnd[1024], p_chk_menlo[1024];
    snprintf(p_chk_sfns, sizeof(p_chk_sfns), "%s/System/Library/Fonts/SFNS.ttf", root);
    snprintf(p_chk_ny, sizeof(p_chk_ny), "%s/System/Library/Fonts/NewYork.ttf", root);
    snprintf(p_chk_rnd, sizeof(p_chk_rnd), "%s/System/Library/Fonts/SFNSRounded.ttf", root);
    snprintf(p_chk_menlo, sizeof(p_chk_menlo), "%s/System/Library/Fonts/Menlo.ttc", root);
    if (access(p_chk_sfns, R_OK) != 0 || access(p_chk_ny, R_OK) != 0 ||
        access(p_chk_rnd, R_OK) != 0 || access(p_chk_menlo, R_OK) != 0) {
        printf("SKIP: reference fonts not found under %s\n", root);
        return 77;
    }

    /* 1. GRAD axis tests */
    grad_report_t g0 = {0}, g25 = {0}, gneg = {0};
    assert(spawn_worker(argv[0], "--worker-grad", root, NULL, NULL, lib_path, "1", "0", "auto",
                        &g0, sizeof(g0)) == sizeof(g0));
    assert(spawn_worker(argv[0], "--worker-grad", root, NULL, NULL, lib_path, "1", "0.25", "auto",
                        &g25, sizeof(g25)) == sizeof(g25));
    assert(spawn_worker(argv[0], "--worker-grad", root, NULL, NULL, lib_path, "1", "-0.5", "auto",
                        &gneg, sizeof(gneg)) == sizeof(gneg));

    assert_close(g0.sf_grad, g0.sf_grad_def, "GRADE=0 SFNS default");
    assert_close(g0.ny_grad, g0.ny_grad_def, "GRADE=0 NewYork default");

    assert_close(g25.sf_opsz, 17.0, "GRADE=0.25 SFNS opsz=17");
    assert_close(g25.ny_opsz, 12.0, "GRADE=0.25 NewYork opsz=12");
    assert_close(g25.sf_grad, 550.0, "GRADE=0.25 SFNS -> 550.0");
    assert_close(g25.ny_grad, 0.25, "GRADE=0.25 NewYork -> 0.25");
    assert_close(g25.rnd_grad, 550.0, "GRADE=0.25 SFNSRounded -> 550.0");
    assert_close(g25.sf_wght_kept, 700.0, "GRADE=0.25 wght=700 preserved");
    assert_close(g25.sf_grad_after_wght, 550.0, "GRADE=0.25 re-applied after wght");
    assert_close(g25.sf_grad_explicit, 700.0, "caller GRAD=700 preserved");
    assert_close(g25.sf_grad_reset, 550.0, "design NULL resumes GRAD=550");
    assert_close(g25.sf_grad_blend_reset, 550.0, "blend NULL resumes GRAD=550");
    assert_close(g25.sf_wght_after_named_inst, 590.0, "SFNS named inst 6 wght=590 preserved");
    assert_close(g25.sf_grad_after_named_inst, 550.0, "SFNS named inst 6 re-applies GRAD=550");
    assert(fabs(g25.ny_grad_named_explicit - 0.03) <= 0.005);
    assert(fabs(g0.ny_grad_named_explicit - 0.03) <= 0.005);
    assert_close(g25.ny_grad_named_default, 0.25, "NewYork named inst 6 re-applies GRAD=0.25");
    assert_close(g25.ny_grad_named_reset0, 0.25, "NewYork named inst 0 keeps GRAD=0.25");
    assert(g25.sf_ink > g0.sf_ink);
    assert(g25.ny_ink > g0.ny_ink);

    assert_close(gneg.sf_grad, 400.0, "GRADE=-0.5 SFNS clamped to min");
    assert_close(gneg.ny_grad, 0.0, "GRADE=-0.5 NewYork clamped to min");
    printf("PASS %-36s SFNS=%llu->%llu NY=%llu->%llu\n", "MACSMOOTH_GRADE=0.25",
           (unsigned long long)g0.sf_ink, (unsigned long long)g25.sf_ink,
           (unsigned long long)g0.ny_ink, (unsigned long long)g25.ny_ink);

    /* 2. Synthesized bold prevention & fractional advance checks */
    char p_sfns[1024], p_menlo[1024];
    snprintf(p_sfns, sizeof(p_sfns), "%s/System/Library/Fonts/SFNS.ttf", root);
    snprintf(p_menlo, sizeof(p_menlo), "%s/System/Library/Fonts/Menlo.ttc", root);

    glyph_snap_t sf_off[128], sf_plain[128], sf_emb_auto[128], sf_emb_allow[128], sf_grad25[128];
    size_t n_sf = spawn_worker(argv[0], "--worker-snap", p_sfns, "0", "0", lib_path, "0", "0",
                               "auto", sf_off, sizeof(sf_off)) / sizeof(glyph_snap_t);
    size_t n_sf_p = spawn_worker(argv[0], "--worker-snap", p_sfns, "0", "0", lib_path, "1", "0",
                                 "auto", sf_plain, sizeof(sf_plain)) / sizeof(glyph_snap_t);
    size_t n_sf_a = spawn_worker(argv[0], "--worker-snap", p_sfns, "0", "1", lib_path, "1", "0",
                                 "auto", sf_emb_auto, sizeof(sf_emb_auto)) / sizeof(glyph_snap_t);
    size_t n_sf_w = spawn_worker(argv[0], "--worker-snap", p_sfns, "0", "1", lib_path, "1", "0",
                                 "0", sf_emb_allow, sizeof(sf_emb_allow)) / sizeof(glyph_snap_t);
    size_t n_sf_g = spawn_worker(argv[0], "--worker-snap", p_sfns, "0", "0", lib_path, "1", "0.25",
                                 "auto", sf_grad25, sizeof(sf_grad25)) / sizeof(glyph_snap_t);
    assert(n_sf == 95 && n_sf_p == 95 && n_sf_a == 95 && n_sf_w == 95 && n_sf_g == 95);

    /* Verify fractional subpixel horiAdvance exists and is strictly preserved */
    int frac_count = 0;
    for (size_t i = 0; i < n_sf; i++) {
        if ((sf_off[i].hori_advance % 64) != 0) frac_count++;
        assert(sf_plain[i].hori_advance == sf_off[i].hori_advance);
        assert(sf_plain[i].advance_x == sf_off[i].advance_x);
        assert(sf_plain[i].linear_hori_adv == sf_off[i].linear_hori_adv);
        assert(sf_grad25[i].hori_advance == sf_off[i].hori_advance);
        assert(sf_grad25[i].advance_x == sf_off[i].advance_x);
        assert(sf_grad25[i].linear_hori_adv == sf_off[i].linear_hori_adv);
    }
    assert(frac_count > 10);
    printf("PASS %-36s frac_glyphs=%d/%zu adv_diff=0\n",
           "Subpixel fractional advance", frac_count, n_sf);

    compare_snaps(sf_plain, sf_emb_auto, n_sf, "SFNS (wght) NO_SYNTH_BOLD=auto", 1);
    compare_snaps(sf_plain, sf_emb_allow, n_sf, "SFNS (wght) NO_SYNTH_BOLD=0", 0);

    glyph_snap_t mb_plain[128], mb_emb[128], mr_plain[128], mr_emb_auto[128], mr_emb_all[128];
    assert(spawn_worker(argv[0], "--worker-snap", p_menlo, "2", "0", lib_path, "1", "0", "auto",
                        mb_plain, sizeof(mb_plain)) == 95 * sizeof(glyph_snap_t));
    assert(spawn_worker(argv[0], "--worker-snap", p_menlo, "2", "1", lib_path, "1", "0", "auto",
                        mb_emb, sizeof(mb_emb)) == 95 * sizeof(glyph_snap_t));
    assert(spawn_worker(argv[0], "--worker-snap", p_menlo, "1", "0", lib_path, "1", "0", "auto",
                        mr_plain, sizeof(mr_plain)) == 95 * sizeof(glyph_snap_t));
    assert(spawn_worker(argv[0], "--worker-snap", p_menlo, "1", "1", lib_path, "1", "0", "auto",
                        mr_emb_auto, sizeof(mr_emb_auto)) == 95 * sizeof(glyph_snap_t));
    assert(spawn_worker(argv[0], "--worker-snap", p_menlo, "1", "1", lib_path, "1", "0", "1",
                        mr_emb_all, sizeof(mr_emb_all)) == 95 * sizeof(glyph_snap_t));

    compare_snaps(mb_plain, mb_emb, 95, "Menlo Bold NO_SYNTH_BOLD=auto", 1);
    compare_snaps(mr_plain, mr_emb_auto, 95, "Menlo Regular NO_SYNTH_BOLD=auto", 0);
    compare_snaps(mr_plain, mr_emb_all, 95, "Menlo Regular NO_SYNTH_BOLD=1", 1);

    /* 3. YAXS named-instance interpolation tests */
    char p_ital[1024], p_mono[1024];
    snprintf(p_ital, sizeof(p_ital), "%s/System/Library/Fonts/SFNSItalic.ttf", root);
    snprintf(p_mono, sizeof(p_mono), "%s/System/Library/Fonts/SFNSMono.ttf", root);
    if (access(p_ital, R_OK) == 0 && access(p_mono, R_OK) == 0) {
        yaxs_report_t y_on = {0}, y_off = {0};
        assert(spawn_worker_yaxs(argv[0], root, lib_path, "1", &y_on, sizeof(y_on)) ==
               sizeof(y_on));
        assert(spawn_worker_yaxs(argv[0], root, lib_path, "0", &y_off, sizeof(y_off)) ==
               sizeof(y_off));

        assert_close(y_on.ital_opsz_kept, 14.0, "YAXS preserves opsz=14");
        assert_close(y_on.ital_yaxs_400, 400.0, "SFNSItalic wght=400 YAXS=400");
        assert_close(y_on.ital_yaxs_500, 433.33, "SFNSItalic wght=500 YAXS=433.33");
        assert_close(y_on.ital_yaxs_508, 436.0, "SFNSItalic wght=508 YAXS=436");
        assert_close(y_on.ital_yaxs_590_8, 419.2, "SFNSItalic wght=590.8 YAXS=419.2");
        assert_close(y_on.ital_yaxs_700, 430.0, "SFNSItalic wght=700 YAXS=430");
        assert_close(y_on.ital_yaxs_1000, 400.0, "SFNSItalic wght=1000 YAXS=400");
        assert_close(y_on.ital_yaxs_explicit, 600.0, "caller explicit YAXS=600 preserved");
        assert_close(y_on.ital_yaxs_inst5, 436.0, "named inst 5 YAXS=436 preserved");
        assert_close(y_on.ital_yaxs_after_reset0, 436.0, "inst 0 reset resumes auto YAXS=436");
        assert_close(y_on.ital_yaxs_blend_blocked, 400.0, "blend blocks auto YAXS");
        assert_close(y_on.ital_yaxs_blend_reset, 436.0, "blend NULL resumes auto YAXS=436");

        assert_close(y_on.mono_yaxs_400, 324.334, "SFNSMono wght=400 YAXS=324.334");
        assert_close(y_on.mono_yaxs_683, 335.835, "SFNSMono wght=683.293 YAXS=335.835");
        assert_close(y_on.mono_yaxs_900, 294.673, "SFNSMono wght=900 YAXS=294.673");
        assert_close(y_on.mono_qt_inst2_kept, 324.334, "Qt6 inst 2 YAXS=324.334 preserved");
        assert(y_on.mono_adv_400 == y_off.mono_adv_400);
        assert(y_on.mono_ink_400 > y_off.mono_ink_400);

        assert_close(y_off.ital_yaxs_508, 400.0, "MACSMOOTH_YAXS=0 SFNSItalic default");
        assert_close(y_off.mono_yaxs_400, 294.673, "MACSMOOTH_YAXS=0 SFNSMono default");

        printf("PASS %-36s mono_ink=%llu->%llu adv_diff=0\n", "MACSMOOTH_YAXS=1",
               (unsigned long long)y_off.mono_ink_400, (unsigned long long)y_on.mono_ink_400);
    }

    return 0;
}
