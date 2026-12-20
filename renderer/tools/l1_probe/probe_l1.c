/* SPDX-License-Identifier: MIT */
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_SYNTHESIS_H
#include <hb.h>
#include <hb-aat.h>

#define EXPORT __attribute__((visibility("default")))
#define DEDUP_SLOTS 512

typedef FT_Error (*fn_FT_Set_Char_Size_t)(FT_Face, FT_F26Dot6, FT_F26Dot6, FT_UInt, FT_UInt);
typedef FT_Error (*fn_FT_Set_Pixel_Sizes_t)(FT_Face, FT_UInt, FT_UInt);
typedef FT_Error (*fn_FT_Request_Size_t)(FT_Face, FT_Size_Request);
typedef FT_Error (*fn_FT_Set_Var_Design_Coordinates_t)(FT_Face, FT_UInt, FT_Fixed *);
typedef FT_Error (*fn_FT_Get_MM_Var_t)(FT_Face, FT_MM_Var **);
typedef FT_Error (*fn_FT_Done_MM_Var_t)(FT_Library, FT_MM_Var *);
typedef void (*fn_FT_GlyphSlot_Embolden_t)(FT_GlyphSlot);

typedef void (*fn_hb_font_set_ptem_t)(hb_font_t *, float);
typedef float (*fn_hb_font_get_ptem_t)(hb_font_t *);
typedef void (*fn_hb_font_set_variations_t)(hb_font_t *, const hb_variation_t *, unsigned int);
typedef void (*fn_hb_shape_t)(hb_font_t *, hb_buffer_t *, const hb_feature_t *, unsigned int);
typedef hb_bool_t (*fn_hb_shape_full_t)(hb_font_t *, hb_buffer_t *, const hb_feature_t *,
                                        unsigned int, const char *const *);
typedef hb_bool_t (*fn_hb_aat_layout_has_tracking_t)(hb_face_t *);
typedef hb_face_t *(*fn_hb_font_get_face_t)(hb_font_t *);
typedef void (*fn_hb_font_get_scale_t)(hb_font_t *, int *, int *);

static struct {
    _Atomic(fn_FT_Set_Char_Size_t) FT_Set_Char_Size;
    _Atomic(fn_FT_Set_Pixel_Sizes_t) FT_Set_Pixel_Sizes;
    _Atomic(fn_FT_Request_Size_t) FT_Request_Size;
    _Atomic(fn_FT_Set_Var_Design_Coordinates_t) FT_Set_Var_Design_Coordinates;
    _Atomic(fn_FT_Get_MM_Var_t) FT_Get_MM_Var;
    _Atomic(fn_FT_Done_MM_Var_t) FT_Done_MM_Var;
    _Atomic(fn_FT_GlyphSlot_Embolden_t) FT_GlyphSlot_Embolden;
    _Atomic(fn_hb_font_set_ptem_t) hb_font_set_ptem;
    _Atomic(fn_hb_font_get_ptem_t) hb_font_get_ptem;
    _Atomic(fn_hb_font_set_variations_t) hb_font_set_variations;
    _Atomic(fn_hb_shape_t) hb_shape;
    _Atomic(fn_hb_shape_full_t) hb_shape_full;
    _Atomic(fn_hb_aat_layout_has_tracking_t) hb_aat_layout_has_tracking;
    _Atomic(fn_hb_font_get_face_t) hb_font_get_face;
    _Atomic(fn_hb_font_get_scale_t) hb_font_get_scale;
} g_real;

static pthread_once_t g_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t g_log_mu = PTHREAD_MUTEX_INITIALIZER;
static bool g_probe_active = false;
static FILE *g_log_fp = NULL;
static uint64_t g_seen_hashes[DEDUP_SLOTS];
static size_t g_seen_cursor = 0;

static void probe_atfork_prepare(void) {
    pthread_mutex_lock(&g_log_mu);
}

static void probe_atfork_parent(void) {
    pthread_mutex_unlock(&g_log_mu);
}

static void probe_atfork_child(void) {
    pthread_mutex_unlock(&g_log_mu);
}

static void *resolve_lib_sym(const char *soname, const char *name) {
    void *p = dlsym(RTLD_NEXT, name);
    if (!p) {
        void *h = dlopen(soname, RTLD_LAZY | RTLD_NOLOAD);
        if (h) p = dlsym(h, name);
    }
    return p;
}

