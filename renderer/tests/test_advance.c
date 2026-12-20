/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H

typedef struct {
    uint32_t codepoint;
    uint32_t glyph_id;
    int64_t hori_advance;
    int64_t advance_x;
    int64_t linear_hori_adv;
    uint32_t width;
    uint32_t rows;
    int32_t pitch;
    int32_t left;
    int32_t top;
    uint64_t ink_sum;
    uint64_t fnv_hash;
} glyph_record_t;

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

static int run_dump(const char *font_path, FT_UInt px, const char *mode,
                    FT_ULong cp_start, FT_ULong cp_end, int by_gid) {
    FT_Library lib = NULL;
    if (FT_Init_FreeType(&lib) != 0) return 2;

    FT_Face face = NULL;
    if (FT_New_Face(lib, font_path, 0, &face) != 0) {
        FT_Done_FreeType(lib);
        return 3;
    }

    FT_UInt target_px = px;
    if (FT_HAS_FIXED_SIZES(face) && face->num_fixed_sizes > 0) {
        target_px = (FT_UInt)face->available_sizes[0].height;
        FT_Select_Size(face, 0);
    } else {
        assert(FT_Set_Pixel_Sizes(face, 0, target_px) == 0);
    }

    FT_Int32 flags = FT_LOAD_NO_HINTING | FT_LOAD_RENDER;
    if (FT_HAS_COLOR(face)) flags |= FT_LOAD_COLOR;

    if (strcmp(mode, "ascii") == 0) {
        for (FT_ULong cp = cp_start; cp <= cp_end; cp++) {
            FT_UInt gid = FT_Get_Char_Index(face, cp);
            FT_Error err = by_gid ? FT_Load_Glyph(face, gid, flags) : FT_Load_Char(face, cp, flags);
            if (err != 0) continue;
            uint64_t ink = 0;
            uint64_t h = hash_bitmap(&face->glyph->bitmap, &ink);
            glyph_record_t rec = {
                .codepoint = (uint32_t)cp,
                .glyph_id = gid,
                .hori_advance = (int64_t)face->glyph->metrics.horiAdvance,
                .advance_x = (int64_t)face->glyph->advance.x,
                .linear_hori_adv = (int64_t)face->glyph->linearHoriAdvance,
                .width = face->glyph->bitmap.width,
                .rows = face->glyph->bitmap.rows,
                .pitch = face->glyph->bitmap.pitch,
                .left = face->glyph->bitmap_left,
                .top = face->glyph->bitmap_top,
                .ink_sum = ink,
                .fnv_hash = h,
            };
            fwrite(&rec, sizeof(rec), 1, stdout);
        }
    } else if (strcmp(mode, "pua") == 0) {
        FT_UInt gid = 0;
        FT_ULong cp = FT_Get_Next_Char(face, 0xDFFFUL, &gid);
        int count = 0;
        while (gid != 0 && cp <= 0xF8FFUL && count < 64) {
            FT_Error err = by_gid ? FT_Load_Glyph(face, gid, flags) : FT_Load_Char(face, cp, flags);
            if (err == 0) {
                uint64_t ink = 0;
                uint64_t h = hash_bitmap(&face->glyph->bitmap, &ink);
                glyph_record_t rec = {
                    .codepoint = (uint32_t)cp,
                    .glyph_id = gid,
                    .hori_advance = (int64_t)face->glyph->metrics.horiAdvance,
                    .advance_x = (int64_t)face->glyph->advance.x,
                    .linear_hori_adv = (int64_t)face->glyph->linearHoriAdvance,
                    .width = face->glyph->bitmap.width,
                    .rows = face->glyph->bitmap.rows,
                    .pitch = face->glyph->bitmap.pitch,
                    .left = face->glyph->bitmap_left,
                    .top = face->glyph->bitmap_top,
                    .ink_sum = ink,
                    .fnv_hash = h,
                };
                fwrite(&rec, sizeof(rec), 1, stdout);
                count++;
            }
            cp = FT_Get_Next_Char(face, cp, &gid);
        }
    } else if (strcmp(mode, "first_gids") == 0) {
        FT_UInt limit = (FT_UInt)face->num_glyphs;
        if (limit > 32) limit = 32;
        for (FT_UInt gid = 1; gid < limit; gid++) {
            if (FT_Load_Glyph(face, gid, flags) != 0) continue;
            uint64_t ink = 0;
            uint64_t h = hash_bitmap(&face->glyph->bitmap, &ink);
            glyph_record_t rec = {
                .codepoint = gid,
                .glyph_id = gid,
                .hori_advance = (int64_t)face->glyph->metrics.horiAdvance,
                .advance_x = (int64_t)face->glyph->advance.x,
                .linear_hori_adv = (int64_t)face->glyph->linearHoriAdvance,
                .width = face->glyph->bitmap.width,
                .rows = face->glyph->bitmap.rows,
                .pitch = face->glyph->bitmap.pitch,
                .left = face->glyph->bitmap_left,
                .top = face->glyph->bitmap_top,
                .ink_sum = ink,
                .fnv_hash = h,
            };
            fwrite(&rec, sizeof(rec), 1, stdout);
        }
    }

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

static size_t exec_collect(const char *self_exe, const char *preload, const char *enable,
                           const char *ft_props, const char *font_path, const char *px,
                           const char *mode, const char *by_gid,
                           glyph_record_t *out, size_t cap) {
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
        if (ft_props && *ft_props) setenv("FREETYPE_PROPERTIES", ft_props, 1);
        else unsetenv("FREETYPE_PROPERTIES");
        execl(self_exe, self_exe, "--dump", font_path, px, mode, by_gid, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    size_t total = 0;
    unsigned char *dst = (unsigned char *)out;
    size_t max_bytes = cap * sizeof(glyph_record_t);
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
    assert(total % sizeof(glyph_record_t) == 0);
    return total / sizeof(glyph_record_t);
}

static void check_case(const char *self_exe, const char *lib_path, const char *font_path,
                       const char *label, const char *ft_props, const char *mode,
                       const char *by_gid, int expect_dilated) {
    glyph_record_t off_recs[256];
    glyph_record_t on_recs[256];

    size_t n_off = exec_collect(self_exe, lib_path, "0", ft_props, font_path, "26", mode, by_gid, off_recs, 256);
    size_t n_on = exec_collect(self_exe, lib_path, "1", ft_props, font_path, "26", mode, by_gid, on_recs, 256);
    assert(n_off > 0 && n_off == n_on);

    uint64_t sum_off = 0, sum_on = 0;
    int pixel_diffs = 0;
    for (size_t i = 0; i < n_off; i++) {
        assert(off_recs[i].codepoint == on_recs[i].codepoint);
        if (off_recs[i].hori_advance != on_recs[i].hori_advance ||
            off_recs[i].advance_x != on_recs[i].advance_x ||
            off_recs[i].linear_hori_adv != on_recs[i].linear_hori_adv) {
            fprintf(stderr, "FAIL %s: advance changed on cp=0x%x\n", label, off_recs[i].codepoint);
            abort();
        }
        sum_off += off_recs[i].ink_sum;
        sum_on += on_recs[i].ink_sum;
        if (off_recs[i].fnv_hash != on_recs[i].fnv_hash ||
            off_recs[i].width != on_recs[i].width ||
            off_recs[i].rows != on_recs[i].rows) {
            pixel_diffs++;
        }
    }

    if (expect_dilated) {
        assert(sum_off > 0);
        double pct = 100.0 * ((double)sum_on - (double)sum_off) / (double)sum_off;
        printf("PASS %-36s glyphs=%zu ink_delta=+%.2f%% adv_diff=0\n", label, n_off, pct);
        assert(pct > 3.0);
    } else {
        if (pixel_diffs != 0) {
            fprintf(stderr, "FAIL %s: expected 0 pixel diffs, got %d\n", label, pixel_diffs);
            abort();
        }
        printf("PASS %-36s glyphs=%zu pixel_diffs=0 adv_diff=0\n", label, n_off);
    }
}

int main(int argc, char **argv) {
    if (argc == 6 && strcmp(argv[1], "--dump") == 0) {
        FT_UInt px = (FT_UInt)atoi(argv[3]);
        int by_gid = atoi(argv[5]);
        return run_dump(argv[2], px, argv[4], 0x20, 0x7E, by_gid);
    }

    const char *lib_path = getenv("MACSMOOTH_LIB");
    if (!lib_path || !*lib_path) {
        fprintf(stderr, "MACSMOOTH_LIB must point to libft_macsmooth.so\n");
        return 2;
    }
    const char *root = getenv("MACSMOOTH_FONT_ROOT");
    if (!root || !*root) root = "macos_rootfs";

    char p_sfns[1024], p_ny[1024], p_menlo[1024], p_sfmono[1024], p_emoji[1024], p_last[1024];
    snprintf(p_sfns, sizeof(p_sfns), "%s/System/Library/Fonts/SFNS.ttf", root);
    snprintf(p_ny, sizeof(p_ny), "%s/System/Library/Fonts/NewYork.ttf", root);
    snprintf(p_menlo, sizeof(p_menlo), "%s/System/Library/Fonts/Menlo.ttc", root);
    snprintf(p_sfmono, sizeof(p_sfmono),
             "%s/System/Applications/Utilities/Terminal.app/Contents/Resources/Fonts/SF-Mono-Regular.otf",
             root);
    snprintf(p_emoji, sizeof(p_emoji), "%s/System/Library/Fonts/Apple Color Emoji.ttc", root);
    snprintf(p_last, sizeof(p_last), "%s/System/Library/Fonts/LastResort.otf", root);

    if (access(p_sfns, R_OK) != 0 || access(p_ny, R_OK) != 0 ||
        access(p_menlo, R_OK) != 0 || access(p_sfmono, R_OK) != 0 ||
        access(p_emoji, R_OK) != 0 || access(p_last, R_OK) != 0) {
        printf("SKIP: reference fonts not found under %s\n", root);
        return 77;
    }

    check_case(argv[0], lib_path, p_sfns, "SFNS.ttf (proportional TTF)", NULL, "ascii", "0", 1);
    check_case(argv[0], lib_path, p_ny, "NewYork.ttf (proportional TTF)", NULL, "ascii", "0", 1);
    check_case(argv[0], lib_path, p_menlo, "Menlo.ttc (monospace TTF)", NULL, "ascii", "0", 1);
    check_case(argv[0], lib_path, p_sfmono, "SF-Mono.otf (CFF no-stem-darkening=1)",
               "cff:no-stem-darkening=1", "ascii", "0", 1);
    check_case(argv[0], lib_path, p_sfmono, "SF-Mono.otf (CFF no-stem-darkening=0 skip)",
               "cff:no-stem-darkening=0", "ascii", "0", 0);
    check_case(argv[0], lib_path, p_sfns, "SFNS.ttf PUA via FT_Load_Char", NULL, "pua", "0", 0);
    check_case(argv[0], lib_path, p_sfns, "SFNS.ttf PUA via FT_Load_Glyph", NULL, "pua", "1", 0);
    check_case(argv[0], lib_path, p_emoji, "Apple Color Emoji.ttc", NULL, "first_gids", "1", 0);
    check_case(argv[0], lib_path, p_last, "LastResort.otf", NULL, "first_gids", "1", 0);

    return 0;
}
