/* SPDX-License-Identifier: MIT */
#include "hvgl.h"
#include "sfnt.h"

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
  char path[1024];
  snprintf(path, sizeof(path),
           "%s/System/Library/PrivateFrameworks/FontServices.framework/Versions/A/Resources/Reserved/PingFangUI.ttc",
           root);
  if (access(path, R_OK) != 0) {
    printf("SKIP: reference font not found at %s\n", path);
    return 77;
  }

  sfnt_collection_t col;
  CHECK(sfnt_load_file(path, &col));
  CHECK(col.is_ttc && col.num_fonts == 32);

  const sfnt_table_ref_t *hvgl_tbl = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
  CHECK(hvgl_tbl != NULL);

  hvgl_font_t hf;
  CHECK(hvgl_open(hvgl_tbl->data, hvgl_tbl->length, NULL, 0, &hf));
  CHECK(hf.major == 3 && hf.minor == 1);
  CHECK(hf.part_count == 70047 && hf.glyph_count == 47102);

  hvgl_stats_t st;
  CHECK(hvgl_validate_all(&hf, &st));
  CHECK(st.shape_count == 177);
  CHECK(st.composite_count == 69870);
  CHECK(st.empty_count == 0);
  CHECK(st.max_depth == 11);
  CHECK(st.max_shape_axes == 82);
  CHECK(st.max_comp_axes == 24);
  CHECK(st.blend_type_counts[0] == 1005);
  CHECK(st.blend_type_counts[1] == 987);
  CHECK(st.blend_type_counts[2] == 23);
  CHECK(st.blend_type_counts[3] == 0);
  CHECK(st.comp_with_def_rot == 283);
  CHECK(st.comp_with_ext_rot == 244);
  CHECK(st.comp_with_tree_override == 31953);
  CHECK(hvgl_glyph_to_part(&hf, hf.glyph_count) == UINT32_MAX);

  /* Verify default xMin matches hmtx LSB on representative glyphs */
  hvgl_eval_ws_t ws;
  hvgl_outline_t ol;
  hvgl_ws_init(&ws);
  hvgl_outline_init(&ol);
  double zero[3] = {0.0, 0.0, 0.0};

  uint32_t lsb_gids[] = {6, 7, 11, 12, 169, 183, 2017};
  for (size_t i = 0; i < sizeof(lsb_gids) / sizeof(lsb_gids[0]); i++) {
    uint32_t g = lsb_gids[i];
    uint16_t adv = 0;
    int16_t lsb = 0;
    CHECK(sfnt_read_hmtx_metrics(&col.fonts[0], g, &adv, &lsb));
    CHECK(hvgl_eval_part(&hf, g, zero, 3, &ws, &ol));
    CHECK(ol.num_contours > 0 && ol.num_pts > 0);
    long x0, y0, x1, y1;
    outline_bbox(&ol, &x0, &y0, &x1, &y1);
    CHECK(labs(x0 - (long)lsb) <= 1);
  }

  /* Verify screw-motion rotation & deep tree overrides evaluate cleanly */
  double coords_list[4][3] = {
      {0.0, 1.0, 0.0},
      {0.0, -1.0, 0.0},
      {0.0, 0.5, 0.0},
      {-1.0, 1.0, 0.5},
  };
  uint32_t rot_gids[] = {6, 104, 1030, 1062, 16638, 19332};
  for (int c = 0; c < 4; c++) {
    for (size_t i = 0; i < sizeof(rot_gids) / sizeof(rot_gids[0]); i++) {
      CHECK(hvgl_eval_part(&hf, rot_gids[i], coords_list[c], 3, &ws, &ol));
      CHECK(ol.num_contours > 0);
      for (size_t k = 0; k < ol.num_pts; k++) {
        CHECK(isfinite(ol.pts[k].on_x) && isfinite(ol.pts[k].on_y));
        CHECK(isfinite(ol.pts[k].ctrl_x) && isfinite(ol.pts[k].ctrl_y));
      }
    }
  }

  hvgl_ws_free(&ws);
  hvgl_outline_free(&ol);
  hvgl_close(&hf);
  sfnt_free(&col);
  printf("test_hvgl_parse: ALL PASSED (70047 parts, lsb/rotation/tree-overrides OK)\n");
  return 0;
}
