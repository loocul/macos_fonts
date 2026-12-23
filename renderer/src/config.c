/* SPDX-License-Identifier: MIT */
#include "config.h"

#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>

static const char *get_env_safe(const char *name) {
    return secure_getenv(name);
}

static const char *k_builtin_excludes[] = {
    "LastResort",
    "Codicon",
    "FontAwesome",
    "Font Awesome",
    "icomoon",
    "Material Icons",
    "Material Symbols",
    "Symbols Nerd Font",
    "Nerd Font Symbols",
    "Powerline",
    "Octicons",
    "Weather Icons",
    "Feather",
    "Segoe Fluent",
    "Segoe MDL2",
    "Wingdings",
    "Webdings",
    "Symbola",
    "Apple Symbols",
    "Emoji",
};

static macsmooth_config_t g_cfg;
static pthread_once_t g_cfg_once = PTHREAD_ONCE_INIT;

static bool parse_bool_env(const char *name, bool default_val) {
    const char *v = get_env_safe(name);
    if (!v || !*v) return default_val;
    if (strcmp(v, "0") == 0 || strcasecmp(v, "false") == 0 || strcasecmp(v, "no") == 0 ||
        strcasecmp(v, "off") == 0) {
        return false;
    }
    if (strcmp(v, "1") == 0 || strcasecmp(v, "true") == 0 || strcasecmp(v, "yes") == 0 ||
        strcasecmp(v, "on") == 0) {
        return true;
    }
    return default_val;
}

static macsmooth_synth_bold_mode_t parse_synth_bold_env(const char *name,
                                                        macsmooth_synth_bold_mode_t default_val) {
    const char *v = get_env_safe(name);
    if (!v || !*v) return default_val;
    if (strcasecmp(v, "auto") == 0 || strcasecmp(v, "var") == 0) {
        return MACSMOOTH_SYNTH_BOLD_AUTO;
    }
    if (strcmp(v, "1") == 0 || strcasecmp(v, "all") == 0 || strcasecmp(v, "true") == 0 ||
        strcasecmp(v, "on") == 0 || strcasecmp(v, "yes") == 0) {
        return MACSMOOTH_SYNTH_BOLD_BLOCK_ALL;
    }
    if (strcmp(v, "0") == 0 || strcasecmp(v, "off") == 0 || strcasecmp(v, "false") == 0 ||
        strcasecmp(v, "no") == 0 || strcasecmp(v, "allow") == 0) {
        return MACSMOOTH_SYNTH_BOLD_ALLOW;
    }
    return default_val;
}

static bool parse_dilator_env(const char *name, bool default_cg) {
    const char *v = get_env_safe(name);
    if (!v || !*v) return default_cg;
    if (strcasecmp(v, "ft") == 0 || strcasecmp(v, "embolden") == 0 || strcmp(v, "0") == 0) {
        return false;
    }
    if (strcasecmp(v, "cg") == 0 || strcasecmp(v, "monotonic") == 0 || strcmp(v, "1") == 0) {
        return true;
    }
    return default_cg;
}

static int parse_level_env(const char *name, int default_val, bool *is_explicit) {
    const char *v = get_env_safe(name);
    if (!v || !*v) {
        if (is_explicit) *is_explicit = false;
        return default_val;
    }
    if (is_explicit) *is_explicit = true;
    if (strcasecmp(v, "auto") == 0) {
        if (is_explicit) *is_explicit = false;
        return default_val;
    }
    if (strcasecmp(v, "none") == 0 || strcasecmp(v, "off") == 0) return 0;
    if (strcasecmp(v, "light") == 0) return 1;
    if (strcasecmp(v, "medium") == 0 || strcasecmp(v, "med") == 0) return 2;
    if (strcasecmp(v, "strong") == 0) return 3;
    if (strcasecmp(v, "subtle") == 0 || strcasecmp(v, "thin") == 0) return 4;
    if (strcasecmp(v, "gray") == 0 || strcasecmp(v, "grey") == 0 || strcasecmp(v, "coreui") == 0) {
        return 5;
    }
    char *end = NULL;
    long parsed = strtol(v, &end, 10);
    if (end == v || *end != '\0') {
        if (is_explicit) *is_explicit = false;
        return default_val;
    }
    if (parsed < 0) return 0;
    if (parsed > 5) return 5;
    return (int)parsed;
}

static int parse_theme_env(const char *name) {
    const char *v = get_env_safe(name);
    if (!v || !*v || strcasecmp(v, "auto") == 0) return -1;
    if (strcasecmp(v, "dark") == 0 || strcmp(v, "1") == 0) return 1;
    if (strcasecmp(v, "light") == 0 || strcmp(v, "0") == 0 || strcmp(v, "2") == 0) return 2;
    return -1;
}

static int parse_contrast_env(const char *name) {
    const char *v = get_env_safe(name);
    if (!v || !*v || strcasecmp(v, "auto") == 0) return -1;
    if (strcasecmp(v, "normal") == 0 || strcmp(v, "0") == 0 || strcasecmp(v, "off") == 0) return 0;
    if (strcasecmp(v, "high") == 0 || strcasecmp(v, "increased") == 0 || strcmp(v, "1") == 0) {
        return 1;
    }
    return -1;
}

