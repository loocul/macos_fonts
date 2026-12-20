/* SPDX-License-Identifier: MIT */
#ifndef HVGL2OT_OT_VAR_H
#define HVGL2OT_OT_VAR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  uint8_t *data;
  size_t len;
  size_t cap;
  bool error;
} ot_buf_t;

void ot_buf_init(ot_buf_t *b);
void ot_buf_clear(ot_buf_t *b);
void ot_buf_free(ot_buf_t *b);
uint8_t *ot_buf_detach(ot_buf_t *b, size_t *len_out);

bool ot_buf_reserve(ot_buf_t *b, size_t extra);
void ot_buf_u8(ot_buf_t *b, uint8_t v);
void ot_buf_u16(ot_buf_t *b, uint16_t v);
void ot_buf_i16(ot_buf_t *b, int16_t v);
void ot_buf_u24(ot_buf_t *b, uint32_t v);
void ot_buf_u32(ot_buf_t *b, uint32_t v);
void ot_buf_i32(ot_buf_t *b, int32_t v);
void ot_buf_bytes(ot_buf_t *b, const void *src, size_t len);
void ot_buf_align4(ot_buf_t *b);

void ot_buf_patch_u16(ot_buf_t *b, size_t pos, uint16_t v);
void ot_buf_patch_u32(ot_buf_t *b, size_t pos, uint32_t v);

int16_t ot_round_i16(double v);
int32_t ot_round_i32(double v);

int16_t ot_f2dot14(double v);
int16_t ot_f4dot12(double v);
int16_t ot_f6dot10(double v);

void ot_write_uint32var(ot_buf_t *b, uint32_t v);
void ot_write_packed_points(ot_buf_t *b, const uint16_t *indices, size_t count,
                            size_t total_points);
void ot_write_packed_deltas(ot_buf_t *b, const int32_t *vals, size_t count,
                            bool allow_32bit);
void ot_write_cff2_index(ot_buf_t *b, const uint8_t *const *items,
                         const size_t *lens, size_t count);
void ot_write_coverage(ot_buf_t *b, const uint16_t *sorted_gids, size_t count);

#ifdef __cplusplus
}
#endif

#endif
