/* SPDX-License-Identifier: MIT */
#include <dlfcn.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_MODULE_H
#include FT_SYNTHESIS_H
#include FT_MULTIPLE_MASTERS_H

#include "config.h"
#include "dilation.h"
#include "filter.h"
#include "fir_filter.h"
#include "outline_dilate.h"
#include "theme.h"

#define EXPORT __attribute__((visibility("default")))

typedef FT_Error (*fn_FT_Load_Glyph_t)(FT_Face, FT_UInt, FT_Int32);
typedef FT_Error (*fn_FT_Load_Char_t)(FT_Face, FT_ULong, FT_Int32);
typedef FT_Error (*fn_FT_Render_Glyph_t)(FT_GlyphSlot, FT_Render_Mode);
typedef FT_Error (*fn_FT_Outline_EmboldenXY_t)(FT_Outline *, FT_Pos, FT_Pos);
typedef void (*fn_FT_Outline_Translate_t)(const FT_Outline *, FT_Pos, FT_Pos);
typedef FT_UInt (*fn_FT_Get_Char_Index_t)(FT_Face, FT_ULong);
typedef FT_Error (*fn_FT_Set_Charmap_t)(FT_Face, FT_CharMap);
typedef FT_Error (*fn_FT_Reference_Face_t)(FT_Face);
typedef FT_Error (*fn_FT_Done_Face_t)(FT_Face);
typedef FT_Error (*fn_FT_Done_FreeType_t)(FT_Library);
typedef FT_Error (*fn_FT_Set_Char_Size_t)(FT_Face, FT_F26Dot6, FT_F26Dot6, FT_UInt, FT_UInt);
typedef FT_Error (*fn_FT_Request_Size_t)(FT_Face, FT_Size_Request);
typedef FT_Error (*fn_FT_Set_Var_Design_Coordinates_t)(FT_Face, FT_UInt, FT_Fixed *);
typedef FT_Error (*fn_FT_Set_Var_Blend_Coordinates_t)(FT_Face, FT_UInt, FT_Fixed *);
typedef FT_Error (*fn_FT_Set_MM_Design_Coordinates_t)(FT_Face, FT_UInt, FT_Long *);
typedef FT_Error (*fn_FT_Set_Named_Instance_t)(FT_Face, FT_UInt);
typedef void (*fn_FT_Set_Transform_t)(FT_Face, FT_Matrix *, FT_Vector *);
typedef void (*fn_FT_GlyphSlot_Embolden_t)(FT_GlyphSlot);

static struct {
    fn_FT_Load_Glyph_t FT_Load_Glyph;
    fn_FT_Load_Char_t FT_Load_Char;
    fn_FT_Render_Glyph_t FT_Render_Glyph;
    fn_FT_Outline_EmboldenXY_t FT_Outline_EmboldenXY;
    fn_FT_Outline_Translate_t FT_Outline_Translate;
    fn_FT_Get_Char_Index_t FT_Get_Char_Index;
    fn_FT_Set_Charmap_t FT_Set_Charmap;
    fn_FT_Reference_Face_t FT_Reference_Face;
    fn_FT_Done_Face_t FT_Done_Face;
    fn_FT_Done_FreeType_t FT_Done_FreeType;
    fn_FT_Set_Char_Size_t FT_Set_Char_Size;
    fn_FT_Request_Size_t FT_Request_Size;
    fn_FT_Set_Var_Design_Coordinates_t FT_Set_Var_Design_Coordinates;
    fn_FT_Set_Var_Blend_Coordinates_t FT_Set_Var_Blend_Coordinates;
    fn_FT_Set_MM_Design_Coordinates_t FT_Set_MM_Design_Coordinates;
    fn_FT_Set_Named_Instance_t FT_Set_Named_Instance;
    fn_FT_Set_Transform_t FT_Set_Transform;
    fn_FT_GlyphSlot_Embolden_t FT_GlyphSlot_Embolden;
    macsmooth_ft_filter_syms_t filter_syms;
    macsmooth_ft_opsz_syms_t opsz_syms;
    macsmooth_outline_syms_t outline_syms;
    macsmooth_fir_syms_t fir_syms;
} g_real;

