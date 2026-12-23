/* SPDX-License-Identifier: MIT */
#include "filter.h"

#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FACE_CACHE_CAP 1024
#define LIVE_BUCKETS 256
#define OPSZ_TOLERANCE 16ULL

typedef struct {
    FT_Face face;
    FT_Library library;
    uint64_t lru_stamp;
    bool in_use;
    bool filter_init;
    bool excluded_face;
    bool is_cff;
    bool pua_built;
    uint32_t num_glyphs;
    uint8_t *pua_bits;

    bool opsz_probed;
    bool has_opsz;
    bool has_grad;
    bool has_wght;
    bool has_yaxs;
    FT_UInt num_axes;
    FT_UInt opsz_axis_idx;
    FT_Fixed opsz_min;
    FT_Fixed opsz_max;
    FT_Fixed opsz_def;

    FT_UInt grad_axis_idx;
    FT_Fixed grad_min;
    FT_Fixed grad_max;
    FT_Fixed grad_def;

    FT_UInt wght_axis_idx;
    FT_UInt yaxs_axis_idx;
    FT_Fixed yaxs_min;
    FT_Fixed yaxs_max;
    FT_Fixed yaxs_def;
    size_t yaxs_pt_count;
    macsmooth_yaxs_pt_t yaxs_pts[MACSMOOTH_MAX_YAXS_PTS];
} face_cache_entry_t;

typedef struct {
    bool caller_set_opsz;
    bool opsz_applied;
    FT_Fixed last_applied_opsz;
    bool caller_set_grad;
    bool grad_applied;
    FT_Fixed last_applied_grad;
    bool caller_set_yaxs;
    bool yaxs_applied;
    FT_Fixed last_applied_yaxs;
} face_var_state_t;

static pthread_mutex_t g_cache_mu = PTHREAD_MUTEX_INITIALIZER;
static face_cache_entry_t g_cache[FACE_CACHE_CAP];
static uint64_t g_lru_clock = 0;
static _Atomic bool g_cff_warned = false;

static pthread_mutex_t g_live_mu = PTHREAD_MUTEX_INITIALIZER;
static macsmooth_face_live_t *g_live_buckets[LIVE_BUCKETS];
static pthread_once_t g_filter_atfork_once = PTHREAD_ONCE_INIT;

static void filter_atfork_prepare(void) {
    pthread_mutex_lock(&g_cache_mu);
    pthread_mutex_lock(&g_live_mu);
}

static void filter_atfork_parent(void) {
    pthread_mutex_unlock(&g_live_mu);
    pthread_mutex_unlock(&g_cache_mu);
}

static void filter_atfork_child(void) {
    pthread_mutex_unlock(&g_live_mu);
    pthread_mutex_unlock(&g_cache_mu);
}

static void register_filter_atfork(void) {
    pthread_atfork(filter_atfork_prepare, filter_atfork_parent, filter_atfork_child);
}

static void ensure_filter_atfork(void) {
    pthread_once(&g_filter_atfork_once, register_filter_atfork);
}

static FT_Library face_library_ptr(FT_Face face) {
    return (face && face->glyph) ? face->glyph->library : NULL;
}

bool macsmooth_is_pua_codepoint(FT_ULong cp) {
    return (cp >= 0xE000UL && cp <= 0xF8FFUL) ||
           (cp >= 0xF0000UL && cp <= 0xFFFFDUL) ||
           (cp >= 0x100000UL && cp <= 0x10FFFDUL);
}

static uint8_t *build_pua_bitset(FT_Face face, uint32_t num_glyphs,
                                 const macsmooth_ft_filter_syms_t *syms) {
    static const struct {
        FT_ULong start_before;
        FT_ULong end;
    } k_pua_ranges[] = {
        { 0xDFFFUL,   0xF8FFUL   },
        { 0xEFFFFUL,  0xFFFFDUL  },
        { 0xFFFFFUL,  0x10FFFDUL },
    };

    if (!syms->FT_Get_Next_Char || !face->charmap ||
        face->charmap->encoding != FT_ENCODING_UNICODE ||
        num_glyphs == 0 || num_glyphs > 0x200000U) {
        return NULL;
    }

    size_t nbytes = ((size_t)num_glyphs + 7U) / 8U;
    uint8_t *bits = calloc(1, nbytes);
    if (!bits) return NULL;

    for (size_t r = 0; r < sizeof(k_pua_ranges) / sizeof(k_pua_ranges[0]); r++) {
        FT_UInt gid = 0;
        FT_ULong cp = syms->FT_Get_Next_Char(face, k_pua_ranges[r].start_before, &gid);
        while (gid != 0 && cp <= k_pua_ranges[r].end) {
            if (gid < num_glyphs) {
                bits[gid >> 3] |= (uint8_t)(1U << (gid & 7U));
            }
            cp = syms->FT_Get_Next_Char(face, cp, &gid);
        }
    }
    return bits;
}

static face_cache_entry_t *find_or_alloc_slot_locked(FT_Face face, FT_Library lib, bool *created) {
    face_cache_entry_t *empty = NULL;
    face_cache_entry_t *oldest = &g_cache[0];

    for (size_t i = 0; i < FACE_CACHE_CAP; i++) {
        face_cache_entry_t *e = &g_cache[i];
        if (e->in_use) {
            if (e->face == face) {
                e->lru_stamp = ++g_lru_clock;
                if (!e->library && lib) e->library = lib;
                *created = false;
                return e;
            }
            if (e->lru_stamp < oldest->lru_stamp) {
                oldest = e;
            }
        } else if (!empty) {
            empty = e;
        }
    }

    face_cache_entry_t *slot = empty ? empty : oldest;
    if (slot->in_use) {
        free(slot->pua_bits);
    }
    memset(slot, 0, sizeof(*slot));
    slot->face = face;
    slot->library = lib ? lib : face_library_ptr(face);
    slot->in_use = true;
    slot->lru_stamp = ++g_lru_clock;
    *created = true;
    return slot;
}

