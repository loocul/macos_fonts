/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "backend_glyf.h"
#include "hvgl.h"
#include "sfnt.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_OUTLINE_H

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

static void outline_bbox(const hvgl_outline_t *ol, long *xmin, long *ymin,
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
  char out_path[] = "/tmp/hvgl2ot_test_glyf_XXXXXX";
  int fd = mkstemp(out_path);
  CHECK(fd >= 0);
  close(fd);

  sfnt_collection_t col;
  CHECK(sfnt_load_file(in_path, &col));
  const sfnt_table_ref_t *hvgl_tbl = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
  CHECK(hvgl_tbl != NULL);

  hvgl_font_t hf;
  CHECK(hvgl_open(hvgl_tbl->data, hvgl_tbl->length, NULL, 0, &hf));

  glyf_compile_opts_t opts = {.gvar_tol = 1.0, .glyph_limit = 2200};
  glyf_compile_stats_t st;
  CHECK(compile_hvgl_to_glyf(&col, &hf, &opts, &st));
  CHECK(st.compiled_glyphs == 2200);
  CHECK(st.error_msg[0] == '\0');
  CHECK(sfnt_write_collection(&col, out_path));

  /* Load output TTC via FreeType (subfont 0 and subfont 31) */
  FT_Library lib = NULL;
  CHECK(FT_Init_FreeType(&lib) == 0);
  FT_Face face31 = NULL;
  CHECK(FT_New_Face(lib, out_path, 31, &face31) == 0);
  CHECK(face31->num_faces == 32);
  CHECK(face31->num_glyphs == (FT_Long)hf.glyph_count);
  FT_Done_Face(face31);

  FT_Face face = NULL;
  CHECK(FT_New_Face(lib, out_path, 0, &face) == 0);
  CHECK(FT_HAS_MULTIPLE_MASTERS(face));

  FT_MM_Var *mm = NULL;
  CHECK(FT_Get_MM_Var(face, &mm) == 0);
  CHECK(mm->num_axis == 3);
  FT_Done_MM_Var(lib, mm);

  hvgl_eval_ws_t ws;
  hvgl_outline_t ol;
  hvgl_ws_init(&ws);
  hvgl_outline_init(&ol);

  double coords_list[7][3] = {
      {0.0, 0.0, 0.0},
      {0.0, 1.0, 0.0},
      {0.0, -1.0, 0.0},
      {0.0, 0.5, 0.0},
      {1.0, 0.0, 0.0},
      {0.0, 0.0, 1.0},
      {-1.0, 1.0, 0.0},
  };
  uint32_t sample_gids[] = {6, 7, 11, 12, 104, 169, 183, 1030, 1062, 2017};
  long worst_diff = 0;

  for (int ci = 0; ci < 7; ci++) {
    FT_Fixed blend[3] = {
        (FT_Fixed)llround(coords_list[ci][0] * 65536.0),
        (FT_Fixed)llround(coords_list[ci][1] * 65536.0),
        (FT_Fixed)llround(coords_list[ci][2] * 65536.0),
    };
    CHECK(FT_Set_Var_Blend_Coordinates(face, 3, blend) == 0);

    for (size_t gi = 0; gi < sizeof(sample_gids) / sizeof(sample_gids[0]); gi++) {
      uint32_t g = sample_gids[gi];
      CHECK(FT_Load_Glyph(face, g, FT_LOAD_NO_SCALE) == 0);
      CHECK(face->glyph->format == FT_GLYPH_FORMAT_OUTLINE);
      CHECK(FT_Outline_Check(&face->glyph->outline) == 0);

      FT_BBox ft_bb;
      FT_Outline_Get_CBox(&face->glyph->outline, &ft_bb);

      CHECK(hvgl_eval_part(&hf, g, coords_list[ci], 3, &ws, &ol));
      long hx0, hy0, hx1, hy1;
      outline_bbox(&ol, &hx0, &hy0, &hx1, &hy1);

      if (ci == 0) {
        uint16_t adv = 0;
        int16_t lsb = 0;
        CHECK(sfnt_read_hmtx_metrics(&col.fonts[0], g, &adv, &lsb));
        CHECK(labs(ft_bb.xMin - (long)lsb) <= 1);
      }

      long d0 = labs(ft_bb.xMin - hx0);
      long d1 = labs(ft_bb.yMin - hy0);
      long d2 = labs(ft_bb.xMax - hx1);
      long d3 = labs(ft_bb.yMax - hy1);
      long dm = d0;
      if (d1 > dm) dm = d1;
      if (d2 > dm) dm = d2;
      if (d3 > dm) dm = d3;
      if (dm > worst_diff) worst_diff = dm;
      if (dm > 3) {
        fprintf(stderr, "Mismatch gid=%u ci=%d: ft=(%ld,%ld,%ld,%ld) hvgl=(%ld,%ld,%ld,%ld)\n",
                g, ci, ft_bb.xMin, ft_bb.yMin, ft_bb.xMax, ft_bb.yMax, hx0, hy0, hx1, hy1);
        CHECK(dm <= 3);
      }
    }
  }

  /* Bulk check 150 consecutive glyphs at default & mid-weight */
  FT_Fixed mid_blend[3] = {0, 32768, 0};
  CHECK(FT_Set_Var_Blend_Coordinates(face, 3, mid_blend) == 0);
  for (uint32_t g = 1000; g < 1150; g++) {
    CHECK(FT_Load_Glyph(face, g, FT_LOAD_NO_SCALE) == 0);
    CHECK(FT_Outline_Check(&face->glyph->outline) == 0);
  }

  FT_Done_Face(face);
  FT_Done_FreeType(lib);
  hvgl_ws_free(&ws);
  hvgl_outline_free(&ol);
  hvgl_close(&hf);
  sfnt_free(&col);
  unlink(out_path);
  printf("test_backend_glyf: ALL PASSED (worst bbox diff=%ld <= 3 font units)\n", worst_diff);
  return 0;
}
