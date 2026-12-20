/* SPDX-License-Identifier: MIT */
#ifndef HVGL2OT_BACKEND_GLYF_H
#define HVGL2OT_BACKEND_GLYF_H

#include "hvgl.h"
#include "ot_var.h"
#include "sfnt.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  uint16_t max_points;
  uint16_t max_contours;
  int16_t x_min;
  int16_t y_min;
  int16_t x_max;
  int16_t y_max;
  bool has_bbox;
} glyf_bbox_stats_t;

void glyf_bbox_add_pt(glyf_bbox_stats_t *stats, int16_t x, int16_t y);
void glyf_bbox_merge(glyf_bbox_stats_t *dst, const glyf_bbox_stats_t *src);

bool ot_encode_simple_glyf(ot_buf_t *glyf_buf, const hvgl_outline_t *ol,
                           glyf_bbox_stats_t *stats);

typedef struct {
  double gvar_tol;       /* Default: 1.0 font units */
  uint32_t glyph_limit;  /* 0 = all glyphs */
} glyf_compile_opts_t;

typedef struct {
  uint32_t compiled_glyphs;
  uint32_t non_empty_glyphs;
  uint64_t total_gvar_tuples;
  uint32_t truncated_glyphs;
  uint64_t dropped_tuples;
  size_t glyf_size;
  size_t loca_size;
  size_t gvar_size;
  char error_msg[256];
} glyf_compile_stats_t;

bool compile_hvgl_to_glyf(sfnt_collection_t *col, hvgl_font_t *font,
                          const glyf_compile_opts_t *opts,
                          glyf_compile_stats_t *out_stats);

#ifdef __cplusplus
}
#endif

#endif
