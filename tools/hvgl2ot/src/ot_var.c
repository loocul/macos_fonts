/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "ot_var.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void ot_buf_init(ot_buf_t *b) {
  memset(b, 0, sizeof(*b));
}

void ot_buf_clear(ot_buf_t *b) {
  b->len = 0;
  b->error = false;
}

void ot_buf_free(ot_buf_t *b) {
  free(b->data);
  memset(b, 0, sizeof(*b));
}

uint8_t *ot_buf_detach(ot_buf_t *b, size_t *len_out) {
  if (b->error) {
    free(b->data);
    memset(b, 0, sizeof(*b));
    if (len_out) *len_out = 0;
    return NULL;
  }
  uint8_t *p = b->data;
  if (len_out) *len_out = b->len;
  if (!p) {
    p = (uint8_t *)calloc(1, 1);
    if (!p) {
      if (len_out) *len_out = 0;
      memset(b, 0, sizeof(*b));
      return NULL;
    }
  }
  memset(b, 0, sizeof(*b));
  return p;
}

bool ot_buf_reserve(ot_buf_t *b, size_t extra) {
  if (b->error) return false;
  if (extra > SIZE_MAX - b->len) {
    b->error = true;
    return false;
  }
  if (extra <= b->cap - b->len) return true;
  size_t need = b->len + extra;
  size_t ncap = b->cap ? b->cap * 2u : 256u;
  while (ncap < need) {
    if (ncap > SIZE_MAX / 2u) {
      ncap = need;
      break;
    }
    ncap *= 2u;
  }
  uint8_t *np = (uint8_t *)realloc(b->data, ncap);
  if (!np) {
    b->error = true;
    return false;
  }
  b->data = np;
  b->cap = ncap;
  return true;
}

void ot_buf_u8(ot_buf_t *b, uint8_t v) {
  if (!ot_buf_reserve(b, 1)) return;
  b->data[b->len++] = v;
}

void ot_buf_u16(ot_buf_t *b, uint16_t v) {
  if (!ot_buf_reserve(b, 2)) return;
  b->data[b->len++] = (uint8_t)(v >> 8);
  b->data[b->len++] = (uint8_t)v;
}

void ot_buf_i16(ot_buf_t *b, int16_t v) {
  ot_buf_u16(b, (uint16_t)v);
}

void ot_buf_u24(ot_buf_t *b, uint32_t v) {
  if (!ot_buf_reserve(b, 3)) return;
  b->data[b->len++] = (uint8_t)(v >> 16);
  b->data[b->len++] = (uint8_t)(v >> 8);
  b->data[b->len++] = (uint8_t)v;
}

void ot_buf_u32(ot_buf_t *b, uint32_t v) {
  if (!ot_buf_reserve(b, 4)) return;
  b->data[b->len++] = (uint8_t)(v >> 24);
  b->data[b->len++] = (uint8_t)(v >> 16);
  b->data[b->len++] = (uint8_t)(v >> 8);
  b->data[b->len++] = (uint8_t)v;
}

void ot_buf_i32(ot_buf_t *b, int32_t v) {
  ot_buf_u32(b, (uint32_t)v);
}

void ot_buf_bytes(ot_buf_t *b, const void *src, size_t len) {
  if (len == 0) return;
  if (!ot_buf_reserve(b, len)) return;
  memcpy(b->data + b->len, src, len);
  b->len += len;
}

void ot_buf_align4(ot_buf_t *b) {
  size_t rem = b->len & 3u;
  if (rem != 0) {
    size_t pad = 4u - rem;
    for (size_t i = 0; i < pad; i++) ot_buf_u8(b, 0);
  }
}

void ot_buf_patch_u16(ot_buf_t *b, size_t pos, uint16_t v) {
  if (b->error || pos > b->len || b->len - pos < 2u) return;
  b->data[pos] = (uint8_t)(v >> 8);
  b->data[pos + 1] = (uint8_t)v;
}

void ot_buf_patch_u32(ot_buf_t *b, size_t pos, uint32_t v) {
  if (b->error || pos > b->len || b->len - pos < 4u) return;
  b->data[pos] = (uint8_t)(v >> 24);
  b->data[pos + 1] = (uint8_t)(v >> 16);
  b->data[pos + 2] = (uint8_t)(v >> 8);
  b->data[pos + 3] = (uint8_t)v;
}

int16_t ot_round_i16(double v) {
  if (!isfinite(v)) return 0;
  if (v <= -32768.0) return -32768;
  if (v >= 32767.0) return 32767;
  return (int16_t)llround(v);
}