bool macsmooth_filter_check_glyph(FT_Face face, FT_UInt glyph_index, FT_Library lib,
                                  const macsmooth_config_t *cfg,
                                  const macsmooth_ft_filter_syms_t *syms) {
    if (!face) return true;
    ensure_filter_atfork();

    bool need_pua_build = false;
    bool excluded_face = false;
    bool is_cff = false;
    bool log_face_meta = false;
    uint32_t num_glyphs = 0;
    const char *fmt = syms->FT_Get_Font_Format ? syms->FT_Get_Font_Format(face) : NULL;

    pthread_mutex_lock(&g_cache_mu);
    bool created = false;
    face_cache_entry_t *e = find_or_alloc_slot_locked(face, lib, &created);
    (void)created;
    if (!e->filter_init) {
        e->filter_init = true;
        bool has_color = FT_HAS_COLOR(face) != 0;
        bool fam_excl = macsmooth_family_is_excluded(cfg, face->family_name);
        e->excluded_face = has_color || fam_excl;

        e->is_cff = (fmt && (strcmp(fmt, "CFF") == 0 || strcmp(fmt, "CFF2") == 0));
        e->num_glyphs = (face->num_glyphs > 0 && face->num_glyphs <= 0x200000L)
                            ? (uint32_t)face->num_glyphs
                            : 0U;
        if (e->excluded_face || !face->charmap || face->charmap->encoding != FT_ENCODING_UNICODE ||
            e->num_glyphs == 0) {
            e->pua_built = true;
        }
        log_face_meta = cfg->debug;
    }

    excluded_face = e->excluded_face;
    is_cff = e->is_cff;
    num_glyphs = e->num_glyphs;
    if (!excluded_face && !e->pua_built) {
        need_pua_build = true;
    } else if (!excluded_face && e->pua_bits && glyph_index < e->num_glyphs) {
        bool is_pua = ((e->pua_bits[glyph_index >> 3] >> (glyph_index & 7U)) & 1U) != 0;
        pthread_mutex_unlock(&g_cache_mu);
        if (log_face_meta) {
            fprintf(stderr, "[macsmooth] face=\"%s\" style=\"%s\" fmt=%s excl=%d fixed=%d\n",
                    face->family_name ? face->family_name : "(null)",
                    face->style_name ? face->style_name : "(null)",
                    fmt ? fmt : "unknown", (int)excluded_face, (int)(FT_IS_FIXED_WIDTH(face) != 0));
        }
        if (is_pua) return true;
        goto check_cff;
    }
    pthread_mutex_unlock(&g_cache_mu);

    if (log_face_meta) {
        fprintf(stderr, "[macsmooth] face=\"%s\" style=\"%s\" fmt=%s excl=%d fixed=%d\n",
                face->family_name ? face->family_name : "(null)",
                face->style_name ? face->style_name : "(null)",
                fmt ? fmt : "unknown", (int)excluded_face, (int)(FT_IS_FIXED_WIDTH(face) != 0));
    }

    if (excluded_face) return true;

    if (need_pua_build) {
        uint8_t *bits = build_pua_bitset(face, num_glyphs, syms);
        bool is_pua = (bits && glyph_index < num_glyphs)
                          ? (((bits[glyph_index >> 3] >> (glyph_index & 7U)) & 1U) != 0)
                          : false;

        pthread_mutex_lock(&g_cache_mu);
        bool created2 = false;
        face_cache_entry_t *e2 = find_or_alloc_slot_locked(face, lib, &created2);
        if (!e2->pua_built) {
            e2->num_glyphs = num_glyphs;
            e2->pua_bits = bits;
            e2->pua_built = true;
            bits = NULL;
        }
        if (e2->pua_bits && glyph_index < e2->num_glyphs) {
            is_pua = ((e2->pua_bits[glyph_index >> 3] >> (glyph_index & 7U)) & 1U) != 0;
        }
        pthread_mutex_unlock(&g_cache_mu);
        free(bits);
        if (is_pua) return true;
    }

check_cff:
    if (is_cff && lib && syms->FT_Property_Get) {
        FT_Bool no_darkening = 1;
        if (syms->FT_Property_Get(lib, "cff", "no-stem-darkening", &no_darkening) == 0 &&
            no_darkening == 0) {
            if (cfg->debug && !atomic_exchange_explicit(&g_cff_warned, true, memory_order_relaxed)) {
                fprintf(stderr,
                        "[macsmooth] skipping CFF face because cff:no-stem-darkening=0 is active "
                        "(set FREETYPE_PROPERTIES=\"cff:no-stem-darkening=1\" for unified dilation)\n");
            }
            return true;
        }
    }

    return false;
}

static bool fixed_near(FT_Fixed a, FT_Fixed b);

typedef struct {
    bool has_opsz;
    bool has_grad;
    bool has_wght;
    bool has_yaxs;
    FT_UInt num_axes;
    FT_UInt opsz_axis_idx;
    FT_Fixed opsz_min;
    FT_Fixed opsz_max;
    FT_Fixed opsz_def;
    FT_UInt grad_axis_idx;
    FT_Fixed grad_min;
    FT_Fixed grad_max;
    FT_Fixed grad_def;
    FT_UInt wght_axis_idx;
    FT_UInt yaxs_axis_idx;
    FT_Fixed yaxs_min;
    FT_Fixed yaxs_max;
    FT_Fixed yaxs_def;
    size_t yaxs_pt_count;
    macsmooth_yaxs_pt_t yaxs_pts[MACSMOOTH_MAX_YAXS_PTS];
} var_probe_info_t;

