/* SPDX-License-Identifier: MIT */
#ifndef HVGL2OT_SFNT_H
#define HVGL2OT_SFNT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SFNT_TAG(a, b, c, d) \
  (((uint32_t)(uint8_t)(a) << 24) | ((uint32_t)(uint8_t)(b) << 16) | \
   ((uint32_t)(uint8_t)(c) << 8) | (uint32_t)(uint8_t)(d))

static inline uint16_t sfnt_be16(const uint8_t *p) {
  return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline int16_t sfnt_be16s(const uint8_t *p) {
  return (int16_t)sfnt_be16(p);
}

static inline uint32_t sfnt_be32(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline int32_t sfnt_be32s(const uint8_t *p) {
  return (int32_t)sfnt_be32(p);
}

static inline void sfnt_put_be16(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)(v >> 8);
  p[1] = (uint8_t)v;
}

static inline void sfnt_put_be32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)(v >> 16);
  p[2] = (uint8_t)(v >> 8);
  p[3] = (uint8_t)v;
}

typedef struct {
  uint32_t tag;
  const uint8_t *data;
  size_t length;
  bool dropped;
} sfnt_table_ref_t;

typedef struct {
  uint32_t sfnt_version;
  sfnt_table_ref_t *tables;
  size_t num_tables;
  size_t cap_tables;
} sfnt_font_t;

typedef struct {
  uint8_t *raw;
  size_t raw_size;
  bool is_ttc;
  uint32_t ttc_major;
  uint32_t ttc_minor;
  sfnt_font_t *fonts;
  size_t num_fonts;

  uint8_t **owned_blobs;
  size_t num_owned_blobs;
  size_t cap_owned_blobs;
} sfnt_collection_t;

typedef struct {
  uint32_t tag;
  double min_val;
  double def_val;
  double max_val;
} sfnt_fvar_axis_t;

bool sfnt_load_file(const char *path, sfnt_collection_t *col);
bool sfnt_load_memory(const uint8_t *data, size_t len, sfnt_collection_t *col);
void sfnt_free(sfnt_collection_t *col);

const sfnt_table_ref_t *sfnt_find_table(const sfnt_font_t *font, uint32_t tag);
/* Takes ownership of data_take_ownership only when returning true; on false,
 * the caller remains responsible for freeing it and col is left unchanged. */
bool sfnt_set_table_shared(sfnt_collection_t *col, uint32_t tag,
                           uint8_t *data_take_ownership, size_t len);
void sfnt_drop_table(sfnt_collection_t *col, uint32_t tag);

bool sfnt_parse_fvar(const sfnt_font_t *font, sfnt_fvar_axis_t **axes_out,
                     size_t *axis_count_out);
uint16_t sfnt_read_maxp_num_glyphs(const sfnt_font_t *font);
bool sfnt_all_fonts_have_glyph_count(const sfnt_collection_t *col, uint16_t num_glyphs);
bool sfnt_validate_ttc_hvgl_consistency(const sfnt_collection_t *col, uint16_t num_glyphs,
                                        size_t *fvar_axis_count_out,
                                        char *err_buf, size_t err_cap);
bool sfnt_extend_var_axes(sfnt_collection_t *col, uint16_t orig_axes, uint16_t new_axes);
bool sfnt_read_hmtx_metrics(const sfnt_font_t *font, uint32_t gid,
                            uint16_t *adv_out, int16_t *lsb_out);

bool sfnt_patch_head_and_maxp(sfnt_collection_t *col, uint16_t num_glyphs,
                              uint16_t max_points, uint16_t max_contours,
                              int16_t xmin, int16_t ymin, int16_t xmax,
                              int16_t ymax, const int16_t *extra_hmtx_lsbs,
                              size_t extra_hmtx_lsbs_count,
                              bool extend_mtx);
bool sfnt_ensure_win_cmap(sfnt_collection_t *col);

bool sfnt_write_collection(const sfnt_collection_t *col, const char *path);

#ifdef __cplusplus
}
#endif

#endif
