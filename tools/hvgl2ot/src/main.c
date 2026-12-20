/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "backend_glyf.h"
#include "backend_varc.h"
#include "hvgl.h"
#include "sfnt.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef HVGL2OT_HAVE_FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_OUTLINE_H
#endif

#ifdef HVGL2OT_HAVE_HARFBUZZ
#include <hb.h>
#endif

static double elapsed_ms(const struct timespec *t0, const struct timespec *t1) {
  return (double)(t1->tv_sec - t0->tv_sec) * 1000.0 +
         (double)(t1->tv_nsec - t0->tv_nsec) / 1e6;
}

static void print_usage(const char *argv0) {
  fprintf(stderr,
          "Usage:\n"
          "  %s --info -i <input.ttc|ttf>\n"
          "  %s --dump-glyph <gid> [--coords c0,c1,...] -i <input.ttc|ttf>\n"
          "  %s --format <glyf|varc> -i <input.ttc|ttf> -o <output.ttc|ttf>\n"
          "     [--gvar-tol 1.0] [--varc-tol 1.0] [--glyph-limit N]\n"
          "     [--verify] [--verify-tol 6.0] [--verify-samples 256]\n",
          argv0, argv0, argv0);
}

static bool parse_u32_arg(const char *s, uint32_t *out) {
  if (!s || !*s || s[0] == '-') return false;
  errno = 0;
  char *end = NULL;
  unsigned long v = strtoul(s, &end, 10);
  if (errno != 0 || end == s || *end != '\0' || v > UINT32_MAX) return false;
  *out = (uint32_t)v;
  return true;
}

static bool parse_pos_double_arg(const char *s, double *out) {
  if (!s || !*s) return false;
  errno = 0;
  char *end = NULL;
  double v = strtod(s, &end);
  if (errno != 0 || end == s || *end != '\0' || !isfinite(v) || !(v > 0.0)) return false;
  *out = v;
  return true;
}

static bool parse_coords_csv(const char *s, double **out_vals, size_t *out_n) {
  if (!s || !*s) return false;
  size_t cap = 8, cnt = 0;
  double *arr = (double *)calloc(cap, sizeof(double));
  if (!arr) return false;
  const char *p = s;
  while (1) {
    errno = 0;
    char *end = NULL;
    double v = strtod(p, &end);
    if (errno != 0 || end == p || !isfinite(v)) {
      free(arr);
      return false;
    }
    if (cnt == cap) {
      size_t ncap = cap * 2u;
      double *narr = (double *)realloc(arr, ncap * sizeof(double));
      if (!narr) {
        free(arr);
        return false;
      }
      arr = narr;
      cap = ncap;
    }
    arr[cnt++] = v;
    p = end;
    if (*p == '\0') break;
    if (*p != ',') {
      free(arr);
      return false;
    }
    p++;
    if (*p == '\0') {
      free(arr);
      return false;
    }
  }
  *out_vals = arr;
  *out_n = cnt;
  return true;
}

#if defined(HVGL2OT_HAVE_FREETYPE) || defined(HVGL2OT_HAVE_HARFBUZZ)
static void hvgl_outline_bbox(const hvgl_outline_t *ol, long *xmin, long *ymin,
                              long *xmax, long *ymax) {
  double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
  for (size_t i = 0; i < ol->num_pts; i++) {
    double xs[2] = {ol->pts[i].on_x, ol->pts[i].ctrl_x};
    double ys[2] = {ol->pts[i].on_y, ol->pts[i].ctrl_y};
    for (int k = 0; k < 2; k++) {
      if (xs[k] < x0) x0 = xs[k];
      if (xs[k] > x1) x1 = xs[k];
      if (ys[k] < y0) y0 = ys[k];
      if (ys[k] > y1) y1 = ys[k];
    }
  }
  *xmin = llround(x0);
  *ymin = llround(y0);
  *xmax = llround(x1);
  *ymax = llround(y1);
}
#endif

#ifdef HVGL2OT_HAVE_HARFBUZZ
typedef struct {
  double xmin, ymin, xmax, ymax;
  bool any;
} hb_bbox_t;

static void hb_bbox_add(hb_bbox_t *b, float x, float y) {
  if (!b->any) {
    b->xmin = b->xmax = x;
    b->ymin = b->ymax = y;
    b->any = true;
  } else {
    if (x < b->xmin) b->xmin = x;
    if (x > b->xmax) b->xmax = x;
    if (y < b->ymin) b->ymin = y;
    if (y > b->ymax) b->ymax = y;
  }
}