static var_probe_info_t probe_face_var(FT_Face face, const macsmooth_ft_opsz_syms_t *syms) {
    var_probe_info_t info;
    memset(&info, 0, sizeof(info));

    FT_Library lib = face_library_ptr(face);
    FT_MM_Var *mm = NULL;
    if (!syms->FT_Get_MM_Var || !syms->FT_Done_MM_Var || !lib) {
        return info;
    }
    if (syms->FT_Get_MM_Var(face, &mm) != 0 || !mm) {
        return info;
    }

    info.num_axes = mm->num_axis;
    const FT_ULong opsz_tag = FT_MAKE_TAG('o', 'p', 's', 'z');
    const FT_ULong grad_tag = FT_MAKE_TAG('G', 'R', 'A', 'D');
    const FT_ULong wght_tag = FT_MAKE_TAG('w', 'g', 'h', 't');
    const FT_ULong yaxs_tag = FT_MAKE_TAG('Y', 'A', 'X', 'S');
    for (FT_UInt i = 0; i < mm->num_axis; i++) {
        if (mm->axis[i].tag == opsz_tag) {
            info.has_opsz = true;
            info.opsz_axis_idx = i;
            info.opsz_min = mm->axis[i].minimum;
            info.opsz_max = mm->axis[i].maximum;
            info.opsz_def = mm->axis[i].def;
        } else if (mm->axis[i].tag == grad_tag) {
            info.has_grad = true;
            info.grad_axis_idx = i;
            info.grad_min = mm->axis[i].minimum;
            info.grad_max = mm->axis[i].maximum;
            info.grad_def = mm->axis[i].def;
        } else if (mm->axis[i].tag == wght_tag) {
            info.has_wght = true;
            info.wght_axis_idx = i;
        } else if (mm->axis[i].tag == yaxs_tag) {
            info.has_yaxs = true;
            info.yaxs_axis_idx = i;
            info.yaxs_min = mm->axis[i].minimum;
            info.yaxs_max = mm->axis[i].maximum;
            info.yaxs_def = mm->axis[i].def;
        }
    }

    if (info.has_yaxs && info.has_wght && mm->num_namedstyles > 0 && mm->namedstyle) {
        bool pts_other_def[MACSMOOTH_MAX_YAXS_PTS];
        memset(pts_other_def, 0, sizeof(pts_other_def));
        for (FT_UInt s = 0; s < mm->num_namedstyles; s++) {
            const FT_Var_Named_Style *ns = &mm->namedstyle[s];
            if (!ns->coords) continue;
            FT_Fixed w = ns->coords[info.wght_axis_idx];
            FT_Fixed y = ns->coords[info.yaxs_axis_idx];
            bool other_def = true;
            for (FT_UInt a = 0; a < mm->num_axis; a++) {
                if (a != info.wght_axis_idx && a != info.yaxs_axis_idx &&
                    !fixed_near(ns->coords[a], mm->axis[a].def)) {
                    other_def = false;
                    break;
                }
            }
            bool merged = false;
            for (size_t k = 0; k < info.yaxs_pt_count; k++) {
                if (fixed_near(info.yaxs_pts[k].wght, w)) {
                    if (other_def && !pts_other_def[k]) {
                        info.yaxs_pts[k].wght = w;
                        info.yaxs_pts[k].yaxs = y;
                        pts_other_def[k] = true;
                    }
                    merged = true;
                    break;
                }
            }
            if (!merged) {
                if (info.yaxs_pt_count < MACSMOOTH_MAX_YAXS_PTS) {
                    info.yaxs_pts[info.yaxs_pt_count].wght = w;
                    info.yaxs_pts[info.yaxs_pt_count].yaxs = y;
                    pts_other_def[info.yaxs_pt_count] = other_def;
                    info.yaxs_pt_count++;
                } else if (other_def) {
                    for (size_t k = 0; k < info.yaxs_pt_count; k++) {
                        if (!pts_other_def[k]) {
                            info.yaxs_pts[k].wght = w;
                            info.yaxs_pts[k].yaxs = y;
                            pts_other_def[k] = true;
                            break;
                        }
                    }
                }
            }
        }

        /* Insertion sort by ascending wght. */
        for (size_t i = 1; i < info.yaxs_pt_count; i++) {
            macsmooth_yaxs_pt_t key = info.yaxs_pts[i];
            size_t j = i;
            while (j > 0 && info.yaxs_pts[j - 1].wght > key.wght) {
                info.yaxs_pts[j] = info.yaxs_pts[j - 1];
                j--;
            }
            info.yaxs_pts[j] = key;
        }

        bool any_nondef = false;
        for (size_t i = 0; i < info.yaxs_pt_count; i++) {
            if (!fixed_near(info.yaxs_pts[i].yaxs, info.yaxs_def)) {
                any_nondef = true;
                break;
            }
        }
        if (!any_nondef) {
            info.yaxs_pt_count = 0;
        }
    }

    syms->FT_Done_MM_Var(lib, mm);
    return info;
}

static bool ensure_opsz_probed(FT_Face face, const macsmooth_ft_opsz_syms_t *syms,
                               face_cache_entry_t *out_copy) {
    ensure_filter_atfork();
    FT_Library lib = face_library_ptr(face);

    pthread_mutex_lock(&g_cache_mu);
    bool created = false;
    face_cache_entry_t *e = find_or_alloc_slot_locked(face, lib, &created);
    (void)created;
    if (e->opsz_probed) {
        *out_copy = *e;
        pthread_mutex_unlock(&g_cache_mu);
        return true;
    }
    pthread_mutex_unlock(&g_cache_mu);

    var_probe_info_t info = probe_face_var(face, syms);

    pthread_mutex_lock(&g_cache_mu);
    e = find_or_alloc_slot_locked(face, lib, &created);
    if (!e->opsz_probed) {
        e->opsz_probed = true;
        e->has_opsz = info.has_opsz;
        e->has_grad = info.has_grad;
        e->has_wght = info.has_wght;
        e->has_yaxs = info.has_yaxs;
        e->num_axes = info.num_axes;
        e->opsz_axis_idx = info.opsz_axis_idx;
        e->opsz_min = info.opsz_min;
        e->opsz_max = info.opsz_max;
        e->opsz_def = info.opsz_def;
        e->grad_axis_idx = info.grad_axis_idx;
        e->grad_min = info.grad_min;
        e->grad_max = info.grad_max;
        e->grad_def = info.grad_def;
        e->wght_axis_idx = info.wght_axis_idx;
        e->yaxs_axis_idx = info.yaxs_axis_idx;
        e->yaxs_min = info.yaxs_min;
        e->yaxs_max = info.yaxs_max;
        e->yaxs_def = info.yaxs_def;
        e->yaxs_pt_count = info.yaxs_pt_count;
        if (info.yaxs_pt_count > 0) {
            memcpy(e->yaxs_pts, info.yaxs_pts,
                   info.yaxs_pt_count * sizeof(macsmooth_yaxs_pt_t));
        }
    }
    *out_copy = *e;
    pthread_mutex_unlock(&g_cache_mu);
    return true;
}

