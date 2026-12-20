/* SPDX-License-Identifier: MIT */
#ifndef HVGL2OT_HVGL_H
#define HVGL2OT_HVGL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline uint16_t hvgl_le16(const uint8_t *p) {
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t hvgl_le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline float hvgl_f32(const uint8_t *p) {
  uint32_t u = hvgl_le32(p);
  float f;
  memcpy(&f, &u, sizeof(f));
  return f;
}

typedef struct {
  uint32_t start_glyph;
  uint32_t end_glyph;
  uint32_t start_part;
} hvpm_range_t;

typedef struct {
  uint16_t n_ax;
  uint16_t n_cnt;
  uint16_t n_pts;
  const uint8_t *contour_counts_le16;
  const uint8_t *blend_types;
  const uint8_t *base_pts_le64;
  const uint8_t *ext_deltas_le64;
} hvgl_shape_t;

typedef struct {
  uint16_t n_ax;
  uint16_t n_sub;
  uint16_t n_all_sub;
  uint16_t n_all_ax;
  uint16_t max_ext;
  uint16_t n_def_ax;
  uint16_t n_ext_ax;
  uint16_t n_def_tr;
  uint16_t n_def_rot;
  uint16_t n_ext_tr;
  uint16_t n_ext_rot;

  const uint8_t *subparts_le;      /* n_sub * 8B: u32 part_idx, u16 tsub, u16 tax */
  const uint8_t *row_offsets_le16; /* 2*n_ax + 1 entries */
  const uint8_t *def_ax_idx_le16;
  const uint8_t *ext_ax_idx_le16;
  const uint8_t *def_ax_val_le32;
  const uint8_t *ext_ax_val_le32;

  const uint8_t *def_tr_le32;      /* n_def_tr * 8B (2 x f32) */
  const uint8_t *ext_tr_le32;      /* n_ext_tr * 8B (2 x f32) */
  const uint8_t *ext_tr_keys_le16; /* n_ext_tr * 4B (subIdx, extIdx) */
  const uint8_t *def_tr_keys_le16; /* n_def_tr * 2B (subIdx) */

  const uint8_t *def_rot_le32;      /* n_def_rot * 4B (f32) */
  const uint8_t *ext_rot_le32;      /* n_ext_rot * 4B (f32) */
  const uint8_t *ext_rot_keys_le16; /* n_ext_rot * 4B (subIdx, extIdx) */
  const uint8_t *def_rot_keys_le16; /* n_def_rot * 2B (subIdx) */
} hvgl_composite_t;

typedef struct {
  bool is_empty;
  bool is_composite;
  union {
    hvgl_shape_t shape;
    hvgl_composite_t comp;
  } u;
} hvgl_part_t;

typedef struct {
  const uint8_t *data;
  size_t length;
  uint16_t major;
  uint16_t minor;
  uint32_t flags;
  uint32_t part_count;
  uint32_t part_table_offset;
  uint32_t glyph_count;

  const uint8_t *part_table;
  const uint8_t *hvpm_ranges_le;
  uint32_t hvpm_range_count;

  hvgl_part_t *cached_parts;
  uint8_t *cached_valid;
} hvgl_font_t;

typedef struct {
  double on_x;
  double on_y;
  double ctrl_x;
  double ctrl_y;
} hvgl_qpt_t;

typedef struct {
  hvgl_qpt_t *pts;
  size_t num_pts;
  size_t cap_pts;
  uint16_t *contour_ends; /* inclusive point end index per contour */
  size_t num_contours;
  size_t cap_contours;
} hvgl_outline_t;

typedef struct {
  double *axes;
  size_t cap_axes;
  double *mats; /* 6 doubles per subpart */
  size_t cap_mats;
  double *shape_pts; /* 4 doubles per shape point */
  size_t cap_shape_pts;
} hvgl_eval_ws_t;

typedef struct {
  uint32_t shape_count;
  uint32_t composite_count;
  uint32_t empty_count;
  uint32_t max_depth;
  uint16_t max_shape_axes;
  uint16_t max_comp_axes;
  uint16_t max_all_axes;
  uint16_t max_all_subparts;
  uint32_t blend_type_counts[4];
  uint32_t comp_with_def_rot;
  uint32_t comp_with_ext_rot;
  uint32_t comp_with_tree_override;
} hvgl_stats_t;

bool hvgl_open(const uint8_t *hvgl_data, size_t hvgl_len,
               const uint8_t *hvpm_data, size_t hvpm_len, hvgl_font_t *out);
void hvgl_close(hvgl_font_t *font);

/* Returns UINT32_MAX when gid >= font->glyph_count or when hvpm is present
 * and gid does not fall in any mapping range. */
uint32_t hvgl_glyph_to_part(const hvgl_font_t *font, uint32_t gid);

/* Lazily parses and caches part metadata in font->cached_parts/cached_valid.
 * Not thread-safe for concurrent calls on the same hvgl_font_t unless all
 * parts are pre-warmed (e.g., via hvgl_validate_all). */
const hvgl_part_t *hvgl_get_part(hvgl_font_t *font, uint32_t part_idx);
bool hvgl_validate_dag(hvgl_font_t *font);
bool hvgl_validate_all(hvgl_font_t *font, hvgl_stats_t *stats);

void hvgl_outline_init(hvgl_outline_t *ol);
void hvgl_outline_clear(hvgl_outline_t *ol);
void hvgl_outline_free(hvgl_outline_t *ol);

void hvgl_ws_init(hvgl_eval_ws_t *ws);
void hvgl_ws_free(hvgl_eval_ws_t *ws);

bool hvgl_eval_shape_direct(const hvgl_shape_t *sh, const double *local_axes,
                            size_t num_axes, hvgl_eval_ws_t *ws,
                            hvgl_outline_t *out);
bool hvgl_eval_part(hvgl_font_t *font, uint32_t part_idx, const double *coords,
                    size_t num_coords, hvgl_eval_ws_t *ws, hvgl_outline_t *out);

/* Row-vector 2x3 affine matrix helpers (exposed for VARC backend) */
static inline void hvgl_mat_identity(double m[6]) {
  m[0] = 1.0; m[1] = 0.0;
  m[2] = 0.0; m[3] = 1.0;
  m[4] = 0.0; m[5] = 0.0;
}

void hvgl_mat_mul(double out[6], const double a[6], const double b[6]);
void hvgl_mat_rot(double out[6], double theta);
void hvgl_compute_screw_step(double weight, double rot_delta, double dx,
                             double dy, double out[6]);

/* Shared composite axis/transform propagation and tree-override helpers */
void hvgl_apply_composite_step(const hvgl_composite_t *c, size_t mat_off,
                               size_t ax_off, double *axes, double *mats);
bool hvgl_composite_overrides_ranges(const hvgl_composite_t *parent,
                                     uint32_t tsub_offset, uint32_t tax_offset,
                                     uint32_t tsub_lo, uint32_t tsub_hi_excl,
                                     uint32_t tax_lo, uint32_t tax_hi_excl);

#ifdef __cplusplus
}
#endif

#endif