static void on_hb_move(hb_draw_funcs_t *df, void *dd, hb_draw_state_t *st,
                       float x, float y, void *ud) {
  (void)df; (void)st; (void)ud;
  hb_bbox_add((hb_bbox_t *)dd, x, y);
}

static void on_hb_line(hb_draw_funcs_t *df, void *dd, hb_draw_state_t *st,
                       float x, float y, void *ud) {
  (void)df; (void)st; (void)ud;
  hb_bbox_add((hb_bbox_t *)dd, x, y);
}

static void on_hb_quad(hb_draw_funcs_t *df, void *dd, hb_draw_state_t *st,
                       float cx, float cy, float x, float y, void *ud) {
  (void)df; (void)st; (void)ud;
  hb_bbox_add((hb_bbox_t *)dd, cx, cy);
  hb_bbox_add((hb_bbox_t *)dd, x, y);
}

static void on_hb_cubic(hb_draw_funcs_t *df, void *dd, hb_draw_state_t *st,
                        float c1x, float c1y, float c2x, float c2y,
                        float x, float y, void *ud) {
  (void)df; (void)st; (void)ud;
  hb_bbox_add((hb_bbox_t *)dd, c1x, c1y);
  hb_bbox_add((hb_bbox_t *)dd, c2x, c2y);
  hb_bbox_add((hb_bbox_t *)dd, x, y);
}
#endif

