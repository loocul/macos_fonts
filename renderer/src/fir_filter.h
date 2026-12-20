/* SPDX-License-Identifier: MIT */
#ifndef MACSMOOTH_FIR_FILTER_H
#define MACSMOOTH_FIR_FILTER_H

#include <stdbool.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_IMAGE_H
#include FT_BBOX_H

typedef struct {
    FT_Error (*FT_Outline_Get_BBox)(FT_Outline *outline, FT_BBox *abbox);
    void (*FT_Outline_Get_CBox)(const FT_Outline *outline, FT_BBox *acbox);
    FT_Error (*FT_Outline_Get_Bitmap)(FT_Library library, FT_Outline *outline,
                                      const FT_Bitmap *abitmap);
    FT_Error (*FT_GlyphSlot_Own_Bitmap)(FT_GlyphSlot slot);
} macsmooth_fir_syms_t;

/**
 * Render slot->outline via 4x oversampled rasterization followed by the macOS
 * CoreGraphics 19-tap `_mKernel` horizontal FIR filter (15 non-zero taps) and
 * optional 16-tap 4x `_vKernel` vertical FIR filter (when vfir_enable is true),
 * then trim empty borders.
 * Returns 0 on success; returns non-zero on unsupported/fallback paths without
 * leaving slot->bitmap in an invalid state.
 */
FT_Error macsmooth_render_fir(FT_GlyphSlot slot, FT_Render_Mode mode, bool vfir_enable,
                              const macsmooth_fir_syms_t *syms);

#endif