static size_t live_bucket_idx(FT_Face face) {
    uint64_t v = (uint64_t)(uintptr_t)face;
    v ^= v >> 16;
    v *= 0x9e3779b97f4a7c15ULL;
    return (size_t)((v >> 32) ^ v) & (LIVE_BUCKETS - 1U);
}

static macsmooth_face_live_t *live_find_or_create_locked(FT_Face face, bool create) {
    size_t idx = live_bucket_idx(face);
    macsmooth_face_live_t *cur = g_live_buckets[idx];
    while (cur) {
        if (cur->face == face) {
            if (!cur->library) cur->library = face_library_ptr(face);
            return cur;
        }
        cur = cur->next;
    }
    if (!create) return NULL;
    macsmooth_face_live_t *node = calloc(1, sizeof(*node));
    if (!node) return NULL;
    node->face = face;
    node->library = face_library_ptr(face);
    node->transform_scale = 1.0;
    node->transform_l1_x = 1.0;
    node->transform_l1_y = 1.0;
    node->next = g_live_buckets[idx];
    g_live_buckets[idx] = node;
    return node;
}

static face_var_state_t get_var_state(FT_Face face) {
    face_var_state_t vs;
    memset(&vs, 0, sizeof(vs));
    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node = live_find_or_create_locked(face, false);
    if (node) {
        vs.caller_set_opsz = node->caller_set_opsz;
        vs.opsz_applied = node->opsz_applied;
        vs.last_applied_opsz = node->last_applied_opsz;
        vs.caller_set_grad = node->caller_set_grad;
        vs.grad_applied = node->grad_applied;
        vs.last_applied_grad = node->last_applied_grad;
        vs.caller_set_yaxs = node->caller_set_yaxs;
        vs.yaxs_applied = node->yaxs_applied;
        vs.last_applied_yaxs = node->last_applied_yaxs;
    }
    pthread_mutex_unlock(&g_live_mu);
    return vs;
}

static bool fixed_near(FT_Fixed a, FT_Fixed b) {
    uint64_t diff = (a >= b) ? (uint64_t)a - (uint64_t)b : (uint64_t)b - (uint64_t)a;
    return diff <= OPSZ_TOLERANCE;
}

void macsmooth_opsz_note_caller_design_coords(FT_Face face, FT_UInt num_coords,
                                              const FT_Fixed *coords,
                                              const macsmooth_ft_opsz_syms_t *syms) {
    if (!face || !syms) return;
    ensure_filter_atfork();
    if (num_coords == 0 || !coords) {
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, false);
        if (node) {
            node->caller_set_opsz = false;
            node->opsz_applied = false;
            node->last_applied_opsz = 0;
            node->caller_set_grad = false;
            node->grad_applied = false;
            node->last_applied_grad = 0;
            node->caller_set_yaxs = false;
            node->yaxs_applied = false;
            node->last_applied_yaxs = 0;
        }
        pthread_mutex_unlock(&g_live_mu);
        return;
    }

    if (!FT_HAS_MULTIPLE_MASTERS(face)) return;

    face_cache_entry_t st;
    if (!ensure_opsz_probed(face, syms, &st)) return;
    face_var_state_t vs = get_var_state(face);

    bool set_caller_opsz = false;
    bool set_caller_grad = false;
    bool clear_grad_applied = false;
    bool set_caller_yaxs = false;
    bool clear_caller_yaxs = false;
    bool clear_yaxs_applied = false;

    if (st.has_opsz && st.opsz_axis_idx < num_coords) {
        FT_Fixed val = coords[st.opsz_axis_idx];
        bool is_def = fixed_near(val, st.opsz_def);
        bool is_ours = vs.opsz_applied && fixed_near(val, vs.last_applied_opsz);
        /* A caller resetting our auto value back to the axis default is explicit too. */
        if (!is_ours && (!is_def || vs.opsz_applied)) set_caller_opsz = true;
    }

    if (st.has_grad && st.grad_axis_idx < num_coords) {
        FT_Fixed val = coords[st.grad_axis_idx];
        bool is_def = fixed_near(val, st.grad_def);
        bool is_ours = vs.grad_applied && fixed_near(val, vs.last_applied_grad);
        if (!is_ours) {
            if (!is_def || vs.grad_applied) set_caller_grad = true;
            if (is_def) clear_grad_applied = true;
        }
    }

    if (st.has_yaxs && st.yaxs_axis_idx < num_coords) {
        FT_Fixed val = coords[st.yaxs_axis_idx];
        bool is_def = fixed_near(val, st.yaxs_def);
        bool is_ours = vs.yaxs_applied && fixed_near(val, vs.last_applied_yaxs);
        if (!is_def && !is_ours) {
            set_caller_yaxs = true;
            clear_yaxs_applied = true;
        } else if (is_def) {
            /* Pango reuses a single FT_Face and passes default YAXS on every weight change. */
            clear_caller_yaxs = true;
            clear_yaxs_applied = true;
        }
    }

    if (set_caller_opsz || set_caller_grad || clear_grad_applied ||
        set_caller_yaxs || clear_caller_yaxs || clear_yaxs_applied) {
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node =
            live_find_or_create_locked(face, set_caller_opsz || set_caller_grad || set_caller_yaxs);
        if (node) {
            if (set_caller_opsz) node->caller_set_opsz = true;
            if (set_caller_grad) node->caller_set_grad = true;
            if (clear_grad_applied) node->grad_applied = false;
            if (set_caller_yaxs) node->caller_set_yaxs = true;
            else if (clear_caller_yaxs) node->caller_set_yaxs = false;
            if (clear_yaxs_applied) {
                node->yaxs_applied = false;
                node->last_applied_yaxs = 0;
            }
        }
        pthread_mutex_unlock(&g_live_mu);
    }
}