static double parse_double_clamped(const char *name, double default_val, double min_v, double max_v) {
    const char *v = get_env_safe(name);
    if (!v || !*v) return default_val;
    if (strcasecmp(v, "auto") == 0) return default_val;
    char *end = NULL;
    double parsed = strtod(v, &end);
    if (end == v || *end != '\0' || !isfinite(parsed)) return default_val;
    if (parsed < min_v) return min_v;
    if (parsed > max_v) return max_v;
    return parsed;
}

static void init_excludes(macsmooth_config_t *cfg) {
    size_t builtin_n = sizeof(k_builtin_excludes) / sizeof(k_builtin_excludes[0]);
    const char *env = get_env_safe("MACSMOOTH_EXCLUDE");
    size_t extra_cap = 0;

    if (env && *env) {
        for (const char *p = env; *p; p++) {
            if (*p == ',') extra_cap++;
        }
        extra_cap++;
    }

    const char **list = malloc((builtin_n + extra_cap) * sizeof(const char *));
    if (!list) {
        cfg->excludes = k_builtin_excludes;
        cfg->exclude_count = builtin_n;
        return;
    }

    for (size_t i = 0; i < builtin_n; i++) {
        list[i] = k_builtin_excludes[i];
    }
    size_t count = builtin_n;

    if (env && *env) {
        char *copy = strdup(env);
        if (copy) {
            char *save = NULL;
            for (char *tok = strtok_r(copy, ",", &save); tok; tok = strtok_r(NULL, ",", &save)) {
                while (*tok && isspace((unsigned char)*tok)) tok++;
                size_t len = strlen(tok);
                while (len > 0 && isspace((unsigned char)tok[len - 1])) tok[--len] = '\0';
                if (len > 0) {
                    char *dup = strdup(tok);
                    if (dup) list[count++] = dup;
                }
            }
            free(copy);
        }
    }

    cfg->excludes = list;
    cfg->exclude_count = count;
}

static void config_init_once(void) {
    if (getauxval(AT_SECURE) != 0) {
        g_cfg.enabled = false;
        g_cfg.theme_sync = false;
        g_cfg.theme_override = -1;
        g_cfg.contrast_override = -1;
        g_cfg.excludes = k_builtin_excludes;
        g_cfg.exclude_count = sizeof(k_builtin_excludes) / sizeof(k_builtin_excludes[0]);
        return;
    }
    g_cfg.enabled = parse_bool_env("MACSMOOTH_ENABLE", true);
    g_cfg.level = parse_level_env("MACSMOOTH_LEVEL", 2, &g_cfg.level_explicit);
    g_cfg.dark_level = parse_level_env("MACSMOOTH_DARK_LEVEL", 1, &g_cfg.dark_level_explicit);
    g_cfg.strength = parse_double_clamped("MACSMOOTH_STRENGTH", 1.0, 0.0, 4.0);
    g_cfg.scale_mult = parse_double_clamped("MACSMOOTH_SCALE", 1.0, 0.25, 4.0);
    g_cfg.center_x = parse_bool_env("MACSMOOTH_CENTER_X", true);
    g_cfg.only_hintnone = parse_bool_env("MACSMOOTH_ONLY_HINTNONE", true);
    g_cfg.opsz_enable = parse_bool_env("MACSMOOTH_OPSZ", true);
    g_cfg.yaxs_enable = parse_bool_env("MACSMOOTH_YAXS", true);
    g_cfg.grade = parse_double_clamped("MACSMOOTH_GRADE", 0.0, -1.0, 1.0);
    g_cfg.dark_grade = parse_double_clamped("MACSMOOTH_DARK_GRADE", 0.0, -1.0, 1.0);
    g_cfg.high_contrast_grade = parse_double_clamped("MACSMOOTH_HIGH_CONTRAST_GRADE", 0.25, -1.0, 1.0);
    g_cfg.theme_sync = parse_bool_env("MACSMOOTH_THEME_SYNC", true);
    g_cfg.theme_override = parse_theme_env("MACSMOOTH_THEME");
    g_cfg.contrast_override = parse_contrast_env("MACSMOOTH_CONTRAST");
    g_cfg.no_synth_bold = parse_synth_bold_env("MACSMOOTH_NO_SYNTH_BOLD", MACSMOOTH_SYNTH_BOLD_AUTO);
    g_cfg.use_cg_dilator = parse_dilator_env("MACSMOOTH_DILATOR", true);
    g_cfg.fir_enable = parse_bool_env("MACSMOOTH_FIR", true);
    g_cfg.vfir_enable = parse_bool_env("MACSMOOTH_VFIR", true);
    g_cfg.debug = parse_bool_env("MACSMOOTH_DEBUG", false);
    init_excludes(&g_cfg);
}

const macsmooth_config_t *macsmooth_config_get(void) {
    pthread_once(&g_cfg_once, config_init_once);
    return &g_cfg;
}

bool macsmooth_family_is_excluded(const macsmooth_config_t *cfg, const char *family_name) {
    if (!cfg || !family_name || !*family_name) return false;
    for (size_t i = 0; i < cfg->exclude_count; i++) {
        if (strcasestr(family_name, cfg->excludes[i]) != NULL) {
            return true;
        }
    }
    return false;
}
