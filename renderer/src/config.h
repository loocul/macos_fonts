/* SPDX-License-Identifier: MIT */
#ifndef MACSMOOTH_CONFIG_H
#define MACSMOOTH_CONFIG_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    MACSMOOTH_SYNTH_BOLD_ALLOW = 0,
    MACSMOOTH_SYNTH_BOLD_AUTO = 1,
    MACSMOOTH_SYNTH_BOLD_BLOCK_ALL = 2,
} macsmooth_synth_bold_mode_t;

typedef struct {
    bool enabled;
    int level;
    bool level_explicit;
    int dark_level;
    bool dark_level_explicit;
    double strength;
    double scale_mult;
    bool center_x;
    bool only_hintnone;
    bool opsz_enable;
    bool yaxs_enable;
    double grade;
    double dark_grade;
    double high_contrast_grade;
    bool theme_sync;
    int theme_override;
    int contrast_override;
    macsmooth_synth_bold_mode_t no_synth_bold;
    bool use_cg_dilator;
    bool fir_enable;
    bool vfir_enable;
    bool debug;
    const char **excludes;
    size_t exclude_count;
} macsmooth_config_t;

/** Return the process-wide immutable configuration initialized via pthread_once. */
const macsmooth_config_t *macsmooth_config_get(void);

/** Return true if family_name matches any built-in or user exclusion substring. */
bool macsmooth_family_is_excluded(const macsmooth_config_t *cfg, const char *family_name);

#endif