void macsmooth_opsz_note_caller_blend_coords(FT_Face face, FT_UInt num_coords,
                                             const FT_Fixed *coords) {
    if (!face) return;
    ensure_filter_atfork();
    bool reset = (num_coords == 0 || !coords);
    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node = live_find_or_create_locked(face, !reset);
    if (node) {
        if (reset) {
            node->caller_set_opsz = false;
            node->opsz_applied = false;
            node->last_applied_opsz = 0;
            node->caller_set_grad = false;
            node->grad_applied = false;
            node->last_applied_grad = 0;
            node->caller_set_yaxs = false;
            node->yaxs_applied = false;
            node->last_applied_yaxs = 0;
        } else {
            node->caller_set_opsz = true;
            node->caller_set_grad = true;
            node->caller_set_yaxs = true;
        }
    }
    pthread_mutex_unlock(&g_live_mu);
}

void macsmooth_opsz_note_named_instance(FT_Face face, FT_UInt instance_index,
                                        const macsmooth_ft_opsz_syms_t *syms) {
    if (!face || !syms) return;
    ensure_filter_atfork();
    if (instance_index == 0) {
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, false);
        if (node) {
            node->caller_set_opsz = false;
            node->opsz_applied = false;
            node->last_applied_opsz = 0;
            node->caller_set_grad = false;
            node->grad_applied = false;
            node->last_applied_grad = 0;
            node->caller_set_yaxs = false;
            node->yaxs_applied = false;
            node->last_applied_yaxs = 0;
        }
        pthread_mutex_unlock(&g_live_mu);
        return;
    }

    if (!FT_HAS_MULTIPLE_MASTERS(face) || !syms->FT_Get_Var_Design_Coordinates) return;

    face_cache_entry_t st;
    if (!ensure_opsz_probed(face, syms, &st) || st.num_axes == 0) return;

    FT_Fixed stack_coords[32];
    FT_Fixed *coords = stack_coords;
    if (st.num_axes > 32) {
        coords = (FT_Fixed *)calloc(st.num_axes, sizeof(FT_Fixed));
        if (!coords) return;
    }

    if (syms->FT_Get_Var_Design_Coordinates(face, st.num_axes, coords) != 0) {
        if (coords != stack_coords) free(coords);
        return;
    }

    bool explicit_opsz = st.has_opsz && st.opsz_axis_idx < st.num_axes &&
                         !fixed_near(coords[st.opsz_axis_idx], st.opsz_def);
    bool explicit_grad = st.has_grad && st.grad_axis_idx < st.num_axes &&
                         !fixed_near(coords[st.grad_axis_idx], st.grad_def);
    if (coords != stack_coords) free(coords);

    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node =
        live_find_or_create_locked(face, explicit_opsz || explicit_grad || st.has_yaxs);
    if (node) {
        node->caller_set_opsz = explicit_opsz;
        node->opsz_applied = false;
        node->last_applied_opsz = 0;
        node->caller_set_grad = explicit_grad;
        node->grad_applied = false;
        node->last_applied_grad = 0;
        /* Named instances bake their own YAXS coordinates (e.g., Qt6). */
        node->caller_set_yaxs = st.has_yaxs;
        node->yaxs_applied = false;
        node->last_applied_yaxs = 0;
    }
    pthread_mutex_unlock(&g_live_mu);
}

void macsmooth_opsz_apply(FT_Face face, double logical_pt, const macsmooth_config_t *cfg,
                          const macsmooth_ft_opsz_syms_t *syms) {
    if (!face || !cfg || !cfg->opsz_enable || !syms) return;
    if (!(logical_pt > 0.0 && logical_pt < 500.0)) return;
    if (!FT_HAS_MULTIPLE_MASTERS(face)) return;
    if (!syms->FT_Get_MM_Var || !syms->FT_Get_Var_Design_Coordinates ||
        !syms->FT_Set_Var_Design_Coordinates) {
        return;
    }

    face_cache_entry_t st;
    if (!ensure_opsz_probed(face, syms, &st)) return;
    face_var_state_t vs = get_var_state(face);
    if (!st.has_opsz || vs.caller_set_opsz || st.num_axes == 0 || st.opsz_axis_idx >= st.num_axes) {
        return;
    }

    FT_Fixed stack_coords[32];
    FT_Fixed *coords = stack_coords;
    if (st.num_axes > 32) {
        coords = (FT_Fixed *)calloc(st.num_axes, sizeof(FT_Fixed));
        if (!coords) return;
    }

    if (syms->FT_Get_Var_Design_Coordinates(face, st.num_axes, coords) != 0) {
        if (coords != stack_coords) free(coords);
        return;
    }

    FT_Fixed cur = coords[st.opsz_axis_idx];
    bool is_def = fixed_near(cur, st.opsz_def);
    bool is_ours = vs.opsz_applied && fixed_near(cur, vs.last_applied_opsz);
    if (!is_def && !is_ours) {
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, true);
        if (node) node->caller_set_opsz = true;
        pthread_mutex_unlock(&g_live_mu);
        if (coords != stack_coords) free(coords);
        return;
    }

    FT_Fixed target = (FT_Fixed)llround(logical_pt * 65536.0);
    if (target < st.opsz_min) target = st.opsz_min;
    if (target > st.opsz_max) target = st.opsz_max;

    if (cur != target) {
        coords[st.opsz_axis_idx] = target;
        if (syms->FT_Set_Var_Design_Coordinates(face, st.num_axes, coords) == 0) {
            pthread_mutex_lock(&g_live_mu);
            macsmooth_face_live_t *node = live_find_or_create_locked(face, true);
            if (node) {
                node->opsz_applied = true;
                node->last_applied_opsz = target;
            }
            pthread_mutex_unlock(&g_live_mu);
            if (cfg->debug) {
                fprintf(stderr, "[macsmooth] opsz face=\"%s\" pt=%.2f -> %.2f (range %.2f..%.2f)\n",
                        face->family_name ? face->family_name : "(null)", logical_pt,
                        (double)target / 65536.0, (double)st.opsz_min / 65536.0,
                        (double)st.opsz_max / 65536.0);
            }
        }
    } else {
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, true);
        if (node) {
            node->opsz_applied = true;
            node->last_applied_opsz = target;
        }
        pthread_mutex_unlock(&g_live_mu);
    }

    if (coords != stack_coords) free(coords);
}

