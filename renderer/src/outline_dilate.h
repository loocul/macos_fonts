/* SPDX-License-Identifier: MIT */
#ifndef MACSMOOTH_OUTLINE_DILATE_H
#define MACSMOOTH_OUTLINE_DILATE_H

#include <stdbool.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_IMAGE_H
#include FT_BBOX_H

#include "filter.h"

typedef struct {
    FT_Error (*FT_Outline_Decompose)(FT_Outline *outline,
                                     const FT_Outline_Funcs *func_interface,
                                     void *user);
    FT_Error (*FT_Outline_Get_BBox)(FT_Outline *outline, FT_BBox *abbox);
    void (*FT_Outline_Get_CBox)(const FT_Outline *outline, FT_BBox *acbox);
} macsmooth_outline_syms_t;

/**
 * Dilate outline in-place using orientation normalization, monotonic
 * cubic/quadratic extrema splitting, quadrant-shifted segment offsets, and
 * miter-capped/bevel join resolution.
 * Backing storage is owned by buf (never sets FT_OUTLINE_OWNER).
 * Returns true on success; returns false without mutating *outline on fallback.
 */
bool macsmooth_outline_dilate_cg(FT_Outline *outline,
                                 macsmooth_outline_buf_t *buf,
                                 double dx_px, double dy_px,
                                 bool center_x,
                                 const macsmooth_outline_syms_t *syms);

#endif