#define RESOLVE_FT(fn) \
    ({ \
        fn_##fn##_t _f = atomic_load_explicit(&g_real.fn, memory_order_acquire); \
        if (!_f) { \
            _f = (fn_##fn##_t)resolve_lib_sym("libfreetype.so.6", #fn); \
            if (_f) atomic_store_explicit(&g_real.fn, _f, memory_order_release); \
        } \
        _f; \
    })

#define RESOLVE_HB(fn) \
    ({ \
        fn_##fn##_t _f = atomic_load_explicit(&g_real.fn, memory_order_acquire); \
        if (!_f) { \
            _f = (fn_##fn##_t)resolve_lib_sym("libharfbuzz.so.0", #fn); \
            if (_f) atomic_store_explicit(&g_real.fn, _f, memory_order_release); \
        } \
        _f; \
    })

static void init_probe_once(void) {
    pthread_atfork(probe_atfork_prepare, probe_atfork_parent, probe_atfork_child);
    if (getauxval(AT_SECURE) != 0) {
        g_probe_active = false;
        return;
    }
    const char *en = secure_getenv("MACSMOOTH_PROBE_L1");
    g_probe_active = (en && strcmp(en, "1") == 0);
    if (g_probe_active) {
        const char *path = secure_getenv("MACSMOOTH_PROBE_LOG");
        if (path && *path) {
            g_log_fp = fopen(path, "a");
        }
        if (!g_log_fp) g_log_fp = stderr;
    }
}

static uint64_t fnv1a_str(const char *s) {
    uint64_t h = 14695981039346656037ULL;
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 1099511628211ULL;
    }
    return h;
}

static void log_dedup(const char *line) {
    uint64_t h = fnv1a_str(line);
    pthread_mutex_lock(&g_log_mu);
    if (!g_log_fp) {
        pthread_mutex_unlock(&g_log_mu);
        return;
    }
    for (size_t i = 0; i < DEDUP_SLOTS; i++) {
        if (g_seen_hashes[i] == h) {
            pthread_mutex_unlock(&g_log_mu);
            return;
        }
    }
    g_seen_hashes[g_seen_cursor] = h;
    g_seen_cursor = (g_seen_cursor + 1) % DEDUP_SLOTS;
    fprintf(g_log_fp, "%s\n", line);
    fflush(g_log_fp);
    pthread_mutex_unlock(&g_log_mu);
}

static int find_axis_index(FT_Face face, FT_ULong tag) {
    fn_FT_Get_MM_Var_t get_mm = RESOLVE_FT(FT_Get_MM_Var);
    fn_FT_Done_MM_Var_t done_mm = RESOLVE_FT(FT_Done_MM_Var);
    FT_Library lib = (face && face->glyph) ? face->glyph->library : NULL;
    if (!face || !FT_HAS_MULTIPLE_MASTERS(face) || !get_mm || !done_mm || !lib) {
        return -1;
    }
    FT_MM_Var *mm = NULL;
    if (get_mm(face, &mm) != 0 || !mm) return -1;
    int idx = -1;
    for (FT_UInt i = 0; i < mm->num_axis; i++) {
        if (mm->axis[i].tag == tag) {
            idx = (int)i;
            break;
        }
    }
    done_mm(lib, mm);
    return idx;
}

EXPORT FT_Error FT_Set_Char_Size(FT_Face face, FT_F26Dot6 char_width, FT_F26Dot6 char_height,
                                 FT_UInt horz_res, FT_UInt vert_res) {
    pthread_once(&g_once, init_probe_once);
    fn_FT_Set_Char_Size_t real_fn = RESOLVE_FT(FT_Set_Char_Size);
    if (!real_fn) return FT_Err_Unimplemented_Feature;
    FT_Error err = real_fn(face, char_width, char_height, horz_res, vert_res);
    if (g_probe_active && err == 0 && face && face->size) {
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "[L1_PROBE] FT_Set_Char_Size family=\"%s\" pt=%.2f dpi=%u y_ppem=%u has_mm=%d",
                 face->family_name ? face->family_name : "?",
                 (double)(char_height ? char_height : char_width) / 64.0,
                 vert_res ? vert_res : 72,
                 (unsigned)face->size->metrics.y_ppem,
                 FT_HAS_MULTIPLE_MASTERS(face) ? 1 : 0);
        log_dedup(buf);
    }
    return err;
}