static pthread_once_t g_syms_once = PTHREAD_ONCE_INIT;
static _Thread_local int tl_in_hook = 0;
static _Thread_local int tl_in_opsz = 0;

static void *resolve_ft_sym(const char *name) {
    void *p = dlsym(RTLD_NEXT, name);
    if (!p) {
        static void *ft_handle = NULL;
        if (!ft_handle) {
            ft_handle = dlopen("libfreetype.so.6", RTLD_LAZY | RTLD_NOLOAD);
        }
        if (ft_handle) p = dlsym(ft_handle, name);
    }
    return p;
}

static void resolve_syms_once(void) {
    g_real.FT_Load_Glyph = (fn_FT_Load_Glyph_t)resolve_ft_sym("FT_Load_Glyph");
    g_real.FT_Load_Char = (fn_FT_Load_Char_t)resolve_ft_sym("FT_Load_Char");
    g_real.FT_Render_Glyph = (fn_FT_Render_Glyph_t)resolve_ft_sym("FT_Render_Glyph");
    g_real.FT_Outline_EmboldenXY = (fn_FT_Outline_EmboldenXY_t)resolve_ft_sym("FT_Outline_EmboldenXY");
    g_real.FT_Outline_Translate = (fn_FT_Outline_Translate_t)resolve_ft_sym("FT_Outline_Translate");
    g_real.FT_Get_Char_Index = (fn_FT_Get_Char_Index_t)resolve_ft_sym("FT_Get_Char_Index");
    g_real.FT_Set_Charmap = (fn_FT_Set_Charmap_t)resolve_ft_sym("FT_Set_Charmap");
    g_real.FT_Reference_Face = (fn_FT_Reference_Face_t)resolve_ft_sym("FT_Reference_Face");
    g_real.FT_Done_Face = (fn_FT_Done_Face_t)resolve_ft_sym("FT_Done_Face");
    g_real.FT_Done_FreeType = (fn_FT_Done_FreeType_t)resolve_ft_sym("FT_Done_FreeType");
    g_real.FT_Set_Char_Size = (fn_FT_Set_Char_Size_t)resolve_ft_sym("FT_Set_Char_Size");
    g_real.FT_Request_Size = (fn_FT_Request_Size_t)resolve_ft_sym("FT_Request_Size");
    g_real.FT_Set_Var_Design_Coordinates =
        (fn_FT_Set_Var_Design_Coordinates_t)resolve_ft_sym("FT_Set_Var_Design_Coordinates");
    g_real.FT_Set_Var_Blend_Coordinates =
        (fn_FT_Set_Var_Blend_Coordinates_t)resolve_ft_sym("FT_Set_Var_Blend_Coordinates");
    g_real.FT_Set_MM_Design_Coordinates =
        (fn_FT_Set_MM_Design_Coordinates_t)resolve_ft_sym("FT_Set_MM_Design_Coordinates");
    g_real.FT_Set_Named_Instance =
        (fn_FT_Set_Named_Instance_t)resolve_ft_sym("FT_Set_Named_Instance");
    g_real.FT_Set_Transform = (fn_FT_Set_Transform_t)resolve_ft_sym("FT_Set_Transform");
    g_real.FT_GlyphSlot_Embolden =
        (fn_FT_GlyphSlot_Embolden_t)resolve_ft_sym("FT_GlyphSlot_Embolden");
    g_real.filter_syms.FT_Get_Font_Format =
        (const char *(*)(FT_Face))resolve_ft_sym("FT_Get_Font_Format");
    g_real.filter_syms.FT_Property_Get =
        (FT_Error (*)(FT_Library, const FT_String *, const FT_String *, void *))
            resolve_ft_sym("FT_Property_Get");
    g_real.filter_syms.FT_Get_Next_Char =
        (FT_ULong (*)(FT_Face, FT_ULong, FT_UInt *))resolve_ft_sym("FT_Get_Next_Char");
    g_real.opsz_syms.FT_Get_MM_Var =
        (FT_Error (*)(FT_Face, FT_MM_Var **))resolve_ft_sym("FT_Get_MM_Var");
    g_real.opsz_syms.FT_Done_MM_Var =
        (FT_Error (*)(FT_Library, FT_MM_Var *))resolve_ft_sym("FT_Done_MM_Var");
    g_real.opsz_syms.FT_Get_Var_Design_Coordinates =
        (FT_Error (*)(FT_Face, FT_UInt, FT_Fixed *))
            resolve_ft_sym("FT_Get_Var_Design_Coordinates");
    g_real.opsz_syms.FT_Set_Var_Design_Coordinates = g_real.FT_Set_Var_Design_Coordinates;
    g_real.outline_syms.FT_Outline_Decompose =
        (FT_Error (*)(FT_Outline *, const FT_Outline_Funcs *, void *))
            resolve_ft_sym("FT_Outline_Decompose");
    g_real.outline_syms.FT_Outline_Get_BBox =
        (FT_Error (*)(FT_Outline *, FT_BBox *))resolve_ft_sym("FT_Outline_Get_BBox");
    g_real.outline_syms.FT_Outline_Get_CBox =
        (void (*)(const FT_Outline *, FT_BBox *))resolve_ft_sym("FT_Outline_Get_CBox");
    g_real.fir_syms.FT_Outline_Get_BBox = g_real.outline_syms.FT_Outline_Get_BBox;
    g_real.fir_syms.FT_Outline_Get_CBox = g_real.outline_syms.FT_Outline_Get_CBox;
    g_real.fir_syms.FT_Outline_Get_Bitmap =
        (FT_Error (*)(FT_Library, FT_Outline *, const FT_Bitmap *))
            resolve_ft_sym("FT_Outline_Get_Bitmap");
    g_real.fir_syms.FT_GlyphSlot_Own_Bitmap =
        (FT_Error (*)(FT_GlyphSlot))resolve_ft_sym("FT_GlyphSlot_Own_Bitmap");
}

