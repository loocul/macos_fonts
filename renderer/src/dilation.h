/* SPDX-License-Identifier: MIT */
#ifndef MACSMOOTH_DILATION_H
#define MACSMOOTH_DILATION_H

#include <ft2build.h>
#include FT_FREETYPE_H

#include "config.h"

typedef struct {
    FT_Pos x_strength; /* Total horizontal dilation in 26.6 fixed-point (2 * dx * 64). */
    FT_Pos y_strength; /* Total vertical dilation in 26.6 fixed-point (2 * dy * 64). */
    double dx_px;      /* Per-side horizontal half-dilation in physical pixels. */
    double dy_px;      /* Per-side vertical half-dilation in physical pixels. */
} macsmooth_dilation_t;

/* Bypass bitmap dilation and FIR filtering above 1024 px L1 transform span. */
#define MACSMOOTH_MAX_BITMAP_SPAN_PX 1024.0

/** Compute outline dilation strengths using an explicit level (0..5) and config. */
macsmooth_dilation_t macsmooth_compute_dilation_level(double ppem, int level,
                                                      const macsmooth_config_t *cfg);

/** Compute outline dilation strengths from physical pixel size and config. */
macsmooth_dilation_t macsmooth_compute_dilation(double ppem, const macsmooth_config_t *cfg);

#endif