EXPORT FT_Error FT_Set_Pixel_Sizes(FT_Face face, FT_UInt pixel_width, FT_UInt pixel_height) {
    pthread_once(&g_once, init_probe_once);
    fn_FT_Set_Pixel_Sizes_t real_fn = RESOLVE_FT(FT_Set_Pixel_Sizes);
    if (!real_fn) return FT_Err_Unimplemented_Feature;
    FT_Error err = real_fn(face, pixel_width, pixel_height);
    if (g_probe_active && err == 0 && face && face->size) {
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "[L1_PROBE] FT_Set_Pixel_Sizes family=\"%s\" px=%ux%u has_mm=%d",
                 face->family_name ? face->family_name : "?",
                 (unsigned)pixel_width, (unsigned)pixel_height,
                 FT_HAS_MULTIPLE_MASTERS(face) ? 1 : 0);
        log_dedup(buf);
    }
    return err;
}

EXPORT FT_Error FT_Request_Size(FT_Face face, FT_Size_Request req) {
    pthread_once(&g_once, init_probe_once);
    fn_FT_Request_Size_t real_fn = RESOLVE_FT(FT_Request_Size);
    if (!real_fn) return FT_Err_Unimplemented_Feature;
    FT_Error err = real_fn(face, req);
    if (g_probe_active && err == 0 && face && req && face->size) {
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "[L1_PROBE] FT_Request_Size family=\"%s\" type=%d h=%.2f vres=%u y_ppem=%u has_mm=%d",
                 face->family_name ? face->family_name : "?",
                 (int)req->type, (double)req->height / 64.0,
                 (unsigned)req->vertResolution, (unsigned)face->size->metrics.y_ppem,
                 FT_HAS_MULTIPLE_MASTERS(face) ? 1 : 0);
        log_dedup(buf);
    }
    return err;
}

EXPORT FT_Error FT_Set_Var_Design_Coordinates(FT_Face face, FT_UInt num_coords, FT_Fixed *coords) {
    pthread_once(&g_once, init_probe_once);
    fn_FT_Set_Var_Design_Coordinates_t real_fn = RESOLVE_FT(FT_Set_Var_Design_Coordinates);
    if (!real_fn) return FT_Err_Unimplemented_Feature;
    FT_Error err = real_fn(face, num_coords, coords);
    if (g_probe_active && err == 0 && face && coords) {
        int opsz_idx = find_axis_index(face, FT_MAKE_TAG('o', 'p', 's', 'z'));
        int grad_idx = find_axis_index(face, FT_MAKE_TAG('G', 'R', 'A', 'D'));
        if ((opsz_idx >= 0 && (FT_UInt)opsz_idx < num_coords) ||
            (grad_idx >= 0 && (FT_UInt)grad_idx < num_coords)) {
            char buf[256];
            snprintf(buf, sizeof(buf),
                     "[L1_PROBE] FT_Set_Var_Design_Coordinates family=\"%s\" opsz=%.2f grad=%.2f y_ppem=%u",
                     face->family_name ? face->family_name : "?",
                     (opsz_idx >= 0 && (FT_UInt)opsz_idx < num_coords)
                         ? (double)coords[opsz_idx] / 65536.0
                         : -1.0,
                     (grad_idx >= 0 && (FT_UInt)grad_idx < num_coords)
                         ? (double)coords[grad_idx] / 65536.0
                         : -1.0,
                     face->size ? (unsigned)face->size->metrics.y_ppem : 0U);
            log_dedup(buf);
        }
    }
    return err;
}

EXPORT void FT_GlyphSlot_Embolden(FT_GlyphSlot slot) {
    pthread_once(&g_once, init_probe_once);
    if (g_probe_active && slot && slot->face) {
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "[L1_PROBE] FT_GlyphSlot_Embolden family=\"%s\" style=\"%s\" has_mm=%d bold_flag=%d",
                 slot->face->family_name ? slot->face->family_name : "?",
                 slot->face->style_name ? slot->face->style_name : "?",
                 FT_HAS_MULTIPLE_MASTERS(slot->face) ? 1 : 0,
                 (slot->face->style_flags & FT_STYLE_FLAG_BOLD) ? 1 : 0);
        log_dedup(buf);
    }
    fn_FT_GlyphSlot_Embolden_t real_fn = RESOLVE_FT(FT_GlyphSlot_Embolden);
    if (real_fn) real_fn(slot);
}

