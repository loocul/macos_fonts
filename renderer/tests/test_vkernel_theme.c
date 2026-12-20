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

typedef struct {
    uint32_t codepoint;
    int64_t hori_advance;
    int64_t advance_x;
    int64_t linear_hori_adv;
    uint32_t width;
    uint32_t rows;
    int32_t left;
    int32_t top;
    uint8_t pixel_mode;
    uint16_t num_grays;
    uint64_t ink_sum;
    uint64_t fnv_hash;
} bm_rec_t;

typedef struct {
    double grad_sfns;
    double grad_ny;
    int64_t adv_sfns;
    int64_t adv_ny;
} grad_rep_t;

static uint64_t hash_bm(const FT_Bitmap *bm, uint64_t *ink_out) {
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

static int worker_bitmaps(const char *font_path, int px) {
    static const char *k_chars = "HAMBURGERham_-=E0123456789";
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    assert(FT_New_Face(lib, font_path, 0, &face) == 0);
    assert(FT_Set_Pixel_Sizes(face, 0, (FT_UInt)px) == 0);

    for (const char *p = k_chars; *p; p++) {
        FT_UInt gid = FT_Get_Char_Index(face, (FT_ULong)*p);
        assert(gid != 0);
        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        FT_GlyphSlot slot = face->glyph;
        uint64_t ink = 0;
        uint64_t h = hash_bm(&slot->bitmap, &ink);
        bm_rec_t rec = {
            .codepoint = (uint32_t)*p,
            .hori_advance = (int64_t)slot->metrics.horiAdvance,
            .advance_x = (int64_t)slot->advance.x,
            .linear_hori_adv = (int64_t)slot->linearHoriAdvance,
            .width = slot->bitmap.width,
            .rows = slot->bitmap.rows,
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

static int worker_split_check(const char *font_path) {
    static const FT_ULong cps[] = {'_', '-', '=', 'E', 'H', 'e', 'g', 'M'};
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    assert(FT_New_Face(lib, font_path, 0, &face) == 0);
    assert(FT_Set_Pixel_Sizes(face, 0, 26) == 0);

    for (size_t i = 0; i < sizeof(cps) / sizeof(cps[0]); i++) {
        FT_UInt gid = FT_Get_Char_Index(face, cps[i]);
        assert(gid != 0);

        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        uint64_t ink1 = 0;
        uint64_t h1 = hash_bm(&face->glyph->bitmap, &ink1);
        int l1 = face->glyph->bitmap_left;
        int t1 = face->glyph->bitmap_top;
        unsigned int w1 = face->glyph->bitmap.width;
        unsigned int r1 = face->glyph->bitmap.rows;

        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING) == 0);
        assert(face->glyph->format == FT_GLYPH_FORMAT_OUTLINE);
        assert(FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0);
        uint64_t ink2 = 0;
        uint64_t h2 = hash_bm(&face->glyph->bitmap, &ink2);
        assert(w1 == face->glyph->bitmap.width && r1 == face->glyph->bitmap.rows);
        assert(l1 == face->glyph->bitmap_left && t1 == face->glyph->bitmap_top);
        assert(ink1 == ink2 && h1 == h2);
        if (w1 > 0 && r1 > 0) {
            assert(face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY);
            assert(face->glyph->bitmap.num_grays == 256);
        }
    }

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

static double read_grad_coord(FT_Face face) {
    FT_MM_Var *mm = NULL;
    assert(FT_Get_MM_Var(face, &mm) == 0 && mm != NULL);
    FT_UInt idx = mm->num_axis;
    for (FT_UInt i = 0; i < mm->num_axis; i++) {
        if (mm->axis[i].tag == FT_MAKE_TAG('G', 'R', 'A', 'D')) {
            idx = i;
            break;
        }
    }
    assert(idx < mm->num_axis);
    FT_Fixed coords[16] = {0};
    assert(mm->num_axis <= 16);
    assert(FT_Get_Var_Design_Coordinates(face, mm->num_axis, coords) == 0);
    double val = (double)coords[idx] / 65536.0;
    FT_Done_MM_Var(face->glyph->library, mm);
    return val;
}

static int worker_grad_check(const char *sfns_path, const char *ny_path) {
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    FT_Face f_sfns = NULL, f_ny = NULL;
    assert(FT_New_Face(lib, sfns_path, 0, &f_sfns) == 0);
    assert(FT_New_Face(lib, ny_path, 0, &f_ny) == 0);

    assert(FT_Set_Char_Size(f_sfns, 0, 14 * 64, 192, 192) == 0);
    assert(FT_Set_Char_Size(f_ny, 0, 14 * 64, 192, 192) == 0);

    assert(FT_Load_Char(f_sfns, 'H', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    assert(FT_Load_Char(f_ny, 'H', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);

    grad_rep_t rep = {
        .grad_sfns = read_grad_coord(f_sfns),
        .grad_ny = read_grad_coord(f_ny),
        .adv_sfns = (int64_t)f_sfns->glyph->metrics.horiAdvance,
        .adv_ny = (int64_t)f_ny->glyph->metrics.horiAdvance,
    };
    fwrite(&rep, sizeof(rep), 1, stdout);

    FT_Done_Face(f_ny);
    FT_Done_Face(f_sfns);
    FT_Done_FreeType(lib);
    return 0;
}

static int worker_portal_and_fork(const char *font_path) {
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);
    FT_Face face = NULL;
    assert(FT_New_Face(lib, font_path, 0, &face) == 0);
    assert(FT_Set_Char_Size(face, 0, 12 * 64, 192, 192) == 0);
    assert(FT_Load_Char(face, 'A', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    assert(face->glyph->bitmap.width > 0);

    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        /* Child uses its own FreeType instance after fork() while sharing preloaded library state. */
        FT_Library clib = NULL;
        assert(FT_Init_FreeType(&clib) == 0);
        FT_Face cface = NULL;
        assert(FT_New_Face(clib, font_path, 0, &cface) == 0);
        assert(FT_Set_Pixel_Sizes(cface, 0, 26) == 0);
        assert(FT_Load_Char(cface, 'M', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        assert(cface->glyph->bitmap.width > 0);
        FT_Done_Face(cface);
        FT_Done_FreeType(clib);
        _exit(0);
    }

    int st = 0;
    assert(waitpid(pid, &st, 0) == pid);
    assert(WIFEXITED(st) && WEXITSTATUS(st) == 0);

    assert(FT_Load_Char(face, 'Z', FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

typedef struct {
    const char *enable;
    const char *fir;
    const char *vfir;
    const char *theme_sync;
    const char *theme;
    const char *contrast;
    const char *level;
    const char *dark_level;
    const char *high_contrast_grade;
    const char *dbus_addr;
} env_opts_t;

static void set_or_unset(const char *k, const char *v) {
    if (v) setenv(k, v, 1);
    else unsetenv(k);
}

static size_t spawn_worker(const char *self, const char *lib_path, const char *mode,
                           const char *arg1, const char *arg2, const env_opts_t *opts,
                           void *out, size_t max_bytes) {
    int fds[2];
    assert(pipe(fds) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDOUT_FILENO);
        close(fds[1]);
        setenv("LD_PRELOAD", lib_path, 1);
        setenv("FREETYPE_PROPERTIES", "cff:no-stem-darkening=1", 1);
        set_or_unset("MACSMOOTH_ENABLE", opts->enable ? opts->enable : "1");
        setenv("MACSMOOTH_OPSZ", "0", 1);
        set_or_unset("MACSMOOTH_FIR", opts->fir);
        set_or_unset("MACSMOOTH_VFIR", opts->vfir);
        set_or_unset("MACSMOOTH_THEME_SYNC", opts->theme_sync);
        set_or_unset("MACSMOOTH_THEME", opts->theme);
        set_or_unset("MACSMOOTH_CONTRAST", opts->contrast);
        set_or_unset("MACSMOOTH_LEVEL", opts->level);
        set_or_unset("MACSMOOTH_DARK_LEVEL", opts->dark_level);
        set_or_unset("MACSMOOTH_HIGH_CONTRAST_GRADE", opts->high_contrast_grade);
        if (opts->dbus_addr) setenv("DBUS_SESSION_BUS_ADDRESS", opts->dbus_addr, 1);
        if (arg2) execl(self, self, mode, arg1, arg2, (char *)NULL);
        else execl(self, self, mode, arg1, (char *)NULL);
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

static uint64_t sum_ink(const bm_rec_t *recs, size_t n) {
    uint64_t s = 0;
    for (size_t i = 0; i < n; i++) s += recs[i].ink_sum;
    return s;
}

int main(int argc, char **argv) {
    if (argc == 4 && strcmp(argv[1], "--bitmaps") == 0) {
        return worker_bitmaps(argv[2], atoi(argv[3]));
    }
    if (argc == 3 && strcmp(argv[1], "--split") == 0) {
        return worker_split_check(argv[2]);
    }
    if (argc == 4 && strcmp(argv[1], "--grad") == 0) {
        return worker_grad_check(argv[2], argv[3]);
    }
    if (argc == 3 && strcmp(argv[1], "--portal") == 0) {
        return worker_portal_and_fork(argv[2]);
    }

    const char *lib_path = getenv("MACSMOOTH_LIB");
    if (!lib_path || !*lib_path) {
        fprintf(stderr, "MACSMOOTH_LIB must point to libft_macsmooth.so\n");
        return 2;
    }
    const char *root = getenv("MACSMOOTH_FONT_ROOT");
    if (!root || !*root) root = "macos_rootfs";

    char p_sfns[1024], p_ny[1024], p_menlo[1024];
    snprintf(p_sfns, sizeof(p_sfns), "%s/System/Library/Fonts/SFNS.ttf", root);
    snprintf(p_ny, sizeof(p_ny), "%s/System/Library/Fonts/NewYork.ttf", root);
    snprintf(p_menlo, sizeof(p_menlo), "%s/System/Library/Fonts/Menlo.ttc", root);

    if (access(p_sfns, R_OK) != 0 || access(p_ny, R_OK) != 0 || access(p_menlo, R_OK) != 0) {
        printf("SKIP: reference fonts not found under %s\n", root);
        return 77;
    }

    /* 1. Verify _vKernel (MACSMOOTH_VFIR=1) vs horizontal-only (MACSMOOTH_VFIR=0) on SFNS.ttf & Menlo.ttc */
    const char *fonts[2] = {p_sfns, p_menlo};
    const char *flabels[2] = {"SFNS.ttf", "Menlo.ttc"};
    const char *pxs[2] = {"20", "26"};
    for (int fi = 0; fi < 2; fi++) {
        for (int pi = 0; pi < 2; pi++) {
            bm_rec_t off[32], hfir[32], vfir[32];
            env_opts_t e_off = {.enable = "0", .theme_sync = "0", .theme = "light", .contrast = "normal"};
            env_opts_t e_hf = {.enable = "1", .fir = "1", .vfir = "0", .theme_sync = "0", .theme = "light", .contrast = "normal"};
            env_opts_t e_vf = {.enable = "1", .fir = "1", .vfir = "1", .theme_sync = "0", .theme = "light", .contrast = "normal"};
            size_t n1 = spawn_worker(argv[0], lib_path, "--bitmaps", fonts[fi], pxs[pi], &e_off, off, sizeof(off));
            size_t n2 = spawn_worker(argv[0], lib_path, "--bitmaps", fonts[fi], pxs[pi], &e_hf, hfir, sizeof(hfir));
            size_t n3 = spawn_worker(argv[0], lib_path, "--bitmaps", fonts[fi], pxs[pi], &e_vf, vfir, sizeof(vfir));
            assert(n1 > 0 && n1 == n2 && n1 == n3);
            size_t cnt = n1 / sizeof(bm_rec_t);

            int diffs = 0;
            for (size_t i = 0; i < cnt; i++) {
                assert(vfir[i].hori_advance == off[i].hori_advance);
                assert(vfir[i].advance_x == off[i].advance_x);
                assert(vfir[i].linear_hori_adv == off[i].linear_hori_adv);
                if (vfir[i].width > 0 && vfir[i].rows > 0) {
                    assert(vfir[i].pixel_mode == FT_PIXEL_MODE_GRAY);
                    assert(vfir[i].num_grays == 256);
                }
                if (vfir[i].fnv_hash != hfir[i].fnv_hash) diffs++;
            }
            assert(diffs > 0);

            uint64_t ink_hf = sum_ink(hfir, cnt);
            uint64_t ink_vf = sum_ink(vfir, cnt);
            double shift_pct = 100.0 * ((double)ink_vf - (double)ink_hf) / (double)ink_hf;
            assert(fabs(shift_pct) < 12.0);
            printf("PASS vkernel %-10s %spx diffs=%d/%zu ink_shift=%+.2f%%\n",
                   flabels[fi], pxs[pi], diffs, cnt, shift_pct);
        }
        env_opts_t e_vf_split = {.enable = "1", .fir = "1", .vfir = "1", .theme_sync = "0", .theme = "light", .contrast = "normal"};
        spawn_worker(argv[0], lib_path, "--split", fonts[fi], NULL, &e_vf_split, NULL, 0);
    }

    /* 2. Verify Light vs Dark polarity dilation levels */
    bm_rec_t r_off[32], r_light[32], r_dark[32], r_dark_subtle[32], r_dark_zero[32], r_dark_exp3[32];
    env_opts_t eo_off = {.enable = "0", .theme_sync = "0"};
    env_opts_t eo_light = {.theme_sync = "0", .theme = "light", .contrast = "normal"};
    env_opts_t eo_dark = {.theme_sync = "0", .theme = "dark", .contrast = "normal"};
    env_opts_t eo_dark_sub = {.theme_sync = "0", .theme = "dark", .dark_level = "subtle", .contrast = "normal"};
    env_opts_t eo_dark_0 = {.theme_sync = "0", .theme = "dark", .dark_level = "0", .contrast = "normal"};
    env_opts_t eo_dark_l3 = {.theme_sync = "0", .theme = "dark", .level = "3", .contrast = "normal"};

    size_t sz = spawn_worker(argv[0], lib_path, "--bitmaps", p_sfns, "16", &eo_off, r_off, sizeof(r_off));
    assert(spawn_worker(argv[0], lib_path, "--bitmaps", p_sfns, "16", &eo_light, r_light, sizeof(r_light)) == sz);
    assert(spawn_worker(argv[0], lib_path, "--bitmaps", p_sfns, "16", &eo_dark, r_dark, sizeof(r_dark)) == sz);
    assert(spawn_worker(argv[0], lib_path, "--bitmaps", p_sfns, "16", &eo_dark_sub, r_dark_subtle, sizeof(r_dark_subtle)) == sz);
    assert(spawn_worker(argv[0], lib_path, "--bitmaps", p_sfns, "16", &eo_dark_0, r_dark_zero, sizeof(r_dark_zero)) == sz);
    assert(spawn_worker(argv[0], lib_path, "--bitmaps", p_sfns, "16", &eo_dark_l3, r_dark_exp3, sizeof(r_dark_exp3)) == sz);
    size_t cnt = sz / sizeof(bm_rec_t);

    uint64_t ink_off = sum_ink(r_off, cnt);
    uint64_t ink_light = sum_ink(r_light, cnt);
    uint64_t ink_dark = sum_ink(r_dark, cnt);
    uint64_t ink_sub = sum_ink(r_dark_subtle, cnt);
    uint64_t ink_d0 = sum_ink(r_dark_zero, cnt);
    uint64_t ink_l3 = sum_ink(r_dark_exp3, cnt);

    assert(ink_l3 > ink_light);
    assert(ink_light > ink_dark);
    assert(ink_dark > ink_sub);
    assert(ink_sub > ink_off);
    assert(ink_d0 == ink_off);
    for (size_t i = 0; i < cnt; i++) {
        assert(r_dark_zero[i].fnv_hash == r_off[i].fnv_hash);
    }
    printf("PASS polarity levels off=%llu dark0=%llu subtle=%llu dark=%llu light=%llu exp3=%llu\n",
           (unsigned long long)ink_off, (unsigned long long)ink_d0,
           (unsigned long long)ink_sub, (unsigned long long)ink_dark,
           (unsigned long long)ink_light, (unsigned long long)ink_l3);

    /* 3. Verify High Contrast automatic 'GRAD' boost */
    grad_rep_t g_norm = {0}, g_high = {0};
    env_opts_t eg_norm = {.theme_sync = "0", .theme = "dark", .contrast = "normal"};
    env_opts_t eg_high = {.theme_sync = "0", .theme = "dark", .contrast = "high"};
    assert(spawn_worker(argv[0], lib_path, "--grad", p_sfns, p_ny, &eg_norm, &g_norm, sizeof(g_norm)) == sizeof(g_norm));
    assert(spawn_worker(argv[0], lib_path, "--grad", p_sfns, p_ny, &eg_high, &g_high, sizeof(g_high)) == sizeof(g_high));
    assert(fabs(g_norm.grad_sfns - 400.0) < 0.1);
    assert(fabs(g_norm.grad_ny - 0.0) < 0.01);
    assert(fabs(g_high.grad_sfns - 550.0) < 0.1);
    assert(fabs(g_high.grad_ny - 0.25) < 0.01);
    assert(g_high.adv_sfns == g_norm.adv_sfns);
    assert(g_high.adv_ny == g_norm.adv_ny);
    printf("PASS contrast GRAD SFNS=%.1f->%.1f NY=%.2f->%.2f (adv diff=0)\n",
           g_norm.grad_sfns, g_high.grad_sfns, g_norm.grad_ny, g_high.grad_ny);

    /* 4. Live XDG Portal D-Bus query, broken-bus graceful fallback, and fork() safety */
    env_opts_t ep_live = {.theme_sync = "1", .theme = "auto", .contrast = "auto"};
    env_opts_t ep_bad = {.theme_sync = "1", .theme = "auto", .contrast = "auto",
                         .dbus_addr = "unix:path=/nonexistent/macsmooth_test_bus"};
    spawn_worker(argv[0], lib_path, "--portal", p_sfns, NULL, &ep_live, NULL, 0);
    spawn_worker(argv[0], lib_path, "--portal", p_sfns, NULL, &ep_bad, NULL, 0);
    printf("PASS portal live + fallback + fork() safety OK\n");
    return 0;
}