static bool should_bypass_load(FT_Face face, FT_Int32 load_flags, const macsmooth_config_t *cfg) {
    if (!cfg->enabled || tl_in_hook || !face || !face->size) return true;
    if (load_flags & (FT_LOAD_NO_SCALE | FT_LOAD_MONOCHROME | FT_LOAD_NO_RECURSE)) return true;
    if (FT_LOAD_TARGET_MODE(load_flags) == FT_RENDER_MODE_MONO) return true;
    if (cfg->only_hintnone && !(load_flags & FT_LOAD_NO_HINTING)) return true;
    return false;
}

static double effective_ppem(FT_Face face) {
    double xp = (double)face->size->metrics.x_ppem;
    double yp = (double)face->size->metrics.y_ppem;
    if (xp > 0.0 && yp > 0.0) return sqrt(xp * yp);
    return (yp > 0.0) ? yp : xp;
}

static bool apply_outline_dilation(FT_Face face, FT_UInt glyph_index, FT_Int32 load_flags,
                                   const macsmooth_config_t *cfg,
                                   macsmooth_theme_state_t theme_st) {
    FT_GlyphSlot slot = face->glyph;
    if (!slot || slot->format != FT_GLYPH_FORMAT_OUTLINE ||
        slot->outline.n_points <= 0 || slot->outline.n_contours <= 0) {
        return false;
    }
    if (macsmooth_filter_check_glyph(face, glyph_index, slot->library, cfg, &g_real.filter_syms)) {
        return false;
    }

    double xp = (double)face->size->metrics.x_ppem;
    double yp = (double)face->size->metrics.y_ppem;
    if (xp <= 0.0) xp = yp;
    if (yp <= 0.0) yp = xp;

    double tscale = 1.0;
    double l1_x = 1.0;
    double l1_y = 1.0;
    if (!(load_flags & FT_LOAD_IGNORE_TRANSFORM)) {
        tscale = macsmooth_face_live_get_transform_scale(face);
        macsmooth_face_live_get_transform_l1(face, &l1_x, &l1_y);
    }
    if (xp * l1_x > MACSMOOTH_MAX_BITMAP_SPAN_PX || yp * l1_y > MACSMOOTH_MAX_BITMAP_SPAN_PX) {
        return false;
    }

    double ppem = effective_ppem(face) * tscale;
    int eff_level = macsmooth_theme_effective_level(cfg, theme_st);
    macsmooth_dilation_t dil = macsmooth_compute_dilation_level(ppem, eff_level, cfg);
    if (dil.x_strength <= 0 && dil.y_strength <= 0) return false;

    const FT_Pos orig_hori_adv = slot->metrics.horiAdvance;
    const FT_Pos orig_vert_adv = slot->metrics.vertAdvance;
    const FT_Pos orig_adv_x = slot->advance.x;
    const FT_Pos orig_adv_y = slot->advance.y;
    const FT_Fixed orig_lin_hori_adv = slot->linearHoriAdvance;
    const FT_Fixed orig_lin_vert_adv = slot->linearVertAdvance;

    bool dilated = false;
    if (cfg->use_cg_dilator) {
        macsmooth_face_live_t *live = macsmooth_face_live_get(face, true);
        if (live && macsmooth_outline_dilate_cg(&slot->outline, &live->outline_buf, dil.dx_px,
                                                dil.dy_px, cfg->center_x, &g_real.outline_syms)) {
            FT_BBox bbox;
            if (g_real.outline_syms.FT_Outline_Get_BBox &&
                g_real.outline_syms.FT_Outline_Get_BBox(&slot->outline, &bbox) == 0) {
                slot->metrics.width = bbox.xMax - bbox.xMin;
                slot->metrics.height = bbox.yMax - bbox.yMin;
                slot->metrics.horiBearingX = bbox.xMin;
                slot->metrics.horiBearingY = bbox.yMax;
            } else if (g_real.outline_syms.FT_Outline_Get_CBox) {
                g_real.outline_syms.FT_Outline_Get_CBox(&slot->outline, &bbox);
                slot->metrics.width = bbox.xMax - bbox.xMin;
                slot->metrics.height = bbox.yMax - bbox.yMin;
                slot->metrics.horiBearingX = bbox.xMin;
                slot->metrics.horiBearingY = bbox.yMax;
            }
            dilated = true;
        }
    }

    if (!dilated && g_real.FT_Outline_EmboldenXY) {
        if (g_real.FT_Outline_EmboldenXY(&slot->outline, dil.x_strength, dil.y_strength) == 0) {
            if (cfg->center_x && dil.x_strength > 0 && g_real.FT_Outline_Translate) {
                FT_Pos shift_x = -(dil.x_strength / 2);
                g_real.FT_Outline_Translate(&slot->outline, shift_x, 0);
                slot->metrics.horiBearingX += shift_x;
            }
            slot->metrics.width += dil.x_strength;
            slot->metrics.height += dil.y_strength;
            slot->metrics.horiBearingY += dil.y_strength;
            dilated = true;
        }
    }

    /* Preserve horizontal and vertical glyph advances unconditionally. */
    slot->metrics.horiAdvance = orig_hori_adv;
    slot->metrics.vertAdvance = orig_vert_adv;
    slot->advance.x = orig_adv_x;
    slot->advance.y = orig_adv_y;
    slot->linearHoriAdvance = orig_lin_hori_adv;
    slot->linearVertAdvance = orig_lin_vert_adv;
    macsmooth_face_live_mark_dilated(face, slot, dilated);
    return dilated;
}