static bool verify_output_font(const sfnt_font_t *orig_font, hvgl_font_t *hf,
                               const char *out_path, bool is_varc,
                               uint32_t compiled_limit, double verify_tol,
                               uint32_t verify_samples) {
#ifndef HVGL2OT_HAVE_FREETYPE
  (void)orig_font; (void)hf; (void)out_path; (void)is_varc;
  (void)compiled_limit; (void)verify_tol; (void)verify_samples;
  fprintf(stderr, "Error: --verify requires FreeType support at build time\n");
  return false;
#else
  bool ok = false;
  sfnt_fvar_axis_t *fvar_axes = NULL;
  size_t n_fvar_axes = 0;
  if (!sfnt_parse_fvar(orig_font, &fvar_axes, &n_fvar_axes)) {
    fprintf(stderr, "Error: verify failed parsing original 'fvar'\n");
    return false;
  }
  free(fvar_axes);

  uint32_t glyph_lim = hf->glyph_count;
  if (compiled_limit > 0 && compiled_limit < glyph_lim) glyph_lim = compiled_limit;
  if (glyph_lim == 0) return true;

  uint32_t stride = 1;
  if (verify_samples > 0 && glyph_lim > verify_samples) {
    stride = glyph_lim / verify_samples;
    if (stride == 0) stride = 1;
  }

  /* Build representative coordinate samples: default, +-1 per axis, +0.5 on axis 1 */
  size_t max_cs = 1u + n_fvar_axes * 2u + (n_fvar_axes >= 2 ? 1u : 0u);
  double *coord_buf = (double *)calloc(max_cs * (n_fvar_axes ? n_fvar_axes : 1u), sizeof(double));
  if (!coord_buf) return false;
  size_t n_cs = 1; /* row 0 is all zeros (default) */
  for (size_t a = 0; a < n_fvar_axes; a++) {
    coord_buf[n_cs * n_fvar_axes + a] = 1.0;
    n_cs++;
    coord_buf[n_cs * n_fvar_axes + a] = -1.0;
    n_cs++;
  }
  if (n_fvar_axes >= 2) {
    coord_buf[n_cs * n_fvar_axes + 1] = 0.5;
    n_cs++;
  }

  FT_Library ft_lib = NULL;
  FT_Face ft_face = NULL;
  FT_Fixed *ft_blend = NULL;
#ifdef HVGL2OT_HAVE_HARFBUZZ
  hb_blob_t *hb_blob = NULL;
  hb_face_t *hb_face = NULL;
  hb_font_t *hb_font = NULL;
  hb_draw_funcs_t *hb_df = NULL;
  int *hb_coords = NULL;
#endif
  if (FT_Init_FreeType(&ft_lib) != 0 || FT_New_Face(ft_lib, out_path, 0, &ft_face) != 0) {
    fprintf(stderr, "Error: verify failed opening %s with FreeType\n", out_path);
    goto vdone;
  }
  if (n_fvar_axes > 0) {
    ft_blend = (FT_Fixed *)calloc(n_fvar_axes, sizeof(FT_Fixed));
    if (!ft_blend) goto vdone;
  }

#ifdef HVGL2OT_HAVE_HARFBUZZ
  if (is_varc) {
    hb_blob = hb_blob_create_from_file(out_path);
    hb_face = hb_blob ? hb_face_create(hb_blob, 0) : NULL;
    hb_font = hb_face ? hb_font_create(hb_face) : NULL;
    if (!hb_font) {
      fprintf(stderr, "Error: verify failed opening %s with HarfBuzz\n", out_path);
      goto vdone;
    }
    unsigned int upem = hb_face_get_upem(hb_face);
    hb_font_set_scale(hb_font, (int)upem, (int)upem);
    hb_df = hb_draw_funcs_create();
    hb_draw_funcs_set_move_to_func(hb_df, on_hb_move, NULL, NULL);
    hb_draw_funcs_set_line_to_func(hb_df, on_hb_line, NULL, NULL);
    hb_draw_funcs_set_quadratic_to_func(hb_df, on_hb_quad, NULL, NULL);
    hb_draw_funcs_set_cubic_to_func(hb_df, on_hb_cubic, NULL, NULL);
    hb_draw_funcs_make_immutable(hb_df);
    if (n_fvar_axes > 0) {
      hb_coords = (int *)calloc(n_fvar_axes, sizeof(int));
      if (!hb_coords) goto vdone;
    }
  }
#else
  if (is_varc) {
    fprintf(stderr, "Note: built without HarfBuzz; verifying VARC with FreeType only\n");
  }
#endif

  hvgl_eval_ws_t ws;
  hvgl_outline_t ol;
  hvgl_ws_init(&ws);
  hvgl_outline_init(&ol);

  size_t checked = 0;
  size_t ft_fails = 0;
  size_t hb_fails = 0;
  long worst_ft = 0;
  long worst_hb = 0;
  long worst_lsb = 0;
  bool any_lsb = false;

  for (size_t ci = 0; ci < n_cs; ci++) {
    const double *cv = (n_fvar_axes > 0) ? (coord_buf + ci * n_fvar_axes) : NULL;
    if (n_fvar_axes > 0) {
      for (size_t a = 0; a < n_fvar_axes; a++) {
        ft_blend[a] = (FT_Fixed)llround(cv[a] * 65536.0);
      }
      if (FT_Set_Var_Blend_Coordinates(ft_face, (FT_UInt)n_fvar_axes, ft_blend) != 0) {
        fprintf(stderr, "Error: FT_Set_Var_Blend_Coordinates failed\n");
        goto vclean_ws;
      }
#ifdef HVGL2OT_HAVE_HARFBUZZ
      if (is_varc) {
        for (size_t a = 0; a < n_fvar_axes; a++) {
          hb_coords[a] = (int)llround(cv[a] * 16384.0);
        }
        hb_font_set_var_coords_normalized(hb_font, hb_coords, (unsigned int)n_fvar_axes);
      }
#endif
    }

    for (uint32_t g = 0; g < glyph_lim; g += stride) {
      uint32_t pidx = hvgl_glyph_to_part(hf, g);
      if (pidx == UINT32_MAX) continue;
      if (!hvgl_eval_part(hf, pidx, cv, n_fvar_axes, &ws, &ol)) {
        fprintf(stderr, "Error: verify hvgl_eval_part failed for gid %u\n", g);
        goto vclean_ws;
      }
      if (ol.num_contours == 0 || ol.num_pts == 0) continue;
      long hx0, hy0, hx1, hy1;
      hvgl_outline_bbox(&ol, &hx0, &hy0, &hx1, &hy1);

      if (ci == 0) {
        uint16_t adv = 0;
        int16_t lsb = 0;
        if (sfnt_read_hmtx_metrics(orig_font, g, &adv, &lsb)) {
          long dl = labs(hx0 - (long)lsb);
          if (!any_lsb || dl > worst_lsb) {
            worst_lsb = dl;
            any_lsb = true;
          }
        }
      }

      checked++;
      if (FT_Load_Glyph(ft_face, g, FT_LOAD_NO_SCALE) != 0 ||
          ft_face->glyph->format != FT_GLYPH_FORMAT_OUTLINE ||
          ft_face->glyph->outline.n_points == 0) {
        if (ft_fails < 8) {
          fprintf(stderr, "Verify FreeType load failed: gid=%u ci=%zu\n", g, ci);
        }
        ft_fails++;
      } else {
        FT_BBox bb;
        FT_Outline_Get_CBox(&ft_face->glyph->outline, &bb);
        long d = labs(bb.xMin - hx0);
        if (labs(bb.yMin - hy0) > d) d = labs(bb.yMin - hy0);
        if (labs(bb.xMax - hx1) > d) d = labs(bb.xMax - hx1);
        if (labs(bb.yMax - hy1) > d) d = labs(bb.yMax - hy1);
        if (d > worst_ft) worst_ft = d;
        if ((double)d > verify_tol) {
          if (ft_fails < 8) {
            fprintf(stderr,
                    "Verify FreeType mismatch gid=%u ci=%zu diff=%ld ft=(%ld,%ld,%ld,%ld) hvgl=(%ld,%ld,%ld,%ld)\n",
                    g, ci, d, bb.xMin, bb.yMin, bb.xMax, bb.yMax, hx0, hy0, hx1, hy1);
          }
          ft_fails++;
        }
      }

#ifdef HVGL2OT_HAVE_HARFBUZZ
      if (is_varc) {
        hb_bbox_t hb_bb = {0};
        hb_font_draw_glyph(hb_font, g, hb_df, &hb_bb);
        if (!hb_bb.any) {
          if (hb_fails < 8) {
            fprintf(stderr, "Verify HarfBuzz empty outline: gid=%u ci=%zu\n", g, ci);
          }
          hb_fails++;
        } else {
          long d = labs(llround(hb_bb.xmin) - hx0);
          if (labs(llround(hb_bb.ymin) - hy0) > d) d = labs(llround(hb_bb.ymin) - hy0);
          if (labs(llround(hb_bb.xmax) - hx1) > d) d = labs(llround(hb_bb.xmax) - hx1);
          if (labs(llround(hb_bb.ymax) - hy1) > d) d = labs(llround(hb_bb.ymax) - hy1);
          if (d > worst_hb) worst_hb = d;
          if ((double)d > verify_tol) {
            if (hb_fails < 8) {
              fprintf(stderr,
                      "Verify HarfBuzz mismatch gid=%u ci=%zu diff=%ld hb=(%.0f,%.0f,%.0f,%.0f) hvgl=(%ld,%ld,%ld,%ld)\n",
                      g, ci, d, hb_bb.xmin, hb_bb.ymin, hb_bb.xmax, hb_bb.ymax,
                      hx0, hy0, hx1, hy1);
            }
            hb_fails++;
          }
        }
      }
#endif
    }
  }

  printf("Verify: checked=%zu (coords=%zu, tol=%.2f) worst_ft_diff=%ld ft_fails=%zu",
         checked, n_cs, verify_tol, worst_ft, ft_fails);
  if (is_varc) {
    printf(" worst_hb_diff=%ld hb_fails=%zu", worst_hb, hb_fails);
  }
  if (any_lsb) {
    printf(" worst_lsb_diff=%ld", worst_lsb);
  }
  printf("\n");
  ok = (ft_fails == 0 && hb_fails == 0);

vclean_ws:
  hvgl_ws_free(&ws);
  hvgl_outline_free(&ol);
vdone:
#ifdef HVGL2OT_HAVE_HARFBUZZ
  free(hb_coords);
  if (hb_df) hb_draw_funcs_destroy(hb_df);
  if (hb_font) hb_font_destroy(hb_font);
  if (hb_face) hb_face_destroy(hb_face);
  if (hb_blob) hb_blob_destroy(hb_blob);
#endif
  free(ft_blend);
  if (ft_face) FT_Done_Face(ft_face);
  if (ft_lib) FT_Done_FreeType(ft_lib);
  free(coord_buf);
  return ok;
#endif
}

