/* SPDX-License-Identifier: MIT */
#ifndef HVGL2OT_BACKEND_VARC_H
#define HVGL2OT_BACKEND_VARC_H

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
  double varc_tol;      /* Default: 1.0 font units */
  uint32_t glyph_limit; /* 0 = all glyphs */
} varc_compile_opts_t;

typedef struct {
  uint16_t total_glyphs;
  uint16_t shape_glyphs;
  uint16_t composite_glyphs;
  uint16_t gvar_axis_count;
  uint32_t total_var_components;
  uint32_t unique_axis_lists;
  uint32_t unique_regions;
  uint32_t var_data_tables;
  uint32_t truncated_shape_gvar_glyphs;
  uint64_t dropped_shape_gvar_tuples;
  size_t glyf_size;
  size_t loca_size;
  size_t gvar_size;
  size_t varc_size;
  char error_msg[256];
} varc_compile_stats_t;

bool compile_hvgl_to_varc(sfnt_collection_t *col, hvgl_font_t *font,
                          const varc_compile_opts_t *opts,
                          varc_compile_stats_t *out_stats);

#ifdef __cplusplus
}
#endif

#endif