EXPORT FT_Error FT_Load_Glyph(FT_Face face, FT_UInt glyph_index, FT_Int32 load_flags) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Load_Glyph) return FT_Err_Unimplemented_Feature;

    const macsmooth_config_t *cfg = macsmooth_config_get();
    if (should_bypass_load(face, load_flags, cfg)) {
        if (face) macsmooth_face_live_mark_dilated(face, NULL, false);
        return g_real.FT_Load_Glyph(face, glyph_index, load_flags);
    }

    macsmooth_face_live_mark_dilated(face, NULL, false);
    macsmooth_theme_state_t theme_st = macsmooth_theme_get(cfg);
    if (!tl_in_opsz && FT_HAS_MULTIPLE_MASTERS(face)) {
        double eff_grade = macsmooth_theme_effective_grade(cfg, theme_st);
        tl_in_opsz = 1;
        macsmooth_grad_apply(face, eff_grade, cfg, &g_real.opsz_syms);
        macsmooth_yaxs_apply(face, cfg, &g_real.opsz_syms);
        tl_in_opsz = 0;
    }
    tl_in_hook = 1;
    const FT_Int32 stripped_flags =
        g_real.FT_Render_Glyph ? (load_flags & ~FT_LOAD_RENDER) : load_flags;
    FT_Error err = g_real.FT_Load_Glyph(face, glyph_index, stripped_flags);
    if (err == 0) {
        bool dilated = apply_outline_dilation(face, glyph_index, load_flags, cfg, theme_st);
        if ((load_flags & FT_LOAD_RENDER) && g_real.FT_Render_Glyph) {
            macsmooth_face_live_mark_dilated(face, NULL, false);
            FT_Render_Mode mode = FT_LOAD_TARGET_MODE(load_flags);
            if (dilated && cfg->fir_enable &&
                (mode == FT_RENDER_MODE_NORMAL || mode == FT_RENDER_MODE_LIGHT)) {
                err = macsmooth_render_fir(face->glyph, mode, cfg->vfir_enable, &g_real.fir_syms);
                if (err != 0) {
                    err = g_real.FT_Render_Glyph(face->glyph, mode);
                }
            } else {
                err = g_real.FT_Render_Glyph(face->glyph, mode);
            }
        }
    }
    tl_in_hook = 0;
    return err;
}