EXPORT void hb_font_set_ptem(hb_font_t *font, float ptem) {
    pthread_once(&g_once, init_probe_once);
    fn_hb_font_set_ptem_t real_fn = RESOLVE_HB(hb_font_set_ptem);
    if (!real_fn) return;
    real_fn(font, ptem);
    if (g_probe_active && font) {
        fn_hb_font_get_scale_t get_scale = RESOLVE_HB(hb_font_get_scale);
        fn_hb_aat_layout_has_tracking_t has_trak = RESOLVE_HB(hb_aat_layout_has_tracking);
        fn_hb_font_get_face_t get_face = RESOLVE_HB(hb_font_get_face);
        int xs = 0, ys = 0;
        if (get_scale) get_scale(font, &xs, &ys);
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "[L1_PROBE] hb_font_set_ptem ptem=%.2f y_scale_px=%.2f has_trak=%d",
                 (double)ptem, (double)ys / 64.0,
                 (has_trak && get_face) ? (int)has_trak(get_face(font)) : -1);
        log_dedup(buf);
    }
}

EXPORT void hb_font_set_variations(hb_font_t *font, const hb_variation_t *variations,
                                   unsigned int variations_length) {
    pthread_once(&g_once, init_probe_once);
    fn_hb_font_set_variations_t real_fn = RESOLVE_HB(hb_font_set_variations);
    if (!real_fn) return;
    real_fn(font, variations, variations_length);
    if (g_probe_active && variations) {
        fn_hb_font_get_scale_t get_scale = RESOLVE_HB(hb_font_get_scale);
        for (unsigned int i = 0; i < variations_length; i++) {
            if (variations[i].tag == HB_TAG('o', 'p', 's', 'z')) {
                int xs = 0, ys = 0;
                if (get_scale) get_scale(font, &xs, &ys);
                char buf[256];
                snprintf(buf, sizeof(buf),
                         "[L1_PROBE] hb_font_set_variations opsz=%.2f y_scale_px=%.2f",
                         (double)variations[i].value, (double)ys / 64.0);
                log_dedup(buf);
            }
        }
    }
}

static void log_hb_shape_state(const char *fn, hb_font_t *font) {
    if (!g_probe_active || !font) return;
    fn_hb_font_get_ptem_t get_ptem = RESOLVE_HB(hb_font_get_ptem);
    fn_hb_font_get_face_t get_face = RESOLVE_HB(hb_font_get_face);
    if (!get_ptem || !get_face) return;
    fn_hb_aat_layout_has_tracking_t has_trak_fn = RESOLVE_HB(hb_aat_layout_has_tracking);
    fn_hb_font_get_scale_t get_scale = RESOLVE_HB(hb_font_get_scale);
    hb_face_t *hb_face = get_face(font);
    bool has_trak = has_trak_fn && hb_face && has_trak_fn(hb_face);
    float ptem = get_ptem(font);
    int xs = 0, ys = 0;
    if (get_scale) get_scale(font, &xs, &ys);
    if (has_trak || ptem > 0.0f) {
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "[L1_PROBE] %s ptem=%.2f y_scale_px=%.2f has_trak=%d",
                 fn, (double)ptem, (double)ys / 64.0, (int)has_trak);
        log_dedup(buf);
    }
}

EXPORT void hb_shape(hb_font_t *font, hb_buffer_t *buffer, const hb_feature_t *features,
                     unsigned int num_features) {
    pthread_once(&g_once, init_probe_once);
    log_hb_shape_state("hb_shape", font);
    fn_hb_shape_t real_fn = RESOLVE_HB(hb_shape);
    if (real_fn) real_fn(font, buffer, features, num_features);
}

EXPORT hb_bool_t hb_shape_full(hb_font_t *font, hb_buffer_t *buffer, const hb_feature_t *features,
                               unsigned int num_features, const char *const *shaper_list) {
    pthread_once(&g_once, init_probe_once);
    log_hb_shape_state("hb_shape_full", font);
    fn_hb_shape_full_t real_fn = RESOLVE_HB(hb_shape_full);
    if (!real_fn) return 0;
    return real_fn(font, buffer, features, num_features, shaper_list);
}