void macsmooth_grad_apply(FT_Face face, double effective_grade, const macsmooth_config_t *cfg,
                          const macsmooth_ft_opsz_syms_t *syms) {
    if (!face || !cfg || !cfg->enabled || !syms) return;
    if (!(effective_grade >= -1.0 && effective_grade <= 1.0)) return;
    if (!FT_HAS_MULTIPLE_MASTERS(face)) return;
    if (!syms->FT_Get_MM_Var || !syms->FT_Get_Var_Design_Coordinates ||
        !syms->FT_Set_Var_Design_Coordinates) {
        return;
    }

    face_cache_entry_t st;
    if (!ensure_opsz_probed(face, syms, &st)) return;
    face_var_state_t vs = get_var_state(face);
    if (!st.has_grad || vs.caller_set_grad || st.num_axes == 0 ||
        st.grad_axis_idx >= st.num_axes) {
        return;
    }

    double min_d = (double)st.grad_min / 65536.0;
    double max_d = (double)st.grad_max / 65536.0;
    double def_d = (double)st.grad_def / 65536.0;
    double target_d = (effective_grade >= 0.0)
                          ? (def_d + effective_grade * (max_d - def_d))
                          : (def_d + effective_grade * (def_d - min_d));
    FT_Fixed target = (FT_Fixed)llround(target_d * 65536.0);
    if (target < st.grad_min) target = st.grad_min;
    if (target > st.grad_max) target = st.grad_max;

    bool want_active = (effective_grade != 0.0);
    if (!want_active && !vs.grad_applied) {
        return;
    }
    if (vs.grad_applied && fixed_near(target, vs.last_applied_grad)) {
        return;
    }

    FT_Fixed stack_coords[32];
    FT_Fixed *coords = stack_coords;
    if (st.num_axes > 32) {
        coords = (FT_Fixed *)calloc(st.num_axes, sizeof(FT_Fixed));
        if (!coords) return;
    }

    if (syms->FT_Get_Var_Design_Coordinates(face, st.num_axes, coords) != 0) {
        if (coords != stack_coords) free(coords);
        return;
    }

    FT_Fixed cur = coords[st.grad_axis_idx];
    bool is_def = fixed_near(cur, st.grad_def);
    bool is_ours = vs.grad_applied && fixed_near(cur, vs.last_applied_grad);
    if (!is_def && !is_ours) {
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, true);
        if (node) node->caller_set_grad = true;
        pthread_mutex_unlock(&g_live_mu);
        if (coords != stack_coords) free(coords);
        return;
    }

    if (cur != target) {
        coords[st.grad_axis_idx] = target;
        if (syms->FT_Set_Var_Design_Coordinates(face, st.num_axes, coords) == 0) {
            pthread_mutex_lock(&g_live_mu);
            macsmooth_face_live_t *node = live_find_or_create_locked(face, want_active);
            if (node) {
                node->grad_applied = want_active;
                node->last_applied_grad = target;
            }
            pthread_mutex_unlock(&g_live_mu);
            if (cfg->debug) {
                fprintf(stderr, "[macsmooth] GRAD face=\"%s\" grade=%.2f -> %.2f (range %.2f..%.2f)\n",
                        face->family_name ? face->family_name : "(null)", effective_grade,
                        (double)target / 65536.0, min_d, max_d);
            }
        }
    } else {
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, want_active);
        if (node) {
            node->grad_applied = want_active;
            node->last_applied_grad = target;
        }
        pthread_mutex_unlock(&g_live_mu);
    }

    if (coords != stack_coords) free(coords);
}

FT_Fixed macsmooth_yaxs_eval_table(const macsmooth_yaxs_pt_t *pts, size_t count,
                                   FT_Fixed cur_wght, FT_Fixed yaxs_min, FT_Fixed yaxs_max) {
    if (!pts || count == 0) return yaxs_min;
    FT_Fixed target;
    if (count == 1 || cur_wght <= pts[0].wght) {
        target = pts[0].yaxs;
    } else if (cur_wght >= pts[count - 1].wght) {
        target = pts[count - 1].yaxs;
    } else {
        target = pts[count - 1].yaxs;
        for (size_t i = 0; i + 1 < count; i++) {
            if (cur_wght >= pts[i].wght && cur_wght <= pts[i + 1].wght) {
                FT_Fixed w0 = pts[i].wght;
                FT_Fixed w1 = pts[i + 1].wght;
                if (w1 == w0) {
                    target = pts[i].yaxs;
                } else {
                    double t = ((double)cur_wght - (double)w0) / ((double)w1 - (double)w0);
                    double v = (double)pts[i].yaxs +
                               t * ((double)pts[i + 1].yaxs - (double)pts[i].yaxs);
                    target = (FT_Fixed)llround(v);
                }
                break;
            }
        }
    }
    if (yaxs_min <= yaxs_max) {
        if (target < yaxs_min) target = yaxs_min;
        if (target > yaxs_max) target = yaxs_max;
    }
    return target;
}