EXPORT FT_Error FT_Load_Char(FT_Face face, FT_ULong char_code, FT_Int32 load_flags) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Load_Char) return FT_Err_Unimplemented_Feature;

    const macsmooth_config_t *cfg = macsmooth_config_get();
    if (should_bypass_load(face, load_flags, cfg) || !g_real.FT_Get_Char_Index || !g_real.FT_Load_Glyph) {
        if (face) macsmooth_face_live_mark_dilated(face, NULL, false);
        return g_real.FT_Load_Char(face, char_code, load_flags);
    }

    if (face->charmap && face->charmap->encoding == FT_ENCODING_UNICODE &&
        macsmooth_is_pua_codepoint(char_code)) {
        macsmooth_face_live_mark_dilated(face, NULL, false);
        tl_in_hook = 1;
        FT_Error err = g_real.FT_Load_Char(face, char_code, load_flags);
        tl_in_hook = 0;
        return err;
    }

    FT_UInt gid = face->charmap ? g_real.FT_Get_Char_Index(face, char_code) : (FT_UInt)char_code;
    return FT_Load_Glyph(face, gid, load_flags);
}

EXPORT FT_Error FT_Render_Glyph(FT_GlyphSlot slot, FT_Render_Mode render_mode) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Render_Glyph) return FT_Err_Unimplemented_Feature;

    const macsmooth_config_t *cfg = macsmooth_config_get();
    if (!cfg->enabled || !cfg->fir_enable || tl_in_hook || !slot || !slot->face ||
        slot->format != FT_GLYPH_FORMAT_OUTLINE ||
        (render_mode != FT_RENDER_MODE_NORMAL && render_mode != FT_RENDER_MODE_LIGHT)) {
        return g_real.FT_Render_Glyph(slot, render_mode);
    }

    if (!macsmooth_face_live_take_dilated(slot->face, slot)) {
        return g_real.FT_Render_Glyph(slot, render_mode);
    }

    tl_in_hook = 1;
    FT_Error err = macsmooth_render_fir(slot, render_mode, cfg->vfir_enable, &g_real.fir_syms);
    if (err != 0) {
        err = g_real.FT_Render_Glyph(slot, render_mode);
    }
    tl_in_hook = 0;
    return err;
}

EXPORT void FT_Set_Transform(FT_Face face, FT_Matrix *matrix, FT_Vector *delta) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (g_real.FT_Set_Transform) {
        g_real.FT_Set_Transform(face, matrix, delta);
    }
    macsmooth_face_live_set_transform(face, matrix);
}

EXPORT void FT_GlyphSlot_Embolden(FT_GlyphSlot slot) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!slot || !g_real.FT_GlyphSlot_Embolden) return;

    const macsmooth_config_t *cfg = macsmooth_config_get();
    if (!cfg->enabled || tl_in_opsz) {
        g_real.FT_GlyphSlot_Embolden(slot);
        return;
    }

    tl_in_opsz = 1;
    bool suppress = macsmooth_should_suppress_synth_bold(slot->face, cfg, &g_real.opsz_syms);
    tl_in_opsz = 0;

    if (suppress) {
        if (cfg->debug) {
            fprintf(stderr,
                    "[macsmooth] suppressed FT_GlyphSlot_Embolden face=\"%s\" style=\"%s\"\n",
                    (slot->face && slot->face->family_name) ? slot->face->family_name : "(null)",
                    (slot->face && slot->face->style_name) ? slot->face->style_name : "(null)");
        }
        return;
    }

    g_real.FT_GlyphSlot_Embolden(slot);
}

