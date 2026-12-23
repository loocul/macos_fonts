/* SPDX-License-Identifier: MIT */
#ifndef MACSMOOTH_FILTER_H
#define MACSMOOTH_FILTER_H

#include <stdbool.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H

#include "config.h"

#if (FREETYPE_MAJOR > 2) || \
    (FREETYPE_MAJOR == 2 && (FREETYPE_MINOR > 13 || (FREETYPE_MINOR == 13 && FREETYPE_PATCH >= 3)))
typedef unsigned short macsmooth_ft_contour_t;
#else
typedef short macsmooth_ft_contour_t;
#endif

typedef struct {
    const char *(*FT_Get_Font_Format)(FT_Face face);
    FT_Error (*FT_Property_Get)(FT_Library library, const FT_String *module_name,
                                const FT_String *property_name, void *value);
    FT_ULong (*FT_Get_Next_Char)(FT_Face face, FT_ULong char_code, FT_UInt *agindex);
} macsmooth_ft_filter_syms_t;

typedef struct {
    FT_Error (*FT_Get_MM_Var)(FT_Face face, FT_MM_Var **amaster);
    FT_Error (*FT_Done_MM_Var)(FT_Library library, FT_MM_Var *amaster);
    FT_Error (*FT_Get_Var_Design_Coordinates)(FT_Face face, FT_UInt num_coords, FT_Fixed *coords);
    FT_Error (*FT_Set_Var_Design_Coordinates)(FT_Face face, FT_UInt num_coords, FT_Fixed *coords);
} macsmooth_ft_opsz_syms_t;

/** Return true if charcode lies in Unicode Private Use Area ranges. */
bool macsmooth_is_pua_codepoint(FT_ULong cp);

/** Return true if glyph_index on face must be skipped from outline dilation. */
bool macsmooth_filter_check_glyph(FT_Face face, FT_UInt glyph_index, FT_Library lib,
                                  const macsmooth_config_t *cfg,
                                  const macsmooth_ft_filter_syms_t *syms);

/** Auto-bind variable font 'opsz' axis from logical_pt (clamped to axis [min, max]). */
void macsmooth_opsz_apply(FT_Face face, double logical_pt, const macsmooth_config_t *cfg,
                          const macsmooth_ft_opsz_syms_t *syms);

#define MACSMOOTH_MAX_YAXS_PTS 32

typedef struct {
    FT_Fixed wght;
    FT_Fixed yaxs;
} macsmooth_yaxs_pt_t;

/** Evaluate piecewise-linear YAXS target from sorted named-instance (wght, YAXS) knots. */
FT_Fixed macsmooth_yaxs_eval_table(const macsmooth_yaxs_pt_t *pts, size_t count,
                                   FT_Fixed cur_wght, FT_Fixed yaxs_min, FT_Fixed yaxs_max);

/** Auto-bind variable font 'GRAD' optical grade axis from effective_grade in [-1.0, 1.0]. */
void macsmooth_grad_apply(FT_Face face, double effective_grade, const macsmooth_config_t *cfg,
                          const macsmooth_ft_opsz_syms_t *syms);

/** Auto-interpolate hidden 'YAXS' from fvar named instances when caller drives 'wght' directly. */
void macsmooth_yaxs_apply(FT_Face face, const macsmooth_config_t *cfg,
                          const macsmooth_ft_opsz_syms_t *syms);

/** Return true if FT_GlyphSlot_Embolden should be suppressed on face under cfg->no_synth_bold. */
bool macsmooth_should_suppress_synth_bold(FT_Face face, const macsmooth_config_t *cfg,
                                          const macsmooth_ft_opsz_syms_t *syms);

/** Record whether caller explicitly set 'opsz'/'GRAD' via FT_Set_Var_Design_Coordinates. */
void macsmooth_opsz_note_caller_design_coords(FT_Face face, FT_UInt num_coords,
                                              const FT_Fixed *coords,
                                              const macsmooth_ft_opsz_syms_t *syms);

/** Record caller blend coordinate override/reset via FT_Set_Var_Blend_Coordinates. */
void macsmooth_opsz_note_caller_blend_coords(FT_Face face, FT_UInt num_coords,
                                             const FT_Fixed *coords);

/** Record named instance selection/reset via FT_Set_Named_Instance. */
void macsmooth_opsz_note_named_instance(FT_Face face, FT_UInt instance_index,
                                        const macsmooth_ft_opsz_syms_t *syms);

/** Increment reference count when caller invokes FT_Reference_Face. */
void macsmooth_face_live_add_ref(FT_Face face);

/** Decrement refcount on FT_Done_Face; evict cached metadata and live buffers when it hits 0. */
void macsmooth_filter_release_face(FT_Face face);

/** Evict cached metadata and live buffers for face unconditionally. */
void macsmooth_filter_evict_face(FT_Face face);

/** Evict all cached metadata and live buffers belonging to library on FT_Done_FreeType. */
void macsmooth_filter_evict_library(FT_Library library);

/** Invalidate the cached PUA bitset after the face's active charmap changes. */
void macsmooth_filter_invalidate_charmap(FT_Face face);

typedef struct {
    FT_Vector *points;
    unsigned char *tags;
    macsmooth_ft_contour_t *contours;
    size_t points_cap;
    size_t contours_cap;
} macsmooth_outline_buf_t;

typedef struct macsmooth_face_live {
    FT_Face face;
    FT_Library library;
    unsigned int extra_refs;
    macsmooth_outline_buf_t outline_buf;
    bool has_transform;
    double transform_scale;
    double transform_l1_x;
    double transform_l1_y;
    bool last_glyph_dilated;
    FT_GlyphSlot last_dilated_slot;
    bool caller_set_opsz;
    bool opsz_applied;
    FT_Fixed last_applied_opsz;
    bool caller_set_grad;
    bool grad_applied;
    FT_Fixed last_applied_grad;
    bool caller_set_yaxs;
    bool yaxs_applied;
    FT_Fixed last_applied_yaxs;
    struct macsmooth_face_live *next;
} macsmooth_face_live_t;

/** Lookup or create per-face live state (lifetime bound strictly to FT_Done_Face). */
macsmooth_face_live_t *macsmooth_face_live_get(FT_Face face, bool create);

/** Update per-face affine transform scale from FT_Set_Transform matrix (NULL resets to 1.0). */
void macsmooth_face_live_set_transform(FT_Face face, const FT_Matrix *matrix);

/** Return current affine scale factor for face (1.0 when unset). */
double macsmooth_face_live_get_transform_scale(FT_Face face);

/** Return per-axis L1 row-norm transform factors (|xx|+|yx|, |xy|+|yy|), (1.0, 1.0) when unset. */
void macsmooth_face_live_get_transform_l1(FT_Face face, double *l1_x_out, double *l1_y_out);

/** Record whether the last loaded glyph on slot was dilated. */
void macsmooth_face_live_mark_dilated(FT_Face face, FT_GlyphSlot slot, bool dilated);

/** Atomically consume and clear last_glyph_dilated when matching slot. */
bool macsmooth_face_live_take_dilated(FT_Face face, FT_GlyphSlot slot);

#endif