void macsmooth_yaxs_apply(FT_Face face, const macsmooth_config_t *cfg,
                          const macsmooth_ft_opsz_syms_t *syms) {
    if (!face || !cfg || !cfg->enabled || !cfg->yaxs_enable || !syms) return;
    if (!FT_HAS_MULTIPLE_MASTERS(face)) return;
    if (!syms->FT_Get_MM_Var || !syms->FT_Get_Var_Design_Coordinates ||
        !syms->FT_Set_Var_Design_Coordinates) {
        return;
    }

    face_cache_entry_t st;
    if (!ensure_opsz_probed(face, syms, &st)) return;
    face_var_state_t vs = get_var_state(face);
    if (!st.has_yaxs || !st.has_wght || st.yaxs_pt_count == 0 || vs.caller_set_yaxs ||
        st.num_axes == 0 || st.yaxs_axis_idx >= st.num_axes || st.wght_axis_idx >= st.num_axes) {
        return;
    }

    FT_Fixed stack_coords[32];
    FT_Fixed *coords = stack_coords;
    if (st.num_axes > 32) {
        coords = (FT_Fixed *)calloc(st.num_axes, sizeof(FT_Fixed));
        if (!coords) return;
    }

    if (syms->FT_Get_Var_Design_Coordinates(face, st.num_axes, coords) != 0) {
        if (coords != stack_coords) free(coords);
        return;
    }

    FT_Fixed cur_yaxs = coords[st.yaxs_axis_idx];
    bool is_def = fixed_near(cur_yaxs, st.yaxs_def);
    bool is_ours = vs.yaxs_applied && fixed_near(cur_yaxs, vs.last_applied_yaxs);
    if (!is_def && !is_ours) {
        /* Protects faces opened directly at a named instance (FT_New_Face(..., inst << 16)). */
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, true);
        if (node) node->caller_set_yaxs = true;
        pthread_mutex_unlock(&g_live_mu);
        if (coords != stack_coords) free(coords);
        return;
    }

    FT_Fixed cur_wght = coords[st.wght_axis_idx];
    FT_Fixed target = macsmooth_yaxs_eval_table(st.yaxs_pts, st.yaxs_pt_count, cur_wght,
                                                st.yaxs_min, st.yaxs_max);
    bool want_active = !fixed_near(target, st.yaxs_def);
    if (!want_active && !vs.yaxs_applied) {
        if (coords != stack_coords) free(coords);
        return;
    }

    if (cur_yaxs != target) {
        coords[st.yaxs_axis_idx] = target;
        if (syms->FT_Set_Var_Design_Coordinates(face, st.num_axes, coords) == 0) {
            pthread_mutex_lock(&g_live_mu);
            macsmooth_face_live_t *node = live_find_or_create_locked(face, want_active);
            if (node) {
                node->yaxs_applied = want_active;
                node->last_applied_yaxs = want_active ? target : 0;
            }
            pthread_mutex_unlock(&g_live_mu);
            if (cfg->debug) {
                fprintf(stderr,
                        "[macsmooth] YAXS face=\"%s\" wght=%.2f -> %.3f (range %.2f..%.2f)\n",
                        face->family_name ? face->family_name : "(null)",
                        (double)cur_wght / 65536.0, (double)target / 65536.0,
                        (double)st.yaxs_min / 65536.0, (double)st.yaxs_max / 65536.0);
            }
        }
    } else {
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, want_active);
        if (node) {
            node->yaxs_applied = want_active;
            node->last_applied_yaxs = want_active ? target : 0;
        }
        pthread_mutex_unlock(&g_live_mu);
    }

    if (coords != stack_coords) free(coords);
}

bool macsmooth_should_suppress_synth_bold(FT_Face face, const macsmooth_config_t *cfg,
                                          const macsmooth_ft_opsz_syms_t *syms) {
    if (!face || !cfg || !cfg->enabled || cfg->no_synth_bold == MACSMOOTH_SYNTH_BOLD_ALLOW) {
        return false;
    }
    if (cfg->no_synth_bold == MACSMOOTH_SYNTH_BOLD_BLOCK_ALL) {
        return true;
    }
    if ((face->style_flags & FT_STYLE_FLAG_BOLD) != 0) {
        return true;
    }
    if (FT_HAS_MULTIPLE_MASTERS(face) && syms) {
        face_cache_entry_t st;
        if (ensure_opsz_probed(face, syms, &st)) {
            return st.has_wght;
        }
    }
    return false;
}

macsmooth_face_live_t *macsmooth_face_live_get(FT_Face face, bool create) {
    if (!face) return NULL;
    ensure_filter_atfork();
    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node = live_find_or_create_locked(face, create);
    pthread_mutex_unlock(&g_live_mu);
    return node;
}

void macsmooth_face_live_add_ref(FT_Face face) {
    if (!face) return;
    ensure_filter_atfork();
    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node = live_find_or_create_locked(face, true);
    if (node && node->extra_refs < UINT_MAX) {
        node->extra_refs++;
    }
    pthread_mutex_unlock(&g_live_mu);
}

void macsmooth_face_live_set_transform(FT_Face face, const FT_Matrix *matrix) {
    if (!face) return;
    ensure_filter_atfork();
    double scale = 1.0;
    double l1_x = 1.0;
    double l1_y = 1.0;
    bool has_xform = false;
    if (matrix) {
        has_xform = true;
        double xx = (double)matrix->xx / 65536.0;
        double xy = (double)matrix->xy / 65536.0;
        double yx = (double)matrix->yx / 65536.0;
        double yy = (double)matrix->yy / 65536.0;
        double det = fabs(xx * yy - xy * yx);
        scale = isfinite(det) ? sqrt(det) : 1.0;
        if (!isfinite(scale)) scale = 1.0;
        l1_x = fabs(xx) + fabs(yx);
        l1_y = fabs(xy) + fabs(yy);
        if (!isfinite(l1_x)) l1_x = 1.0;
        if (!isfinite(l1_y)) l1_y = 1.0;
    }

    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node = live_find_or_create_locked(face, has_xform);
    if (node) {
        node->has_transform = has_xform;
        node->transform_scale = scale;
        node->transform_l1_x = l1_x;
        node->transform_l1_y = l1_y;
    }
    pthread_mutex_unlock(&g_live_mu);
}