EXPORT FT_Error FT_Reference_Face(FT_Face face) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Reference_Face) return FT_Err_Unimplemented_Feature;
    FT_Error err = g_real.FT_Reference_Face(face);
    if (err == 0) {
        macsmooth_face_live_add_ref(face);
    }
    return err;
}

EXPORT FT_Error FT_Done_Face(FT_Face face) {
    pthread_once(&g_syms_once, resolve_syms_once);
    macsmooth_filter_release_face(face);
    if (!g_real.FT_Done_Face) return FT_Err_Unimplemented_Feature;
    return g_real.FT_Done_Face(face);
}

EXPORT FT_Error FT_Done_FreeType(FT_Library library) {
    pthread_once(&g_syms_once, resolve_syms_once);
    macsmooth_filter_evict_library(library);
    if (!g_real.FT_Done_FreeType) return FT_Err_Unimplemented_Feature;
    return g_real.FT_Done_FreeType(library);
}

static double derive_logical_pt(FT_F26Dot6 width, FT_F26Dot6 height, FT_UInt hdpi, FT_UInt vdpi,
                                bool zero_dpi_is_pixels) {
    FT_F26Dot6 dim = (height != 0) ? height : width;
    FT_UInt dpi = (height != 0) ? vdpi : hdpi;
    if (dim <= 0) return 0.0;
    if (dpi == 0 && zero_dpi_is_pixels) return 0.0;

    double raw = (double)dim / 64.0;
    if (raw >= 500.0) return 0.0;
    if (dpi == 0 || dpi == 72) return raw * 0.75;
    return raw;
}

EXPORT FT_Error FT_Set_Char_Size(FT_Face face, FT_F26Dot6 char_width, FT_F26Dot6 char_height,
                                 FT_UInt horz_resolution, FT_UInt vert_resolution) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Set_Char_Size) return FT_Err_Unimplemented_Feature;

    const macsmooth_config_t *cfg = macsmooth_config_get();
    if (!cfg->enabled || tl_in_opsz) {
        return g_real.FT_Set_Char_Size(face, char_width, char_height, horz_resolution,
                                       vert_resolution);
    }

    tl_in_opsz = 1;
    FT_Error err = g_real.FT_Set_Char_Size(face, char_width, char_height, horz_resolution,
                                           vert_resolution);
    if (err == 0) {
        if (cfg->opsz_enable) {
            double pt =
                derive_logical_pt(char_width, char_height, horz_resolution, vert_resolution, false);
            if (pt > 0.0) {
                macsmooth_opsz_apply(face, pt, cfg, &g_real.opsz_syms);
            }
        }
        double eff_grade = macsmooth_theme_effective_grade(cfg, macsmooth_theme_get(cfg));
        macsmooth_grad_apply(face, eff_grade, cfg, &g_real.opsz_syms);
    }
    tl_in_opsz = 0;
    return err;
}

EXPORT FT_Error FT_Request_Size(FT_Face face, FT_Size_Request req) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Request_Size) return FT_Err_Unimplemented_Feature;

    const macsmooth_config_t *cfg = macsmooth_config_get();
    if (!cfg->enabled || tl_in_opsz || !req) {
        return g_real.FT_Request_Size(face, req);
    }

    tl_in_opsz = 1;
    FT_Error err = g_real.FT_Request_Size(face, req);
    if (err == 0 &&
        (req->type == FT_SIZE_REQUEST_TYPE_NOMINAL || req->type == FT_SIZE_REQUEST_TYPE_REAL_DIM)) {
        if (cfg->opsz_enable) {
            double pt = derive_logical_pt(req->width, req->height, req->horiResolution,
                                          req->vertResolution, true);
            if (pt > 0.0) {
                macsmooth_opsz_apply(face, pt, cfg, &g_real.opsz_syms);
            }
        }
        double eff_grade = macsmooth_theme_effective_grade(cfg, macsmooth_theme_get(cfg));
        macsmooth_grad_apply(face, eff_grade, cfg, &g_real.opsz_syms);
    }
    tl_in_opsz = 0;
    return err;
}

