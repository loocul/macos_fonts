/* SPDX-License-Identifier: MIT */
#include "dilation.h"

#include <math.h>

typedef struct {
    double cx;
    double cy;
} dilation_coeff_t;

/* Verified macOS 27 (26B7131) CoreGraphics _CGFontGetDefaultDilationParameters (0x182124948). */
static const dilation_coeff_t k_level_coeffs[6] = {
    [0] = { 0.0,      0.0      }, /* Off / 0x10 (AppKit Emphasized) */
    [1] = { 0.007986, 0.010043 }, /* Light / 0x20 (AppleFontSmoothing = 1) */
    [2] = { 0.012100, 0.015125 }, /* Medium / 0x30 (AppleFontSmoothing = 2, Light default) */
    [3] = { 0.016940, 0.020570 }, /* Strong / 0x40 (AppleFontSmoothing = 3) */
    [4] = { 0.001250, 0.001800 }, /* Subtle / 0x50 (AppKit fontDilationStyle == 2) */
    [5] = { 0.010043, 0.012584 }, /* Grayscale Medium / 0x100 (CoreUI simplified AA) */
};

static const double k_half_dilation_cap_px = 0.30000001192092896; /* (double)0.3f */

macsmooth_dilation_t macsmooth_compute_dilation_level(double ppem, int level,
                                                      const macsmooth_config_t *cfg) {
    macsmooth_dilation_t out = {0, 0, 0.0, 0.0};
    if (!cfg || !cfg->enabled || level <= 0 ||
        !isfinite(ppem) || !(ppem > 0.0) ||
        !isfinite(cfg->strength) || !(cfg->strength > 0.0) ||
        !isfinite(cfg->scale_mult) || !(cfg->scale_mult > 0.0)) {
        return out;
    }

    int lvl = level;
    if (lvl > 5) lvl = 5;

    double eff_px = ppem * cfg->scale_mult;
    double dx = fmin(k_level_coeffs[lvl].cx * eff_px, k_half_dilation_cap_px) * cfg->strength;
    double dy = fmin(k_level_coeffs[lvl].cy * eff_px, k_half_dilation_cap_px) * cfg->strength;

    if (dx > 1.2) dx = 1.2;
    if (dy > 1.2) dy = 1.2;

    out.dx_px = dx;
    out.dy_px = dy;
    out.x_strength = (FT_Pos)llround(2.0 * dx * 64.0);
    out.y_strength = (FT_Pos)llround(2.0 * dy * 64.0);
    return out;
}

macsmooth_dilation_t macsmooth_compute_dilation(double ppem, const macsmooth_config_t *cfg) {
    return macsmooth_compute_dilation_level(ppem, cfg ? cfg->level : 0, cfg);
}