int main(int argc, char **argv) {
  bool do_info = false;
  bool has_dump_gid = false;
  bool do_verify = false;
  uint32_t dump_gid = 0;
  const char *coords_str = NULL;
  const char *format = NULL;
  const char *in_path = NULL;
  const char *out_path = NULL;
  double gvar_tol = 1.0;
  double varc_tol = 1.0;
  double verify_tol = 6.0;
  uint32_t glyph_limit = 0;
  uint32_t verify_samples = 256;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--info") == 0) {
      do_info = true;
    } else if (strcmp(argv[i], "--dump-glyph") == 0 && i + 1 < argc) {
      if (!parse_u32_arg(argv[++i], &dump_gid)) {
        fprintf(stderr, "Error: invalid --dump-glyph value\n");
        return 1;
      }
      has_dump_gid = true;
    } else if (strcmp(argv[i], "--coords") == 0 && i + 1 < argc) {
      coords_str = argv[++i];
    } else if (strcmp(argv[i], "--format") == 0 && i + 1 < argc) {
      format = argv[++i];
    } else if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
      in_path = argv[++i];
    } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
      out_path = argv[++i];
    } else if (strcmp(argv[i], "--gvar-tol") == 0 && i + 1 < argc) {
      if (!parse_pos_double_arg(argv[++i], &gvar_tol)) {
        fprintf(stderr, "Error: invalid --gvar-tol value\n");
        return 1;
      }
    } else if (strcmp(argv[i], "--varc-tol") == 0 && i + 1 < argc) {
      if (!parse_pos_double_arg(argv[++i], &varc_tol)) {
        fprintf(stderr, "Error: invalid --varc-tol value\n");
        return 1;
      }
    } else if (strcmp(argv[i], "--glyph-limit") == 0 && i + 1 < argc) {
      if (!parse_u32_arg(argv[++i], &glyph_limit)) {
        fprintf(stderr, "Error: invalid --glyph-limit value\n");
        return 1;
      }
    } else if (strcmp(argv[i], "--verify") == 0) {
      do_verify = true;
    } else if (strcmp(argv[i], "--verify-tol") == 0 && i + 1 < argc) {
      if (!parse_pos_double_arg(argv[++i], &verify_tol)) {
        fprintf(stderr, "Error: invalid --verify-tol value\n");
        return 1;
      }
    } else if (strcmp(argv[i], "--verify-samples") == 0 && i + 1 < argc) {
      if (!parse_u32_arg(argv[++i], &verify_samples)) {
        fprintf(stderr, "Error: invalid --verify-samples value\n");
        return 1;
      }
    } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
      print_usage(argv[0]);
      return 0;
    } else {
      print_usage(argv[0]);
      return 1;
    }
  }

  if (!in_path || (!do_info && !has_dump_gid && !format)) {
    print_usage(argv[0]);
    return 1;
  }

  bool is_glyf = false;
  bool is_varc = false;
  if (format) {
    if (strcmp(format, "glyf") == 0) {
      is_glyf = true;
    } else if (strcmp(format, "varc") == 0) {
      is_varc = true;
    } else {
      fprintf(stderr, "Error: unknown --format '%s' (expected glyf or varc)\n", format);
      return 1;
    }
    if (!out_path) {
      fprintf(stderr, "Error: -o <output> is required with --format\n");
      return 1;
    }
  }

  int rc = 1;
  bool col_init = false;
  bool hf_init = false;
  sfnt_collection_t col;
  hvgl_font_t hf;
  memset(&col, 0, sizeof(col));
  memset(&hf, 0, sizeof(hf));

  if (!sfnt_load_file(in_path, &col)) {
    fprintf(stderr, "Error: failed to load SFNT/TTC: %s\n", in_path);
    goto done;
  }
  col_init = true;

  const sfnt_table_ref_t *hvgl_tbl = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
  const sfnt_table_ref_t *hvpm_tbl = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'p', 'm'));
  if (!hvgl_tbl) {
    fprintf(stderr, "Error: input has no 'hvgl' table\n");
    goto done;
  }

  if (!hvgl_open(hvgl_tbl->data, hvgl_tbl->length,
                 hvpm_tbl ? hvpm_tbl->data : NULL, hvpm_tbl ? hvpm_tbl->length : 0,
                 &hf)) {
    fprintf(stderr, "Error: invalid 'hvgl'/'hvpm' table\n");
    goto done;
  }
  hf_init = true;

  if (do_info) {
    hvgl_stats_t st;
    if (!hvgl_validate_all(&hf, &st)) {
      fprintf(stderr, "Error: hvgl validation failed\n");
      goto done;
    }
    sfnt_fvar_axis_t *axes = NULL;
    size_t n_axes = 0;
    if (!sfnt_parse_fvar(&col.fonts[0], &axes, &n_axes)) {
      fprintf(stderr, "Error: invalid 'fvar' table\n");
      goto done;
    }
    printf("File: %s (%.2f MB, %zu subfont(s))\n", in_path,
           (double)col.raw_size / (1024.0 * 1024.0), col.num_fonts);
    printf("hvgl: v%u.%u partCount=%u glyphCount=%u hvpm=%s\n",
           hf.major, hf.minor, hf.part_count, hf.glyph_count,
           hvpm_tbl ? "yes" : "no");
    printf("Stats: shapes=%u composites=%u empty=%u maxDepth=%u\n",
           st.shape_count, st.composite_count, st.empty_count, st.max_depth);
    printf("  maxShapeAxes=%u maxCompAxes=%u maxAllAxes=%u maxAllSubparts=%u\n",
           st.max_shape_axes, st.max_comp_axes, st.max_all_axes, st.max_all_subparts);
    printf("  blendTypes=[%u, %u, %u, %u] defRot=%u extRot=%u treeOverride=%u\n",
           st.blend_type_counts[0], st.blend_type_counts[1],
           st.blend_type_counts[2], st.blend_type_counts[3],
           st.comp_with_def_rot, st.comp_with_ext_rot, st.comp_with_tree_override);
    printf("fvar (%zu axes):", n_axes);
    for (size_t a = 0; a < n_axes; a++) {
      unsigned char c0 = (unsigned char)(axes[a].tag >> 24);
      unsigned char c1 = (unsigned char)(axes[a].tag >> 16);
      unsigned char c2 = (unsigned char)(axes[a].tag >> 8);
      unsigned char c3 = (unsigned char)axes[a].tag;
      printf(" %c%c%c%c[%.0f..%.0f..%.0f]",
             isprint(c0) ? c0 : '?', isprint(c1) ? c1 : '?',
             isprint(c2) ? c2 : '?', isprint(c3) ? c3 : '?',
             axes[a].min_val, axes[a].def_val, axes[a].max_val);
    }
    printf("\n");
    free(axes);
  }

  if (has_dump_gid) {
    if (dump_gid >= hf.glyph_count) {
      fprintf(stderr, "Error: gid %u >= glyphCount %u\n", dump_gid, hf.glyph_count);
      goto done;
    }
    uint32_t pidx = hvgl_glyph_to_part(&hf, dump_gid);
    if (pidx == UINT32_MAX) {
      printf("Glyph %u: unmapped (empty)\n", dump_gid);
    } else {
      double *coords = NULL;
      size_t n_coords = 0;
      if (coords_str && !parse_coords_csv(coords_str, &coords, &n_coords)) {
        fprintf(stderr, "Error: bad --coords '%s'\n", coords_str);
        goto done;
      }
      hvgl_eval_ws_t ws;
      hvgl_outline_t ol;
      hvgl_ws_init(&ws);
      hvgl_outline_init(&ol);
      bool ok_eval = hvgl_eval_part(&hf, pidx, coords, n_coords, &ws, &ol);
      if (ok_eval) {
        printf("Glyph %u (part %u): %zu contours, %zu segments\n",
               dump_gid, pidx, ol.num_contours, ol.num_pts);
        for (size_t c = 0; c < ol.num_contours; c++) {
          size_t start = (c == 0) ? 0 : (size_t)ol.contour_ends[c - 1] + 1u;
          size_t end = ol.contour_ends[c];
          printf("  contour %zu (%zu pts):\n", c, end - start + 1u);
          for (size_t i = start; i <= end; i++) {
            printf("    on=(%.2f, %.2f) ctrl=(%.2f, %.2f)\n",
                   ol.pts[i].on_x, ol.pts[i].on_y, ol.pts[i].ctrl_x, ol.pts[i].ctrl_y);
          }
        }
      } else {
        fprintf(stderr, "Error: failed evaluating gid %u\n", dump_gid);
      }
      free(coords);
      hvgl_ws_free(&ws);
      hvgl_outline_free(&ol);
      if (!ok_eval) goto done;
    }
  }

  if (format) {
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    if (is_glyf) {
      glyf_compile_opts_t opts = {.gvar_tol = gvar_tol, .glyph_limit = glyph_limit};
      glyf_compile_stats_t st;
      memset(&st, 0, sizeof(st));
      if (!compile_hvgl_to_glyf(&col, &hf, &opts, &st)) {
        fprintf(stderr, "Error: --format glyf compilation failed: %s\n",
                st.error_msg[0] ? st.error_msg : "unknown error");
        goto done;
      }
      if (!sfnt_write_collection(&col, out_path)) {
        fprintf(stderr, "Error: failed writing output file: %s\n", out_path);
        goto done;
      }
      clock_gettime(CLOCK_MONOTONIC, &t1);
      printf("Compiled --format glyf -> %s in %.1f ms\n", out_path, elapsed_ms(&t0, &t1));
      printf("  glyphs=%u (non-empty=%u), total_gvar_tuples=%llu\n",
             st.compiled_glyphs, st.non_empty_glyphs,
             (unsigned long long)st.total_gvar_tuples);
      printf("  tables: glyf=%.2f MB, loca=%.2f MB, gvar=%.2f MB\n",
             (double)st.glyf_size / (1024.0 * 1024.0),
             (double)st.loca_size / (1024.0 * 1024.0),
             (double)st.gvar_size / (1024.0 * 1024.0));
      if (st.truncated_glyphs > 0) {
        fprintf(stderr,
                "Warning: glyf gvar tuple limit hit on %u glyph(s) (%llu tuple(s) dropped)\n",
                st.truncated_glyphs, (unsigned long long)st.dropped_tuples);
      }
      if (do_verify) {
        if (!verify_output_font(&col.fonts[0], &hf, out_path, false,
                                glyph_limit, verify_tol, verify_samples)) {
          goto done;
        }
      }
    } else if (is_varc) {
      /* Preserve original fvar/hmtx reference before compilation patches them */
      sfnt_collection_t orig_col;
      memset(&orig_col, 0, sizeof(orig_col));
      bool need_orig = do_verify;
      if (need_orig && !sfnt_load_file(in_path, &orig_col)) {
        fprintf(stderr, "Error: failed reopening %s for verification\n", in_path);
        goto done;
      }

      varc_compile_opts_t opts = {.varc_tol = varc_tol, .glyph_limit = glyph_limit};
      varc_compile_stats_t st;
      memset(&st, 0, sizeof(st));
      if (!compile_hvgl_to_varc(&col, &hf, &opts, &st)) {
        fprintf(stderr, "Error: --format varc compilation failed: %s\n",
                st.error_msg[0] ? st.error_msg : "unknown error");
        if (need_orig) sfnt_free(&orig_col);
        goto done;
      }
      if (!sfnt_write_collection(&col, out_path)) {
        fprintf(stderr, "Error: failed writing output file: %s\n", out_path);
        if (need_orig) sfnt_free(&orig_col);
        goto done;
      }
      clock_gettime(CLOCK_MONOTONIC, &t1);
      printf("Compiled --format varc -> %s in %.1f ms\n", out_path, elapsed_ms(&t0, &t1));
      printf("  totalGlyphs=%u (shapes=%u, composites=%u), gvarAxes=%u\n",
             st.total_glyphs, st.shape_glyphs, st.composite_glyphs, st.gvar_axis_count);
      printf("  varComponents=%u, axisLists=%u, regions=%u, varDataSubtables=%u\n",
             st.total_var_components, st.unique_axis_lists,
             st.unique_regions, st.var_data_tables);
      printf("  tables: glyf=%.2f KB, loca=%.2f KB, gvar=%.2f MB, VARC=%.2f MB\n",
             (double)st.glyf_size / 1024.0, (double)st.loca_size / 1024.0,
             (double)st.gvar_size / (1024.0 * 1024.0),
             (double)st.varc_size / (1024.0 * 1024.0));
      if (st.truncated_shape_gvar_glyphs > 0) {
        fprintf(stderr,
                "Warning: VARC shape gvar budget/limit hit on %u shape(s) (%llu tuple(s) dropped)\n",
                st.truncated_shape_gvar_glyphs,
                (unsigned long long)st.dropped_shape_gvar_tuples);
      }
      bool vok = true;
      if (do_verify) {
        vok = verify_output_font(&orig_col.fonts[0], &hf, out_path, true,
                                 glyph_limit, verify_tol, verify_samples);
      }
      if (need_orig) sfnt_free(&orig_col);
      if (!vok) goto done;
    }
  }

  rc = 0;

done:
  if (hf_init) hvgl_close(&hf);
  if (col_init) sfnt_free(&col);
  return rc;
}