int32_t ot_round_i32(double v) {
  if (!isfinite(v)) return 0;
  if (v <= -2147483648.0) return INT32_MIN;
  if (v >= 2147483647.0) return INT32_MAX;
  return (int32_t)llround(v);
}

static int16_t quantize_fixed(double v, double scale) {
  if (!isfinite(v) || !isfinite(scale)) return 0;
  double scaled = v * scale;
  if (!isfinite(scaled) || scaled <= -32768.0) return -32768;
  if (scaled >= 32767.0) return 32767;
  return (int16_t)llround(scaled);
}

int16_t ot_f2dot14(double v) {
  return quantize_fixed(v, 16384.0);
}

int16_t ot_f4dot12(double v) {
  return quantize_fixed(v, 4096.0);
}

int16_t ot_f6dot10(double v) {
  return quantize_fixed(v, 1024.0);
}

void ot_write_uint32var(ot_buf_t *b, uint32_t v) {
  if (v < 0x80u) {
    ot_buf_u8(b, (uint8_t)v);
  } else if (v < 0x4000u) {
    ot_buf_u16(b, (uint16_t)(v | 0x8000u));
  } else if (v < 0x200000u) {
    ot_buf_u24(b, v | 0xC00000u);
  } else if (v < 0x10000000u) {
    ot_buf_u32(b, v | 0xE0000000u);
  } else {
    ot_buf_u8(b, 0xF0u);
    ot_buf_u32(b, v);
  }
}

void ot_write_packed_points(ot_buf_t *b, const uint16_t *indices, size_t count,
                            size_t total_points) {
  if (!indices || count == 0 || count == total_points) {
    ot_buf_u8(b, 0);
    return;
  }
  if (count >= 32768u) {
    b->error = true;
    return;
  }
  if (count < 0x80u) {
    ot_buf_u8(b, (uint8_t)count);
  } else {
    ot_buf_u16(b, (uint16_t)(count | 0x8000u));
  }
  size_t i = 0;
  uint16_t prev = 0;
  while (i < count) {
    bool is_word = ((uint32_t)(indices[i] - prev) > 255u);
    size_t run = 1;
    uint16_t scan_prev = indices[i];
    while (run < 128u && i + run < count) {
      uint32_t d = indices[i + run] - scan_prev;
      if (is_word) {
        /* Break out of word run if we see 2+ consecutive small deltas */
        if (d <= 255u && i + run + 1 < count &&
            (uint32_t)(indices[i + run + 1] - indices[i + run]) <= 255u) {
          break;
        }
      } else if (d > 255u) {
        break;
      }
      scan_prev = indices[i + run];
      run++;
    }
    ot_buf_u8(b, (uint8_t)((is_word ? 0x80u : 0x00u) | (run - 1u)));
    for (size_t k = 0; k < run; k++) {
      uint16_t d = (uint16_t)(indices[i + k] - prev);
      if (is_word) ot_buf_u16(b, d);
      else ot_buf_u8(b, (uint8_t)d);
      prev = indices[i + k];
    }
    i += run;
  }
}

static int delta_width_class(int32_t v, bool allow_32bit) {
  if (v == 0) return 0;
  if (v >= -128 && v <= 127) return 1;
  if (v >= -32768 && v <= 32767) return 2;
  return allow_32bit ? 3 : 2;
}