double macsmooth_face_live_get_transform_scale(FT_Face face) {
    if (!face) return 1.0;
    ensure_filter_atfork();
    double scale = 1.0;
    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node = live_find_or_create_locked(face, false);
    if (node && node->has_transform) {
        scale = node->transform_scale;
    }
    pthread_mutex_unlock(&g_live_mu);
    return scale;
}

void macsmooth_face_live_get_transform_l1(FT_Face face, double *l1_x_out, double *l1_y_out) {
    double lx = 1.0;
    double ly = 1.0;
    if (face) {
        ensure_filter_atfork();
        pthread_mutex_lock(&g_live_mu);
        macsmooth_face_live_t *node = live_find_or_create_locked(face, false);
        if (node && node->has_transform) {
            lx = node->transform_l1_x;
            ly = node->transform_l1_y;
        }
        pthread_mutex_unlock(&g_live_mu);
    }
    if (l1_x_out) *l1_x_out = lx;
    if (l1_y_out) *l1_y_out = ly;
}

void macsmooth_face_live_mark_dilated(FT_Face face, FT_GlyphSlot slot, bool dilated) {
    if (!face) return;
    ensure_filter_atfork();
    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node = live_find_or_create_locked(face, dilated);
    if (node) {
        node->last_glyph_dilated = dilated;
        node->last_dilated_slot = dilated ? slot : NULL;
    }
    pthread_mutex_unlock(&g_live_mu);
}

bool macsmooth_face_live_take_dilated(FT_Face face, FT_GlyphSlot slot) {
    if (!face || !slot) return false;
    ensure_filter_atfork();
    bool was_dilated = false;
    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *node = live_find_or_create_locked(face, false);
    if (node) {
        if (node->last_glyph_dilated && node->last_dilated_slot == slot) {
            was_dilated = true;
        }
        node->last_glyph_dilated = false;
        node->last_dilated_slot = NULL;
    }
    pthread_mutex_unlock(&g_live_mu);
    return was_dilated;
}

static void free_live_node(macsmooth_face_live_t *dead, bool detach_slot) {
    if (!dead) return;
    if (detach_slot && dead->face && dead->face->glyph &&
        dead->face->glyph->outline.points == dead->outline_buf.points) {
        dead->face->glyph->outline.points = NULL;
        dead->face->glyph->outline.tags = NULL;
        dead->face->glyph->outline.contours = NULL;
        dead->face->glyph->outline.n_points = 0;
        dead->face->glyph->outline.n_contours = 0;
    }
    free(dead->outline_buf.points);
    free(dead->outline_buf.tags);
    free(dead->outline_buf.contours);
    free(dead);
}

void macsmooth_filter_release_face(FT_Face face) {
    if (!face) return;
    ensure_filter_atfork();
    pthread_mutex_lock(&g_live_mu);
    macsmooth_face_live_t *live = live_find_or_create_locked(face, false);
    if (live && live->extra_refs > 0) {
        live->extra_refs--;
        pthread_mutex_unlock(&g_live_mu);
        return;
    }
    pthread_mutex_unlock(&g_live_mu);

    macsmooth_filter_evict_face(face);
}

void macsmooth_filter_evict_face(FT_Face face) {
    if (!face) return;
    ensure_filter_atfork();
    pthread_mutex_lock(&g_cache_mu);
    for (size_t i = 0; i < FACE_CACHE_CAP; i++) {
        if (g_cache[i].in_use && g_cache[i].face == face) {
            free(g_cache[i].pua_bits);
            memset(&g_cache[i], 0, sizeof(g_cache[i]));
            break;
        }
    }
    pthread_mutex_unlock(&g_cache_mu);

    macsmooth_face_live_t *dead = NULL;
    pthread_mutex_lock(&g_live_mu);
    size_t idx = live_bucket_idx(face);
    macsmooth_face_live_t **pp = &g_live_buckets[idx];
    while (*pp) {
        if ((*pp)->face == face) {
            dead = *pp;
            *pp = dead->next;
            break;
        }
        pp = &(*pp)->next;
    }
    pthread_mutex_unlock(&g_live_mu);

    free_live_node(dead, true);
}

void macsmooth_filter_evict_library(FT_Library library) {
    if (!library) return;
    ensure_filter_atfork();
    pthread_mutex_lock(&g_cache_mu);
    for (size_t i = 0; i < FACE_CACHE_CAP; i++) {
        if (g_cache[i].in_use && g_cache[i].library == library) {
            free(g_cache[i].pua_bits);
            memset(&g_cache[i], 0, sizeof(g_cache[i]));
        }
    }
    pthread_mutex_unlock(&g_cache_mu);

    macsmooth_face_live_t *dead_list = NULL;
    pthread_mutex_lock(&g_live_mu);
    for (size_t b = 0; b < LIVE_BUCKETS; b++) {
        macsmooth_face_live_t **pp = &g_live_buckets[b];
        while (*pp) {
            macsmooth_face_live_t *cur = *pp;
            if (cur->library == library) {
                *pp = cur->next;
                cur->next = dead_list;
                dead_list = cur;
            } else {
                pp = &cur->next;
            }
        }
    }
    pthread_mutex_unlock(&g_live_mu);

    while (dead_list) {
        macsmooth_face_live_t *next = dead_list->next;
        free_live_node(dead_list, true);
        dead_list = next;
    }
}

void macsmooth_filter_invalidate_charmap(FT_Face face) {
    if (!face) return;
    ensure_filter_atfork();
    pthread_mutex_lock(&g_cache_mu);
    for (size_t i = 0; i < FACE_CACHE_CAP; i++) {
        if (g_cache[i].in_use && g_cache[i].face == face) {
            free(g_cache[i].pua_bits);
            g_cache[i].pua_bits = NULL;
            g_cache[i].pua_built = false;
            break;
        }
    }
    pthread_mutex_unlock(&g_cache_mu);
}
