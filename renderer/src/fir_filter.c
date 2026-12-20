/* SPDX-License-Identifier: MIT */
#include "fir_filter.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define FIR_MAX_DIM 4096
#define VFIR_MAX_DIM 1024
#define FIR_COORD_LIMIT (1000000LL * 64LL)

/* Non-zero taps (d = -7..+7) of macOS 27 CoreGraphics _mKernel (0x1823f2744), sum = 1021. */
static const int16_t k_mkernel_nz[15] = {
    2, -9, -31, -32, 26, 137, 258, 319, 258, 137, 26, -32, -31, -9, 2
};

/* Exact 16-tap 4x vertical impulse kernel derived from macOS 27 _vKernel (0x1823f0f60), sum = 1024. */
static const int16_t k_vkernel_4x[16] = {
    2, -2, -20, -35, -10, 75, 196, 295, 299, 203, 82, -6, -35, -21, -3, 2
};

static int64_t floor_div64(int64_t x) {
    if (x >= 0) return x / 64;
    return -((-x + 63) / 64);
}

static int64_t ceil_div64(int64_t x) {
    if (x >= 0) return (x + 63) / 64;
    return -((-x) / 64);
}

FT_Error macsmooth_render_fir(FT_GlyphSlot slot, FT_Render_Mode mode, bool vfir_enable,
                              const macsmooth_fir_syms_t *syms) {
    if (!slot || !slot->library || !syms || !syms->FT_Outline_Get_Bitmap ||
        !syms->FT_GlyphSlot_Own_Bitmap) {
        return FT_Err_Invalid_Argument;
    }
    if (slot->format != FT_GLYPH_FORMAT_OUTLINE ||
        slot->outline.n_points <= 0 || slot->outline.n_contours <= 0) {
        return FT_Err_Invalid_Glyph_Format;
    }
    if (mode != FT_RENDER_MODE_NORMAL && mode != FT_RENDER_MODE_LIGHT) {
        return FT_Err_Cannot_Render_Glyph;
    }
    if (slot->bitmap.buffer != NULL) {
        return FT_Err_Invalid_Argument;
    }

    FT_BBox bbox;
    if (syms->FT_Outline_Get_BBox) {
        if (syms->FT_Outline_Get_BBox(&slot->outline, &bbox) != 0) {
            return FT_Err_Invalid_Outline;
        }
    } else if (syms->FT_Outline_Get_CBox) {
        syms->FT_Outline_Get_CBox(&slot->outline, &bbox);
    } else {
        return FT_Err_Unimplemented_Feature;
    }

    if (bbox.xMin < -FIR_COORD_LIMIT || bbox.xMax > FIR_COORD_LIMIT ||
        bbox.yMin < -FIR_COORD_LIMIT || bbox.yMax > FIR_COORD_LIMIT) {
        return FT_Err_Cannot_Render_Glyph;
    }

    int64_t x_min64 = floor_div64((int64_t)bbox.xMin);
    int64_t x_max64 = ceil_div64((int64_t)bbox.xMax);
    int64_t y_min64 = floor_div64((int64_t)bbox.yMin);
    int64_t y_max64 = ceil_div64((int64_t)bbox.yMax);

    int64_t base_w64 = x_max64 - x_min64;
    int64_t base_h64 = y_max64 - y_min64;
    if (base_w64 <= 0 || base_h64 <= 0 || base_w64 > FIR_MAX_DIM || base_h64 > FIR_MAX_DIM) {
        return FT_Err_Cannot_Render_Glyph;
    }

    int x_min = (int)x_min64;
    int y_max = (int)y_max64;
    int base_w = (int)base_w64;
    int base_h = (int)base_h64;

    bool do_vfir = vfir_enable && (base_w <= VFIR_MAX_DIM) && (base_h <= VFIR_MAX_DIM);
    int hi_w = base_w * 4 + 1;
    int hi_h = do_vfir ? (base_h * 4) : base_h;

    size_t n_pts = (size_t)slot->outline.n_points;
    const int64_t x_off = x_min64 * 64;
    const int64_t y_off = y_min64 * 64;
    for (size_t i = 0; i < n_pts; i++) {
        int64_t px = (int64_t)slot->outline.points[i].x;
        int64_t py = (int64_t)slot->outline.points[i].y;
        if (px < -FIR_COORD_LIMIT || px > FIR_COORD_LIMIT ||
            py < -FIR_COORD_LIMIT || py > FIR_COORD_LIMIT) {
            return FT_Err_Cannot_Render_Glyph;
        }
    }

    FT_Vector stack_pts[512];
    FT_Vector *hi_pts = stack_pts;
    if (n_pts > 512) {
        hi_pts = (FT_Vector *)malloc(n_pts * sizeof(FT_Vector));
        if (!hi_pts) return FT_Err_Out_Of_Memory;
    }

    for (size_t i = 0; i < n_pts; i++) {
        int64_t dx = (int64_t)slot->outline.points[i].x - x_off;
        int64_t dy = (int64_t)slot->outline.points[i].y - y_off;
        hi_pts[i].x = (FT_Pos)(dx * 4 + 32);
        hi_pts[i].y = (FT_Pos)(do_vfir ? (dy * 4) : dy);
    }

    FT_Outline hi_outline = slot->outline;
    hi_outline.points = hi_pts;
    hi_outline.flags &= ~FT_OUTLINE_OWNER;

    unsigned char *hi_buf = (unsigned char *)calloc((size_t)hi_h * (size_t)hi_w, 1);
    if (!hi_buf) {
        if (hi_pts != stack_pts) free(hi_pts);
        return FT_Err_Out_Of_Memory;
    }

    FT_Bitmap hi_bm;
    memset(&hi_bm, 0, sizeof(hi_bm));
    hi_bm.rows = (unsigned int)hi_h;
    hi_bm.width = (unsigned int)hi_w;
    hi_bm.pitch = hi_w;
    hi_bm.buffer = hi_buf;
    hi_bm.num_grays = 256;
    hi_bm.pixel_mode = FT_PIXEL_MODE_GRAY;

    FT_Error err = syms->FT_Outline_Get_Bitmap(slot->library, &hi_outline, &hi_bm);
    if (hi_pts != stack_pts) free(hi_pts);
    if (err != 0) {
        free(hi_buf);
        return err;
    }

    int out_x_min = x_min - 1;
    int out_y_top = do_vfir ? (y_max + 1) : y_max;
    int out_w = base_w + 2;
    int out_h = do_vfir ? (base_h + 2) : base_h;
    unsigned char *raw_out = (unsigned char *)calloc((size_t)out_h * (size_t)out_w, 1);
    if (!raw_out) {
        free(hi_buf);
        return FT_Err_Out_Of_Memory;
    }

    int left_trim = out_w;
    int right_trim = -1;
    int top_trim = out_h;
    int bot_trim = -1;

    if (do_vfir) {
        int32_t *mid = (int32_t *)malloc((size_t)hi_h * (size_t)out_w * sizeof(int32_t));
        if (!mid) {
            free(raw_out);
            free(hi_buf);
            return FT_Err_Out_Of_Memory;
        }
        for (int sr = 0; sr < hi_h; sr++) {
            const unsigned char *src_row = hi_buf + (size_t)sr * (size_t)hi_w;
            int32_t *mid_row = mid + (size_t)sr * (size_t)out_w;
            for (int ox = 0; ox < out_w; ox++) {
                int c = 4 * (ox - 1) + 2;
                int32_t acc = 0;
                for (int d = -7; d <= 7; d++) {
                    int idx = c + d;
                    if (idx >= 0 && idx < hi_w) {
                        acc += (int32_t)src_row[idx] * (int32_t)k_mkernel_nz[d + 7];
                    }
                }
                mid_row[ox] = acc;
            }
        }
        free(hi_buf);

        const int64_t denom = 1021LL * 1024LL;
        const int64_t bias = 457408LL; /* 0.4375 * denom */
        for (int r = 0; r < out_h; r++) {
            unsigned char *dst_row = raw_out + (size_t)r * (size_t)out_w;
            int base_sr = 4 * (r - 1) - 6;
            for (int ox = 0; ox < out_w; ox++) {
                int64_t acc_v = 0;
                for (int k = 0; k < 16; k++) {
                    int sr = base_sr + k;
                    if (sr >= 0 && sr < hi_h) {
                        acc_v += (int64_t)mid[(size_t)sr * (size_t)out_w + (size_t)ox] *
                                 (int64_t)k_vkernel_4x[k];
                    }
                }
                int val = (acc_v <= -bias) ? 0 : (int)((acc_v + bias) / denom);
                if (val > 255) val = 255;
                if (val > 0) {
                    dst_row[ox] = (unsigned char)val;
                    if (ox < left_trim) left_trim = ox;
                    if (ox > right_trim) right_trim = ox;
                    if (r < top_trim) top_trim = r;
                    if (r > bot_trim) bot_trim = r;
                }
            }
        }
        free(mid);
    } else {
        for (int r = 0; r < out_h; r++) {
            const unsigned char *src_row = hi_buf + (size_t)r * (size_t)hi_w;
            unsigned char *dst_row = raw_out + (size_t)r * (size_t)out_w;
            for (int ox = 0; ox < out_w; ox++) {
                int c = 4 * (ox - 1) + 2;
                int acc = 0;
                for (int d = -7; d <= 7; d++) {
                    int idx = c + d;
                    if (idx >= 0 && idx < hi_w) {
                        acc += (int)src_row[idx] * (int)k_mkernel_nz[d + 7];
                    }
                }
                int val = (acc <= -447) ? 0 : (acc + 447) / 1021;
                if (val > 255) val = 255;
                if (val > 0) {
                    dst_row[ox] = (unsigned char)val;
                    if (ox < left_trim) left_trim = ox;
                    if (ox > right_trim) right_trim = ox;
                    if (r < top_trim) top_trim = r;
                    if (r > bot_trim) bot_trim = r;
                }
            }
        }
        free(hi_buf);
    }

    if (right_trim < left_trim || bot_trim < top_trim) {
        free(raw_out);
        memset(&slot->bitmap, 0, sizeof(slot->bitmap));
        slot->bitmap.num_grays = 256;
        slot->bitmap.pixel_mode = FT_PIXEL_MODE_GRAY;
        slot->format = FT_GLYPH_FORMAT_BITMAP;
        slot->bitmap_left = 0;
        slot->bitmap_top = 0;
        return 0;
    }

    int trim_w = right_trim - left_trim + 1;
    int trim_h = bot_trim - top_trim + 1;
    unsigned char *trim_buf = (unsigned char *)malloc((size_t)trim_h * (size_t)trim_w);
    if (!trim_buf) {
        free(raw_out);
        return FT_Err_Out_Of_Memory;
    }

    for (int r = 0; r < trim_h; r++) {
        memcpy(trim_buf + (size_t)r * (size_t)trim_w,
               raw_out + (size_t)(top_trim + r) * (size_t)out_w + (size_t)left_trim,
               (size_t)trim_w);
    }
    free(raw_out);

    FT_Bitmap tmp_bm;
    memset(&tmp_bm, 0, sizeof(tmp_bm));
    tmp_bm.rows = (unsigned int)trim_h;
    tmp_bm.width = (unsigned int)trim_w;
    tmp_bm.pitch = trim_w;
    tmp_bm.buffer = trim_buf;
    tmp_bm.num_grays = 256;
    tmp_bm.pixel_mode = FT_PIXEL_MODE_GRAY;

    /* FT_GlyphSlot_Own_Bitmap returns early unless format == FT_GLYPH_FORMAT_BITMAP. */
    slot->bitmap = tmp_bm;
    slot->format = FT_GLYPH_FORMAT_BITMAP;
    err = syms->FT_GlyphSlot_Own_Bitmap(slot);
    if (err == 0 && slot->bitmap.buffer == trim_buf) {
        err = FT_Err_Invalid_Argument;
    }
    free(trim_buf);

    if (err != 0) {
        memset(&slot->bitmap, 0, sizeof(slot->bitmap));
        slot->format = FT_GLYPH_FORMAT_OUTLINE;
        return err;
    }

    slot->bitmap_left = out_x_min + left_trim;
    slot->bitmap_top = out_y_top - top_trim;
    return 0;
}