EXPORT FT_Error FT_Set_Charmap(FT_Face face, FT_CharMap charmap) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Set_Charmap) return FT_Err_Unimplemented_Feature;

    FT_Error err = g_real.FT_Set_Charmap(face, charmap);
    if (err == 0) {
        macsmooth_filter_invalidate_charmap(face);
    }
    return err;
}

EXPORT FT_Error FT_Set_Var_Design_Coordinates(FT_Face face, FT_UInt num_coords, FT_Fixed *coords) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Set_Var_Design_Coordinates) return FT_Err_Unimplemented_Feature;

    if (tl_in_opsz) {
        return g_real.FT_Set_Var_Design_Coordinates(face, num_coords, coords);
    }

    tl_in_opsz = 1;
    FT_Error err = g_real.FT_Set_Var_Design_Coordinates(face, num_coords, coords);
    if (err == 0) {
        macsmooth_opsz_note_caller_design_coords(face, num_coords, coords, &g_real.opsz_syms);
        macsmooth_yaxs_apply(face, macsmooth_config_get(), &g_real.opsz_syms);
    }
    tl_in_opsz = 0;
    return err;
}

EXPORT FT_Error FT_Set_Var_Blend_Coordinates(FT_Face face, FT_UInt num_coords, FT_Fixed *coords) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Set_Var_Blend_Coordinates) return FT_Err_Unimplemented_Feature;

    if (tl_in_opsz) {
        return g_real.FT_Set_Var_Blend_Coordinates(face, num_coords, coords);
    }

    tl_in_opsz = 1;
    FT_Error err = g_real.FT_Set_Var_Blend_Coordinates(face, num_coords, coords);
    if (err == 0) {
        macsmooth_opsz_note_caller_blend_coords(face, num_coords, coords);
    }
    tl_in_opsz = 0;
    return err;
}

EXPORT FT_Error FT_Set_MM_Design_Coordinates(FT_Face face, FT_UInt num_coords, FT_Long *coords) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Set_MM_Design_Coordinates) return FT_Err_Unimplemented_Feature;

    if (tl_in_opsz) {
        return g_real.FT_Set_MM_Design_Coordinates(face, num_coords, coords);
    }

    tl_in_opsz = 1;
    FT_Error err = g_real.FT_Set_MM_Design_Coordinates(face, num_coords, coords);
    if (err == 0) {
        if (num_coords == 0 || !coords) {
            macsmooth_opsz_note_caller_design_coords(face, 0, NULL, &g_real.opsz_syms);
        } else {
            FT_Fixed fixed_coords[32];
            FT_UInt n = (num_coords > 32) ? 32 : num_coords;
            for (FT_UInt i = 0; i < n; i++) {
                FT_Long v = coords[i];
                if (v > 32767) v = 32767;
                else if (v < -32768) v = -32768;
                fixed_coords[i] = (FT_Fixed)((uint32_t)(int32_t)v << 16);
            }
            macsmooth_opsz_note_caller_design_coords(face, n, fixed_coords, &g_real.opsz_syms);
        }
        macsmooth_yaxs_apply(face, macsmooth_config_get(), &g_real.opsz_syms);
    }
    tl_in_opsz = 0;
    return err;
}

EXPORT FT_Error FT_Set_Named_Instance(FT_Face face, FT_UInt instance_index) {
    pthread_once(&g_syms_once, resolve_syms_once);
    if (!g_real.FT_Set_Named_Instance) return FT_Err_Unimplemented_Feature;

    if (tl_in_opsz) {
        return g_real.FT_Set_Named_Instance(face, instance_index);
    }

    tl_in_opsz = 1;
    FT_Error err = g_real.FT_Set_Named_Instance(face, instance_index);
    if (err == 0) {
        macsmooth_opsz_note_named_instance(face, instance_index, &g_real.opsz_syms);
    }
    tl_in_opsz = 0;
    return err;
}
