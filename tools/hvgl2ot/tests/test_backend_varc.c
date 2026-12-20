/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "backend_varc.h"
#include "hvgl.h"
#include "sfnt.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_OUTLINE_H

#include <hb.h>
#include <hb-ot.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(expr)                                                           \
  do {                                                                        \
    if (!(expr)) {                                                            \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);         \
      abort();                                                                \
    }                                                                         \
  } while (0)

typedef struct {
  double xmin, ymin, xmax, ymax;
  size_t segments;
  bool any;
} draw_bbox_t;

static void bbox_add(draw_bbox_t *b, float x, float y) {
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

static void on_move_to(hb_draw_funcs_t *df, void *dd, hb_draw_state_t *st,
                       float x, float y, void *ud) {
  (void)df; (void)st; (void)ud;
  bbox_add((draw_bbox_t *)dd, x, y);
}

static void on_line_to(hb_draw_funcs_t *df, void *dd, hb_draw_state_t *st,
                       float x, float y, void *ud) {
  (void)df; (void)st; (void)ud;
  draw_bbox_t *b = (draw_bbox_t *)dd;
  bbox_add(b, x, y);
  b->segments++;
}

static void on_quad_to(hb_draw_funcs_t *df, void *dd, hb_draw_state_t *st,
                       float cx, float cy, float x, float y, void *ud) {
  (void)df; (void)st; (void)ud;
  draw_bbox_t *b = (draw_bbox_t *)dd;
  bbox_add(b, cx, cy);
  bbox_add(b, x, y);
  b->segments++;
}

static void on_cubic_to(hb_draw_funcs_t *df, void *dd, hb_draw_state_t *st,
                        float c1x, float c1y, float c2x, float c2y,
                        float x, float y, void *ud) {
  (void)df; (void)st; (void)ud;
  draw_bbox_t *b = (draw_bbox_t *)dd;
  bbox_add(b, c1x, c1y);
  bbox_add(b, c2x, c2y);
  bbox_add(b, x, y);
  b->segments++;
}

static void hvgl_bbox(const hvgl_outline_t *ol, long *xmin, long *ymin,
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

int main(void) {
  const char *root = getenv("MACSMOOTH_FONT_ROOT");
  if (!root || !*root) {
    printf("SKIP: MACSMOOTH_FONT_ROOT is not set\n");
    return 77;
  }
  char in_path[1024];
  snprintf(in_path, sizeof(in_path),
           "%s/System/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/PingFangUI.ttc",
           root);
  if (access(in_path, R_OK) != 0) {
    printf("SKIP: reference font not found at %s\n", in_path);
    return 77;
  }
  char out_path[] = "/tmp/hvgl2ot_test_varc_XXXXXX";
  int fd = mkstemp(out_path);
  CHECK(fd >= 0);
  close(fd);

  sfnt_collection_t col;
  CHECK(sfnt_load_file(in_path, &col));
  const sfnt_table_ref_t *hvgl_tbl = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
  CHECK(hvgl_tbl != NULL);

  hvgl_font_t hf;
  CHECK(hvgl_open(hvgl_tbl->data, hvgl_tbl->length, NULL, 0, &hf));

  varc_compile_opts_t opts = {.varc_tol = 1.0, .glyph_limit = 2200};
  varc_compile_stats_t st;
  CHECK(compile_hvgl_to_varc(&col, &hf, &opts, &st));
  CHECK(st.error_msg[0] == '\0');
  CHECK(st.varc_size > 24);
  CHECK(st.shape_glyphs > 0 && st.composite_glyphs > 0);
  CHECK(sfnt_write_collection(&col, out_path));

  /* 1. Verify leaf glyphs + maxp + extended fvar/avar/HVAR + VARC rendering via FreeType 2.15 */
  FT_Library ft_lib = NULL;
  CHECK(FT_Init_FreeType(&ft_lib) == 0);

  /* Verify distinct TTC subfont fvar/named-style preservation */
  const int sub_indices[5] = {0, 5, 20, 24, 31};
  const unsigned int expected_styles[5] = {9, 9, 6, 8, 8};
  for (size_t si = 0; si < 5; si++) {
    FT_Face sf = NULL;
    CHECK(FT_New_Face(ft_lib, out_path, sub_indices[si], &sf) == 0);
    CHECK(sf->num_glyphs == (FT_Long)st.total_glyphs);
    CHECK(FT_HAS_MULTIPLE_MASTERS(sf));
    FT_MM_Var *mm = NULL;
    CHECK(FT_Get_MM_Var(sf, &mm) == 0);
    CHECK(mm->num_axis == (FT_UInt)st.gvar_axis_count);
    CHECK(mm->num_namedstyles == expected_styles[si]);
    for (FT_UInt a = 3; a < mm->num_axis; a++) {
      FT_UInt flags = 0;
      CHECK(FT_Get_Var_Axis_Flags(mm, a, &flags) == 0);
      CHECK((flags & FT_VAR_AXIS_FLAG_HIDDEN) != 0);
    }
    FT_Done_MM_Var(ft_lib, mm);
    FT_Done_Face(sf);
  }

  FT_Face ft_face = NULL;
  CHECK(FT_New_Face(ft_lib, out_path, 0, &ft_face) == 0);
  CHECK(ft_face->num_glyphs == (FT_Long)st.total_glyphs);
  for (uint32_t g = hf.glyph_count; g < st.total_glyphs; g++) {
    CHECK(FT_Load_Glyph(ft_face, g, FT_LOAD_NO_SCALE) == 0);
    if (ft_face->glyph->outline.n_points > 0) {
      CHECK(FT_Outline_Check(&ft_face->glyph->outline) == 0);
    }
  }

  /* 2. Verify VARC table & rendering via HarfBuzz and FreeType 2.15 */
  hb_blob_t *blob = hb_blob_create_from_file(out_path);
  CHECK(blob && hb_blob_get_length(blob) > 0);
  hb_face_t *face = hb_face_create(blob, 0);
  CHECK(hb_face_get_glyph_count(face) == st.total_glyphs);

  hb_blob_t *varc_blob = hb_face_reference_table(face, HB_TAG('V', 'A', 'R', 'C'));
  CHECK(hb_blob_get_length(varc_blob) == st.varc_size);
  hb_blob_destroy(varc_blob);

  hb_font_t *font = hb_font_create(face);
  unsigned int upem = hb_face_get_upem(face);
  hb_font_set_scale(font, (int)upem, (int)upem);

  hb_draw_funcs_t *df = hb_draw_funcs_create();
  hb_draw_funcs_set_move_to_func(df, on_move_to, NULL, NULL);
  hb_draw_funcs_set_line_to_func(df, on_line_to, NULL, NULL);
  hb_draw_funcs_set_quadratic_to_func(df, on_quad_to, NULL, NULL);
  hb_draw_funcs_set_cubic_to_func(df, on_cubic_to, NULL, NULL);
  hb_draw_funcs_make_immutable(df);

  /* Verify HVAR variable horizontal advances via HarfBuzz */
  const int adv_w[3] = {0, 16384, -16384};
  const int exp_g11[3] = {647, 715, 602};
  const int exp_g12[3] = {674, 779, 620};
  for (int wi = 0; wi < 3; wi++) {
    int nc[3] = {0, adv_w[wi], 0};
    hb_font_set_var_coords_normalized(font, nc, 3);
    CHECK(hb_font_get_glyph_h_advance(font, 11) == exp_g11[wi]);
    CHECK(hb_font_get_glyph_h_advance(font, 12) == exp_g12[wi]);
  }

  hvgl_eval_ws_t ws;
  hvgl_outline_t ol;
  hvgl_ws_init(&ws);
  hvgl_outline_init(&ol);

  double coords_list[6][3] = {
      {0.0, 0.0, 0.0},
      {0.0, 1.0, 0.0},
      {0.0, -1.0, 0.0},
      {0.0, 0.5, 0.0},
      {1.0, 0.0, 0.0},
      {0.0, 0.0, 1.0},
  };
  uint32_t sample_gids[] = {6, 7, 11, 12, 104, 169, 183, 1030, 1062, 2017};
  long worst_hb_diff = 0;
  long worst_ft_diff = 0;

  for (int ci = 0; ci < 6; ci++) {
    int norm_coords[3] = {
        (int)llround(coords_list[ci][0] * 16384.0),
        (int)llround(coords_list[ci][1] * 16384.0),
        (int)llround(coords_list[ci][2] * 16384.0),
    };
    hb_font_set_var_coords_normalized(font, norm_coords, 3);

    FT_Fixed ft_blend[3] = {
        (FT_Fixed)llround(coords_list[ci][0] * 65536.0),
        (FT_Fixed)llround(coords_list[ci][1] * 65536.0),
        (FT_Fixed)llround(coords_list[ci][2] * 65536.0),
    };
    CHECK(FT_Set_Var_Blend_Coordinates(ft_face, 3, ft_blend) == 0);

    for (size_t gi = 0; gi < sizeof(sample_gids) / sizeof(sample_gids[0]); gi++) {
      uint32_t g = sample_gids[gi];
      draw_bbox_t db = {0};
      hb_font_draw_glyph(font, g, df, &db);
      CHECK(db.any && db.segments > 0);

      CHECK(hvgl_eval_part(&hf, g, coords_list[ci], 3, &ws, &ol));
      long hx0, hy0, hx1, hy1;
      hvgl_bbox(&ol, &hx0, &hy0, &hx1, &hy1);

      long d0 = labs(llround(db.xmin) - hx0);
      long d1 = labs(llround(db.ymin) - hy0);
      long d2 = labs(llround(db.xmax) - hx1);
      long d3 = labs(llround(db.ymax) - hy1);
      long dm = d0;
      if (d1 > dm) dm = d1;
      if (d2 > dm) dm = d2;
      if (d3 > dm) dm = d3;
      if (dm > worst_hb_diff) worst_hb_diff = dm;
      if (dm > 6) {
        fprintf(stderr, "VARC HB mismatch gid=%u ci=%d: hb=(%.1f,%.1f,%.1f,%.1f) hvgl=(%ld,%ld,%ld,%ld)\n",
                g, ci, db.xmin, db.ymin, db.xmax, db.ymax, hx0, hy0, hx1, hy1);
        CHECK(dm <= 6);
      }

      CHECK(FT_Load_Glyph(ft_face, g, FT_LOAD_NO_SCALE) == 0);
      CHECK(ft_face->glyph->format == FT_GLYPH_FORMAT_OUTLINE);
      CHECK(FT_Outline_Check(&ft_face->glyph->outline) == 0);
      FT_BBox ft_bb;
      FT_Outline_Get_CBox(&ft_face->glyph->outline, &ft_bb);
      long fdiff = labs(ft_bb.xMin - hx0);
      if (labs(ft_bb.yMin - hy0) > fdiff) fdiff = labs(ft_bb.yMin - hy0);
      if (labs(ft_bb.xMax - hx1) > fdiff) fdiff = labs(ft_bb.xMax - hx1);
      if (labs(ft_bb.yMax - hy1) > fdiff) fdiff = labs(ft_bb.yMax - hy1);
      if (fdiff > worst_ft_diff) worst_ft_diff = fdiff;
      if (fdiff > 6) {
        fprintf(stderr, "VARC FT mismatch gid=%u ci=%d: ft=(%ld,%ld,%ld,%ld) hvgl=(%ld,%ld,%ld,%ld)\n",
                g, ci, ft_bb.xMin, ft_bb.yMin, ft_bb.xMax, ft_bb.yMax, hx0, hy0, hx1, hy1);
        CHECK(fdiff <= 6);
      }
    }
  }

  /* Bulk 150-glyph sweep: assert FreeType 2.15 matches HarfBuzz 15.2 (<= 2)
     and stays bounded against hvgl (<= 16 for intermediate midpoint coords) */
  const double sweep_coords[2][3] = {
      {0.0, 0.0, 0.0},
      {0.0, 0.5, 0.0},
  };
  long worst_ft_hb_diff = 0;
  for (int si = 0; si < 2; si++) {
    int norm_coords[3] = {
        (int)llround(sweep_coords[si][0] * 16384.0),
        (int)llround(sweep_coords[si][1] * 16384.0),
        (int)llround(sweep_coords[si][2] * 16384.0),
    };
    hb_font_set_var_coords_normalized(font, norm_coords, 3);
    FT_Fixed ft_blend[3] = {
        (FT_Fixed)llround(sweep_coords[si][0] * 65536.0),
        (FT_Fixed)llround(sweep_coords[si][1] * 65536.0),
        (FT_Fixed)llround(sweep_coords[si][2] * 65536.0),
    };
    CHECK(FT_Set_Var_Blend_Coordinates(ft_face, 3, ft_blend) == 0);
    for (uint32_t g = 1000; g < 1150; g++) {
      CHECK(FT_Load_Glyph(ft_face, g, FT_LOAD_NO_SCALE) == 0);
      CHECK(FT_Outline_Check(&ft_face->glyph->outline) == 0);
      draw_bbox_t db = {0};
      hb_font_draw_glyph(font, g, df, &db);
      CHECK(hvgl_eval_part(&hf, g, sweep_coords[si], 3, &ws, &ol));
      if (ol.num_pts == 0) continue;
      CHECK(db.any);
      FT_BBox ft_bb;
      FT_Outline_Get_CBox(&ft_face->glyph->outline, &ft_bb);
      long hft = labs(ft_bb.xMin - llround(db.xmin));
      if (labs(ft_bb.yMin - llround(db.ymin)) > hft) hft = labs(ft_bb.yMin - llround(db.ymin));
      if (labs(ft_bb.xMax - llround(db.xmax)) > hft) hft = labs(ft_bb.xMax - llround(db.xmax));
      if (labs(ft_bb.yMax - llround(db.ymax)) > hft) hft = labs(ft_bb.yMax - llround(db.ymax));
      if (hft > worst_ft_hb_diff) worst_ft_hb_diff = hft;
      if (hft > 2) {
        fprintf(stderr, "VARC FT vs HB parity mismatch gid=%u si=%d: ft=(%ld,%ld,%ld,%ld) hb=(%.0f,%.0f,%.0f,%.0f)\n",
                g, si, ft_bb.xMin, ft_bb.yMin, ft_bb.xMax, ft_bb.yMax,
                db.xmin, db.ymin, db.xmax, db.ymax);
        CHECK(hft <= 2);
      }
      long hx0, hy0, hx1, hy1;
      hvgl_bbox(&ol, &hx0, &hy0, &hx1, &hy1);
      long fdiff = labs(ft_bb.xMin - hx0);
      if (labs(ft_bb.yMin - hy0) > fdiff) fdiff = labs(ft_bb.yMin - hy0);
      if (labs(ft_bb.xMax - hx1) > fdiff) fdiff = labs(ft_bb.xMax - hx1);
      if (labs(ft_bb.yMax - hy1) > fdiff) fdiff = labs(ft_bb.yMax - hy1);
      if (fdiff > 16) {
        fprintf(stderr, "VARC FT sweep mismatch gid=%u si=%d: ft=(%ld,%ld,%ld,%ld) hvgl=(%ld,%ld,%ld,%ld)\n",
                g, si, ft_bb.xMin, ft_bb.yMin, ft_bb.xMax, ft_bb.yMax, hx0, hy0, hx1, hy1);
        CHECK(fdiff <= 16);
      }
    }
  }

  FT_Done_Face(ft_face);
  FT_Done_FreeType(ft_lib);
  hb_draw_funcs_destroy(df);
  hb_font_destroy(font);
  hb_face_destroy(face);
  hb_blob_destroy(blob);
  hvgl_ws_free(&ws);
  hvgl_outline_free(&ol);
  hvgl_close(&hf);
  sfnt_free(&col);
  unlink(out_path);
  printf("test_backend_varc: ALL PASSED (worst HB diff=%ld, worst FT diff=%ld, worst FT-vs-HB diff=%ld font units)\n",
         worst_hb_diff, worst_ft_diff, worst_ft_hb_diff);
  return 0;
}