void ot_write_packed_deltas(ot_buf_t *b, const int32_t *vals, size_t count,
                            bool allow_32bit) {
  if (!allow_32bit) {
    for (size_t i = 0; i < count; i++) {
      if (vals[i] < -32768 || vals[i] > 32767) {
        b->error = true;
        return;
      }
    }
  }
  size_t i = 0;
  while (i < count) {
    if (vals[i] == 0) {
      size_t run = 1;
      while (run < 64u && i + run < count && vals[i + run] == 0) run++;
      ot_buf_u8(b, (uint8_t)(0x80u | (run - 1u)));
      i += run;
      continue;
    }
    int cls = delta_width_class(vals[i], allow_32bit);
    if (cls == 1) {
      size_t run = 1;
      while (run < 64u && i + run < count) {
        int c = delta_width_class(vals[i + run], allow_32bit);
        if (c > 1) break;
        if (c == 0) {
          /* Break only if >= 2 consecutive zeros (zero-run saves bytes) */
          if (i + run + 1 < count && vals[i + run + 1] == 0) break;
        }
        run++;
      }
      ot_buf_u8(b, (uint8_t)(0x00u | (run - 1u)));
      for (size_t k = 0; k < run; k++) {
        ot_buf_u8(b, (uint8_t)(int8_t)vals[i + k]);
      }
      i += run;
    } else if (cls == 2) {
      size_t run = 1;
      while (run < 64u && i + run < count) {
        int c = delta_width_class(vals[i + run], allow_32bit);
        if (c == 3) break;
        if (c == 0) {
          if (i + run + 1 < count && vals[i + run + 1] == 0) break;
        } else if (c == 1) {
          if (i + run + 1 < count &&
              delta_width_class(vals[i + run + 1], allow_32bit) == 1) {
            break;
          }
        }
        run++;
      }
      ot_buf_u8(b, (uint8_t)(0x40u | (run - 1u)));
      for (size_t k = 0; k < run; k++) {
        int32_t v = vals[i + k];
        if (!allow_32bit && (v < -32768 || v > 32767)) {
          b->error = true;
          return;
        }
        ot_buf_i16(b, (int16_t)v);
      }
      i += run;
    } else {
      size_t run = 1;
      while (run < 64u && i + run < count) {
        int c = delta_width_class(vals[i + run], allow_32bit);
        if (c != 3) break;
        run++;
      }
      ot_buf_u8(b, (uint8_t)(0xC0u | (run - 1u)));
      for (size_t k = 0; k < run; k++) {
        ot_buf_i32(b, vals[i + k]);
      }
      i += run;
    }
  }
}

void ot_write_cff2_index(ot_buf_t *b, const uint8_t *const *items,
                         const size_t *lens, size_t count) {
  if (count > UINT32_MAX) {
    b->error = true;
    return;
  }
  ot_buf_u32(b, (uint32_t)count);
  if (count == 0) return;

  size_t total = 0;
  for (size_t i = 0; i < count; i++) {
    if (lens[i] > (size_t)(UINT32_MAX - 1u) - total) {
      b->error = true;
      return;
    }
    total += lens[i];
  }
  size_t max_off = total + 1u;
  uint8_t off_sz = 4;
  if (max_off <= 0xFFu) off_sz = 1;
  else if (max_off <= 0xFFFFu) off_sz = 2;
  else if (max_off <= 0xFFFFFFu) off_sz = 3;

  ot_buf_u8(b, off_sz);
  uint32_t cur = 1;
  for (size_t i = 0; i <= count; i++) {
    if (off_sz == 1) ot_buf_u8(b, (uint8_t)cur);
    else if (off_sz == 2) ot_buf_u16(b, (uint16_t)cur);
    else if (off_sz == 3) ot_buf_u24(b, cur);
    else ot_buf_u32(b, cur);
    if (i < count) cur += (uint32_t)lens[i];
  }
  for (size_t i = 0; i < count; i++) {
    ot_buf_bytes(b, items[i], lens[i]);
  }
}

void ot_write_coverage(ot_buf_t *b, const uint16_t *sorted_gids, size_t count) {
  if (count > 65535u) {
    b->error = true;
    return;
  }
  if (count == 0) {
    ot_buf_u16(b, 1);
    ot_buf_u16(b, 0);
    return;
  }
  for (size_t i = 1; i < count; i++) {
    if (sorted_gids[i] <= sorted_gids[i - 1]) {
      b->error = true;
      return;
    }
  }
  size_t ranges = 1;
  for (size_t i = 1; i < count; i++) {
    if ((uint32_t)sorted_gids[i] != (uint32_t)sorted_gids[i - 1] + 1u) {
      ranges++;
    }
  }
  size_t sz1 = 4u + count * 2u;
  size_t sz2 = 4u + ranges * 6u;
  if (sz1 <= sz2) {
    ot_buf_u16(b, 1);
    ot_buf_u16(b, (uint16_t)count);
    for (size_t i = 0; i < count; i++) ot_buf_u16(b, sorted_gids[i]);
  } else {
    ot_buf_u16(b, 2);
    ot_buf_u16(b, (uint16_t)ranges);
    size_t i = 0;
    while (i < count) {
      size_t j = i + 1;
      while (j < count && (uint32_t)sorted_gids[j] == (uint32_t)sorted_gids[j - 1] + 1u) {
        j++;
      }
      ot_buf_u16(b, sorted_gids[i]);
      ot_buf_u16(b, sorted_gids[j - 1]);
      ot_buf_u16(b, (uint16_t)i);
      i = j;
    }
  }
}
