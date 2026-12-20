/* SPDX-License-Identifier: MIT */
#ifndef MACSMOOTH_THEME_H
#define MACSMOOTH_THEME_H

#include "config.h"

typedef struct {
    int color_scheme; /* 0 = no-preference, 1 = prefer-dark, 2 = prefer-light */
    int contrast;     /* 0 = normal, 1 = high / increased contrast */
} macsmooth_theme_state_t;

/**
 * Query cached desktop color-scheme & contrast state (lazy XDG Desktop Portal D-Bus
 * client + non-blocking SettingChanged signal poll, unless overridden via config).
 */
macsmooth_theme_state_t macsmooth_theme_get(const macsmooth_config_t *cfg);

/** Resolve effective smoothing level (0..5) from config and active color scheme. */
int macsmooth_theme_effective_level(const macsmooth_config_t *cfg, macsmooth_theme_state_t st);

/** Resolve effective normalized 'GRAD' offset [-1.0, 1.0] from config and theme/contrast. */
double macsmooth_theme_effective_grade(const macsmooth_config_t *cfg, macsmooth_theme_state_t st);

#endif
