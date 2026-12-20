/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "sfnt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SFNT_MAX_FILE_BYTES (512u * 1024u * 1024u)
#define SFNT_MAX_TTC_FONTS 65535u
#define SFNT_MAX_TABLES 4095u

static bool sfnt_reserve_blob(sfnt_collection_t *col) {
  if (col->num_owned_blobs < col->cap_owned_blobs) return true;
  size_t ncap = col->cap_owned_blobs ? col->cap_owned_blobs * 2 : 16;
  uint8_t **narr = (uint8_t **)realloc(col->owned_blobs, ncap * sizeof(*narr));
  if (!narr) return false;
  col->owned_blobs = narr;
  col->cap_owned_blobs = ncap;
  return true;
}

static bool sfnt_track_blob(sfnt_collection_t *col, uint8_t *ptr) {
  if (!ptr) return true;
  if (!sfnt_reserve_blob(col)) return false;
  col->owned_blobs[col->num_owned_blobs++] = ptr;
  return true;
}

static bool sfnt_parse_single(const uint8_t *raw, size_t raw_size, size_t offset,
                              sfnt_font_t *font) {
  if (offset > raw_size || raw_size - offset < 12) return false;
  uint32_t ver = sfnt_be32(raw + offset);
  uint16_t n_tbl = sfnt_be16(raw + offset + 4);
  if (n_tbl > SFNT_MAX_TABLES) return false;
  if ((size_t)n_tbl * 16u > raw_size - offset - 12u) return false;

  font->sfnt_version = ver;
  font->num_tables = n_tbl;
  font->cap_tables = n_tbl ? n_tbl : 1;
  font->tables = (sfnt_table_ref_t *)calloc(font->cap_tables, sizeof(sfnt_table_ref_t));
  if (!font->tables) return false;

  for (size_t i = 0; i < n_tbl; i++) {
    const uint8_t *rec = raw + offset + 12 + i * 16;
    uint32_t tag = sfnt_be32(rec);
    uint32_t toff = sfnt_be32(rec + 8);
    uint32_t tlen = sfnt_be32(rec + 12);
    if ((size_t)toff > raw_size || (size_t)tlen > raw_size - (size_t)toff) {
      return false;
    }
    for (size_t j = 0; j < i; j++) {
      if (font->tables[j].tag == tag) return false;
    }
    font->tables[i].tag = tag;
    font->tables[i].data = raw + toff;
    font->tables[i].length = tlen;
    font->tables[i].dropped = false;
  }
  return true;
}

static bool sfnt_parse_collection(sfnt_collection_t *col) {
  if (col->raw_size < 12) return false;
  uint32_t top_tag = sfnt_be32(col->raw);
  if (top_tag == SFNT_TAG('t', 't', 'c', 'f')) {
    col->is_ttc = true;
    col->ttc_major = sfnt_be16(col->raw + 4);
    col->ttc_minor = sfnt_be16(col->raw + 6);
    uint32_t nf = sfnt_be32(col->raw + 8);
    if (nf == 0 || nf > SFNT_MAX_TTC_FONTS ||
        (uint64_t)nf * 4u > col->raw_size - 12u) {
      return false;
    }
    col->fonts = (sfnt_font_t *)calloc(nf, sizeof(sfnt_font_t));
    if (!col->fonts) return false;
    col->num_fonts = nf;
    for (uint32_t i = 0; i < nf; i++) {
      uint32_t off = sfnt_be32(col->raw + 12 + (size_t)i * 4u);
      if (!sfnt_parse_single(col->raw, col->raw_size, off, &col->fonts[i])) {
        return false;
      }
    }
  } else {
    col->is_ttc = false;
    col->fonts = (sfnt_font_t *)calloc(1, sizeof(sfnt_font_t));
    if (!col->fonts) return false;
    col->num_fonts = 1;
    if (!sfnt_parse_single(col->raw, col->raw_size, 0, &col->fonts[0])) {
      return false;
    }
  }
  return true;
}

bool sfnt_load_memory(const uint8_t *data, size_t len, sfnt_collection_t *col) {
  memset(col, 0, sizeof(*col));
  if (!data || len <= 12 || len > SFNT_MAX_FILE_BYTES) return false;
  col->raw_size = len;
  col->raw = (uint8_t *)malloc(len);
  if (!col->raw) return false;
  memcpy(col->raw, data, len);
  if (!sfnt_parse_collection(col)) {
    sfnt_free(col);
    return false;
  }
  return true;
}

bool sfnt_load_file(const char *path, sfnt_collection_t *col) {
  memset(col, 0, sizeof(*col));
  if (!path) return false;
  FILE *fp = fopen(path, "rb");
  if (!fp) return false;
  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return false;
  }
  long fsz = ftell(fp);
  if (fsz <= 12 || (uint64_t)fsz > SFNT_MAX_FILE_BYTES || fseek(fp, 0, SEEK_SET) != 0) {
    fclose(fp);
    return false;
  }
  col->raw_size = (size_t)fsz;
  col->raw = (uint8_t *)malloc(col->raw_size);
  if (!col->raw) {
    fclose(fp);
    return false;
  }
  if (fread(col->raw, 1, col->raw_size, fp) != col->raw_size) {
    fclose(fp);
    sfnt_free(col);
    return false;
  }
  fclose(fp);

  if (!sfnt_parse_collection(col)) {
    sfnt_free(col);
    return false;
  }
  return true;
}

void sfnt_free(sfnt_collection_t *col) {
  if (!col) return;
  if (col->fonts) {
    for (size_t i = 0; i < col->num_fonts; i++) {
      free(col->fonts[i].tables);
    }
  }
  free(col->fonts);
  for (size_t i = 0; i < col->num_owned_blobs; i++) {
    free(col->owned_blobs[i]);
  }
  free(col->owned_blobs);
  free(col->raw);
  memset(col, 0, sizeof(*col));
}

const sfnt_table_ref_t *sfnt_find_table(const sfnt_font_t *font, uint32_t tag) {
  if (!font) return NULL;
  for (size_t i = 0; i < font->num_tables; i++) {
    if (!font->tables[i].dropped && font->tables[i].tag == tag) {
      return &font->tables[i];
    }
  }
  return NULL;
}

static bool sfnt_font_reserve_table(sfnt_font_t *font, uint32_t tag) {
  for (size_t i = 0; i < font->num_tables; i++) {
    if (font->tables[i].tag == tag) return true;
  }
  if (font->num_tables < font->cap_tables) return true;
  size_t ncap = font->cap_tables ? font->cap_tables * 2 : 16;
  sfnt_table_ref_t *narr = (sfnt_table_ref_t *)realloc(
      font->tables, ncap * sizeof(*narr));
  if (!narr) return false;
  font->tables = narr;
  font->cap_tables = ncap;
  return true;
}

static bool sfnt_font_set_table(sfnt_font_t *font, uint32_t tag,
                                const uint8_t *data, size_t len) {
  if (!sfnt_font_reserve_table(font, tag)) return false;
  for (size_t i = 0; i < font->num_tables; i++) {
    if (font->tables[i].tag == tag) {
      font->tables[i].data = data;
      font->tables[i].length = len;
      font->tables[i].dropped = false;
      return true;
    }
  }
  font->tables[font->num_tables++] = (sfnt_table_ref_t){
      .tag = tag,
      .data = data,
      .length = len,
      .dropped = false,
  };
  return true;
}

bool sfnt_set_table_shared(sfnt_collection_t *col, uint32_t tag,
                           uint8_t *data_take_ownership, size_t len) {
  if (data_take_ownership && !sfnt_reserve_blob(col)) return false;
  for (size_t i = 0; i < col->num_fonts; i++) {
    if (!sfnt_font_reserve_table(&col->fonts[i], tag)) return false;
  }
  for (size_t i = 0; i < col->num_fonts; i++) {
    (void)sfnt_font_set_table(&col->fonts[i], tag, data_take_ownership, len);
  }
  if (data_take_ownership) {
    col->owned_blobs[col->num_owned_blobs++] = data_take_ownership;
  }
  return true;
}

void sfnt_drop_table(sfnt_collection_t *col, uint32_t tag) {
  for (size_t i = 0; i < col->num_fonts; i++) {
    for (size_t j = 0; j < col->fonts[i].num_tables; j++) {
      if (col->fonts[i].tables[j].tag == tag) {
        col->fonts[i].tables[j].dropped = true;
      }
    }
  }
}

bool sfnt_parse_fvar(const sfnt_font_t *font, sfnt_fvar_axis_t **axes_out,
                     size_t *axis_count_out) {
  *axes_out = NULL;
  *axis_count_out = 0;
  const sfnt_table_ref_t *t = sfnt_find_table(font, SFNT_TAG('f', 'v', 'a', 'r'));
  if (!t) return true;
  if (t->length < 16) return false;

  uint16_t aoff = sfnt_be16(t->data + 4);
  uint16_t acnt = sfnt_be16(t->data + 8);
  uint16_t asz = sfnt_be16(t->data + 10);
  if (acnt == 0) return true;
  if (asz < 20 || aoff > t->length ||
      (uint64_t)acnt * (uint64_t)asz > t->length - aoff) {
    return false;
  }

  sfnt_fvar_axis_t *axes = (sfnt_fvar_axis_t *)calloc(acnt, sizeof(*axes));
  if (!axes) return false;
  for (uint16_t i = 0; i < acnt; i++) {
    const uint8_t *p = t->data + aoff + (size_t)i * asz;
    axes[i].tag = sfnt_be32(p);
    axes[i].min_val = (double)sfnt_be32s(p + 4) / 65536.0;
    axes[i].def_val = (double)sfnt_be32s(p + 8) / 65536.0;
    axes[i].max_val = (double)sfnt_be32s(p + 12) / 65536.0;
  }
  *axes_out = axes;
  *axis_count_out = acnt;
  return true;
}

uint16_t sfnt_read_maxp_num_glyphs(const sfnt_font_t *font) {
  const sfnt_table_ref_t *t = sfnt_find_table(font, SFNT_TAG('m', 'a', 'x', 'p'));
  if (!t || t->length < 6) return 0;
  return sfnt_be16(t->data + 4);
}

bool sfnt_all_fonts_have_glyph_count(const sfnt_collection_t *col, uint16_t num_glyphs) {
  if (!col || !col->fonts || col->num_fonts == 0) return false;
  for (size_t i = 0; i < col->num_fonts; i++) {
    if (sfnt_read_maxp_num_glyphs(&col->fonts[i]) != num_glyphs) return false;
  }
  return true;
}

static bool sfnt_tables_equal(const sfnt_table_ref_t *a, const sfnt_table_ref_t *b) {
  if (!a && !b) return true;
  if (!a || !b) return false;
  if (a->length != b->length) return false;
  if (a->data == b->data || a->length == 0) return true;
  return memcmp(a->data, b->data, a->length) == 0;
}

bool sfnt_validate_ttc_hvgl_consistency(const sfnt_collection_t *col, uint16_t num_glyphs,
                                        size_t *fvar_axis_count_out,
                                        char *err_buf, size_t err_cap) {
  if (fvar_axis_count_out) *fvar_axis_count_out = 0;
  if (!col || !col->fonts || col->num_fonts == 0) {
    if (err_buf && err_cap) snprintf(err_buf, err_cap, "empty SFNT collection");
    return false;
  }

  const sfnt_font_t *f0 = &col->fonts[0];
  const sfnt_table_ref_t *hvgl0 = sfnt_find_table(f0, SFNT_TAG('h', 'v', 'g', 'l'));
  const sfnt_table_ref_t *hvpm0 = sfnt_find_table(f0, SFNT_TAG('h', 'v', 'p', 'm'));
  if (!hvgl0) {
    if (err_buf && err_cap) snprintf(err_buf, err_cap, "font[0] missing 'hvgl' table");
    return false;
  }

  sfnt_fvar_axis_t *axes0 = NULL;
  size_t n_axes0 = 0;
  if (!sfnt_parse_fvar(f0, &axes0, &n_axes0)) {
    if (err_buf && err_cap) snprintf(err_buf, err_cap, "font[0] has invalid 'fvar' table");
    return false;
  }
  bool has_fvar0 = (sfnt_find_table(f0, SFNT_TAG('f', 'v', 'a', 'r')) != NULL);

  bool ok = true;
  for (size_t i = 0; i < col->num_fonts; i++) {
    const sfnt_font_t *fi = &col->fonts[i];
    uint16_t ng = sfnt_read_maxp_num_glyphs(fi);
    if (ng != num_glyphs) {
      if (err_buf && err_cap) {
        snprintf(err_buf, err_cap,
                 "font[%zu] maxp.numGlyphs=%u != hvgl glyphCount=%u",
                 i, (unsigned)ng, (unsigned)num_glyphs);
      }
      ok = false;
      break;
    }
    if (i == 0) continue;

    const sfnt_table_ref_t *hvgli = sfnt_find_table(fi, SFNT_TAG('h', 'v', 'g', 'l'));
    if (!sfnt_tables_equal(hvgl0, hvgli)) {
      if (err_buf && err_cap) {
        snprintf(err_buf, err_cap, "font[%zu] 'hvgl' differs from font[0]", i);
      }
      ok = false;
      break;
    }
    const sfnt_table_ref_t *hvpmi = sfnt_find_table(fi, SFNT_TAG('h', 'v', 'p', 'm'));
    if (!sfnt_tables_equal(hvpm0, hvpmi)) {
      if (err_buf && err_cap) {
        snprintf(err_buf, err_cap, "font[%zu] 'hvpm' differs from font[0]", i);
      }
      ok = false;
      break;
    }
    bool has_fvari = (sfnt_find_table(fi, SFNT_TAG('f', 'v', 'a', 'r')) != NULL);
    if (has_fvari != has_fvar0) {
      if (err_buf && err_cap) {
        snprintf(err_buf, err_cap, "font[%zu] 'fvar' presence differs from font[0]", i);
      }
      ok = false;
      break;
    }
    sfnt_fvar_axis_t *axesi = NULL;
    size_t n_axesi = 0;
    if (!sfnt_parse_fvar(fi, &axesi, &n_axesi)) {
      if (err_buf && err_cap) {
        snprintf(err_buf, err_cap, "font[%zu] has invalid 'fvar' table", i);
      }
      ok = false;
      break;
    }
    if (n_axesi != n_axes0) {
      free(axesi);
      if (err_buf && err_cap) {
        snprintf(err_buf, err_cap, "font[%zu] fvar axisCount=%zu != font[0] (%zu)",
                 i, n_axesi, n_axes0);
      }
      ok = false;
      break;
    }
    for (size_t a = 0; a < n_axes0; a++) {
      if (axesi[a].tag != axes0[a].tag) {
        if (err_buf && err_cap) {
          snprintf(err_buf, err_cap,
                   "font[%zu] fvar axis %zu tag differs from font[0]", i, a);
        }
        ok = false;
        break;
      }
    }
    free(axesi);
    if (!ok) break;
  }

  free(axes0);
  if (ok && fvar_axis_count_out) *fvar_axis_count_out = n_axes0;
  return ok;
}

bool sfnt_read_hmtx_metrics(const sfnt_font_t *font, uint32_t gid,
                            uint16_t *adv_out, int16_t *lsb_out) {
  const sfnt_table_ref_t *hhea = sfnt_find_table(font, SFNT_TAG('h', 'h', 'e', 'a'));
  const sfnt_table_ref_t *hmtx = sfnt_find_table(font, SFNT_TAG('h', 'm', 't', 'x'));
  if (!hhea || !hmtx || hhea->length < 36) return false;
  uint16_t nhm = sfnt_be16(hhea->data + 34);
  if (nhm == 0 || (size_t)nhm * 4 > hmtx->length) return false;
  if (gid < nhm) {
    if (adv_out) *adv_out = sfnt_be16(hmtx->data + (size_t)gid * 4u);
    if (lsb_out) *lsb_out = sfnt_be16s(hmtx->data + (size_t)gid * 4u + 2u);
    return true;
  }
  if (adv_out) *adv_out = sfnt_be16(hmtx->data + (size_t)(nhm - 1) * 4u);
  size_t lsb_off_base = (size_t)nhm * 4u;
  uint64_t extra_off = (uint64_t)(gid - nhm) * 2u;
  if (extra_off > hmtx->length - lsb_off_base) return false;
  size_t lsb_off = lsb_off_base + (size_t)extra_off;
  if (hmtx->length - lsb_off < 2) return false;
  if (lsb_out) *lsb_out = sfnt_be16s(hmtx->data + lsb_off);
  return true;
}

typedef struct {
  const uint8_t *old_ptr;
  size_t old_len;
  uint8_t *new_ptr;
  size_t new_len;
} cloned_blob_t;

static uint8_t *clone_unique_blob(sfnt_collection_t *col,
                                  cloned_blob_t *cache, size_t *cache_n,
                                  const uint8_t *src, size_t src_len,
                                  size_t alloc_len) {
  for (size_t i = 0; i < *cache_n; i++) {
    if (cache[i].old_ptr == src && cache[i].old_len == src_len &&
        cache[i].new_len >= alloc_len) {
      return cache[i].new_ptr;
    }
  }
  uint8_t *buf = (uint8_t *)calloc(1, alloc_len);
  if (!buf) return NULL;
  if (src_len > 0) {
    memcpy(buf, src, src_len < alloc_len ? src_len : alloc_len);
  }
  if (!sfnt_track_blob(col, buf)) {
    free(buf);
    return NULL;
  }
  cache[*cache_n] = (cloned_blob_t){src, src_len, buf, alloc_len};
  (*cache_n)++;
  return buf;
}

static uint8_t *find_cloned_blob(const cloned_blob_t *cache, size_t cache_n,
                                 const uint8_t *src, size_t src_len,
                                 size_t *out_len) {
  for (size_t i = 0; i < cache_n; i++) {
    if (cache[i].old_ptr == src && cache[i].old_len == src_len) {
      if (out_len) *out_len = cache[i].new_len;
      return cache[i].new_ptr;
    }
  }
  return NULL;
}

static bool tag_in_list(const uint32_t *tags, size_t count, uint32_t tag) {
  for (size_t i = 0; i < count; i++) {
    if (tags[i] == tag) return true;
  }
  return false;
}

static uint32_t make_private_axis_tag(uint16_t idx, const uint32_t *existing,
                                      size_t n_existing) {
  for (unsigned lead = 'P'; lead <= 'Z'; lead++) {
    uint32_t t = SFNT_TAG(lead,
                          (unsigned)('0' + (idx / 100u) % 10u),
                          (unsigned)('0' + (idx / 10u) % 10u),
                          (unsigned)('0' + idx % 10u));
    if (!tag_in_list(existing, n_existing, t)) return t;
  }
  for (unsigned lead = 'a'; lead <= 'z'; lead++) {
    uint32_t t = SFNT_TAG(lead,
                          (unsigned)('0' + (idx / 100u) % 10u),
                          (unsigned)('0' + (idx / 10u) % 10u),
                          (unsigned)('0' + idx % 10u));
    if (!tag_in_list(existing, n_existing, t)) return t;
  }
  return SFNT_TAG('X',
                  (unsigned)('0' + (idx / 100u) % 10u),
                  (unsigned)('0' + (idx / 10u) % 10u),
                  (unsigned)('0' + idx % 10u));
}

static uint8_t *extend_fvar_blob(sfnt_collection_t *col, cloned_blob_t *cache,
                                 size_t *cache_n, const sfnt_table_ref_t *fv,
                                 uint16_t orig_axes, uint16_t new_axes,
                                 size_t *out_len) {
  if (fv) {
    uint8_t *cached = find_cloned_blob(cache, *cache_n, fv->data, fv->length, out_len);
    if (cached) return cached;
  }

  uint16_t aoff = 16, asz = 20, icnt = 0, isz = 0;
  uint16_t major = 1, minor = 0, reserved = 2;
  uint16_t fallback_name_id = 256;
  bool has_ps = false;

  if (fv) {
    if (fv->length < 16) return NULL;
    major = sfnt_be16(fv->data + 0);
    minor = sfnt_be16(fv->data + 2);
    aoff = sfnt_be16(fv->data + 4);
    reserved = sfnt_be16(fv->data + 6);
    uint16_t acnt = sfnt_be16(fv->data + 8);
    asz = sfnt_be16(fv->data + 10);
    icnt = sfnt_be16(fv->data + 12);
    isz = sfnt_be16(fv->data + 14);
    if (aoff < 16 || acnt != orig_axes || asz < 20) return NULL;
    if ((uint64_t)aoff + (uint64_t)acnt * asz > fv->length) return NULL;
    size_t inst_base = (size_t)aoff + (size_t)acnt * asz;
    if (icnt > 0) {
      if (isz < 4u + 4u * orig_axes) return NULL;
      if ((uint64_t)inst_base + (uint64_t)icnt * isz > fv->length) return NULL;
      has_ps = (isz >= 6u + 4u * orig_axes);
    }
    if (orig_axes > 0) {
      uint16_t nid = sfnt_be16(fv->data + aoff + 18);
      if (nid >= 256) fallback_name_id = nid;
    }
  }

  size_t new_isz = 4u + 4u * (size_t)new_axes + (has_ps ? 2u : 0u);
  if (new_isz > UINT16_MAX) return NULL;
  size_t flen = 16u + 20u * (size_t)new_axes + (size_t)icnt * new_isz;
  uint8_t *buf = (uint8_t *)calloc(1, flen);
  if (!buf) return NULL;

  sfnt_put_be16(buf + 0, major);
  sfnt_put_be16(buf + 2, minor);
  sfnt_put_be16(buf + 4, 16);
  sfnt_put_be16(buf + 6, reserved);
  sfnt_put_be16(buf + 8, new_axes);
  sfnt_put_be16(buf + 10, 20);
  sfnt_put_be16(buf + 12, icnt);
  sfnt_put_be16(buf + 14, (uint16_t)new_isz);

  uint32_t *seen_tags = (uint32_t *)malloc((size_t)new_axes * sizeof(uint32_t));
  if (!seen_tags) {
    free(buf);
    return NULL;
  }
  size_t n_seen = 0;

  for (uint16_t a = 0; a < orig_axes; a++) {
    const uint8_t *src_ax = fv->data + aoff + (size_t)a * asz;
    memcpy(buf + 16u + (size_t)a * 20u, src_ax, 20);
    seen_tags[n_seen++] = sfnt_be32(src_ax);
  }
  for (uint16_t a = orig_axes; a < new_axes; a++) {
    uint32_t tag = make_private_axis_tag((uint16_t)(a - orig_axes), seen_tags, n_seen);
    seen_tags[n_seen++] = tag;
    uint8_t *p = buf + 16u + (size_t)a * 20u;
    sfnt_put_be32(p + 0, tag);
    sfnt_put_be32(p + 4, (uint32_t)-65536); /* min = -1.0 */
    sfnt_put_be32(p + 8, 0u);               /* def =  0.0 */
    sfnt_put_be32(p + 12, 65536u);          /* max = +1.0 */
    sfnt_put_be16(p + 16, 1u);              /* HIDDEN_AXIS */
    sfnt_put_be16(p + 18, fallback_name_id);
  }
  free(seen_tags);

  if (fv && icnt > 0) {
    const uint8_t *src_inst = fv->data + aoff + (size_t)orig_axes * asz;
    uint8_t *dst_inst = buf + 16u + 20u * (size_t)new_axes;
    size_t copy_prefix = 4u + 4u * (size_t)orig_axes;
    for (uint16_t i = 0; i < icnt; i++) {
      const uint8_t *q = src_inst + (size_t)i * isz;
      uint8_t *p = dst_inst + (size_t)i * new_isz;
      memcpy(p, q, copy_prefix);
      if (has_ps) {
        memcpy(p + 4u + 4u * (size_t)new_axes, q + copy_prefix, 2);
      }
    }
  }

  if (!sfnt_track_blob(col, buf)) {
    free(buf);
    return NULL;
  }
  if (fv) {
    cache[*cache_n] = (cloned_blob_t){fv->data, fv->length, buf, flen};
    (*cache_n)++;
  }
  *out_len = flen;
  return buf;
}

static uint8_t *extend_avar_blob(sfnt_collection_t *col, cloned_blob_t *cache,
                                 size_t *cache_n, const sfnt_table_ref_t *av,
                                 uint16_t orig_axes, uint16_t new_axes,
                                 size_t *out_len) {
  uint8_t *cached = find_cloned_blob(cache, *cache_n, av->data, av->length, out_len);
  if (cached) return cached;

  if (av->length < 8) return NULL;
  if (sfnt_be16(av->data + 0) != 1 || sfnt_be16(av->data + 2) != 0) return NULL;
  if (sfnt_be16(av->data + 6) != orig_axes) return NULL;

  size_t cur = 8;
  for (uint16_t a = 0; a < orig_axes; a++) {
    if (av->length - cur < 2) return NULL;
    uint16_t pcnt = sfnt_be16(av->data + cur);
    cur += 2;
    size_t pbytes = (size_t)pcnt * 4u;
    if (av->length - cur < pbytes) return NULL;
    cur += pbytes;
  }
  size_t orig_end = cur;
  size_t add = (size_t)(new_axes - orig_axes) * 14u;
  size_t alen = orig_end + add;
  uint8_t *buf = (uint8_t *)calloc(1, alen);
  if (!buf) return NULL;
  memcpy(buf, av->data, orig_end);
  sfnt_put_be16(buf + 6, new_axes);
  for (uint16_t a = orig_axes; a < new_axes; a++) {
    uint8_t *p = buf + orig_end + (size_t)(a - orig_axes) * 14u;
    sfnt_put_be16(p + 0, 3);
    sfnt_put_be16(p + 2, (uint16_t)-16384);
    sfnt_put_be16(p + 4, (uint16_t)-16384);
    sfnt_put_be16(p + 6, 0);
    sfnt_put_be16(p + 8, 0);
    sfnt_put_be16(p + 10, 16384);
    sfnt_put_be16(p + 12, 16384);
  }
  if (!sfnt_track_blob(col, buf)) {
    free(buf);
    return NULL;
  }
  cache[*cache_n] = (cloned_blob_t){av->data, av->length, buf, alen};
  (*cache_n)++;
  *out_len = alen;
  return buf;
}

static uint8_t *extend_ivs_table_blob(sfnt_collection_t *col, cloned_blob_t *cache,
                                      size_t *cache_n, const sfnt_table_ref_t *t,
                                      uint32_t tag, uint16_t orig_axes,
                                      uint16_t new_axes, size_t *out_len) {
  uint8_t *cached = find_cloned_blob(cache, *cache_n, t->data, t->length, out_len);
  if (cached) return cached;

  size_t ivs_off = 0;
  if (tag == SFNT_TAG('M', 'V', 'A', 'R')) {
    if (t->length < 12 || sfnt_be16(t->data + 0) != 1) return NULL;
    ivs_off = sfnt_be16(t->data + 10);
  } else {
    if (t->length < 20 || sfnt_be16(t->data + 0) != 1) return NULL;
    ivs_off = sfnt_be32(t->data + 4);
  }
  if (ivs_off == 0) {
    /* Table has no ItemVariationStore to patch */
    *out_len = t->length;
    return (uint8_t *)t->data;
  }
  if (ivs_off > t->length || t->length - ivs_off < 8) return NULL;
  if (sfnt_be16(t->data + ivs_off) != 1) return NULL;
  uint32_t rlo = sfnt_be32(t->data + ivs_off + 2);
  if (rlo > t->length - ivs_off || t->length - ivs_off - rlo < 4) return NULL;
  size_t vrl_abs = ivs_off + (size_t)rlo;
  uint16_t rax = sfnt_be16(t->data + vrl_abs);
  uint16_t rcnt = sfnt_be16(t->data + vrl_abs + 2);
  if (rax != orig_axes) return NULL;
  uint64_t old_vrl_data = (uint64_t)rcnt * (uint64_t)rax * 6u;
  if (old_vrl_data > t->length - vrl_abs - 4u) return NULL;

  /* Append relocated VariationRegionList at aligned end so no other offsets shift */
  size_t new_vrl_abs = (t->length + 3u) & ~(size_t)3u;
  if (new_vrl_abs < t->length || new_vrl_abs - ivs_off > UINT32_MAX) return NULL;
  uint64_t new_vrl_sz64 = 4u + (uint64_t)rcnt * (uint64_t)new_axes * 6u;
  if (new_vrl_sz64 > SIZE_MAX - new_vrl_abs) return NULL;
  size_t new_len = new_vrl_abs + (size_t)new_vrl_sz64;

  uint8_t *buf = (uint8_t *)calloc(1, new_len);
  if (!buf) return NULL;
  memcpy(buf, t->data, t->length);
  sfnt_put_be32(buf + ivs_off + 2u, (uint32_t)(new_vrl_abs - ivs_off));
  sfnt_put_be16(buf + new_vrl_abs, new_axes);
  sfnt_put_be16(buf + new_vrl_abs + 2u, rcnt);
  for (uint16_t r = 0; r < rcnt; r++) {
    memcpy(buf + new_vrl_abs + 4u + (size_t)r * (size_t)new_axes * 6u,
           t->data + vrl_abs + 4u + (size_t)r * (size_t)rax * 6u,
           (size_t)rax * 6u);
  }

  if (!sfnt_track_blob(col, buf)) {
    free(buf);
    return NULL;
  }
  cache[*cache_n] = (cloned_blob_t){t->data, t->length, buf, new_len};
  (*cache_n)++;
  *out_len = new_len;
  return buf;
}

bool sfnt_extend_var_axes(sfnt_collection_t *col, uint16_t orig_axes, uint16_t new_axes) {
  if (!col || col->num_fonts == 0) return false;
  if (new_axes <= orig_axes) return true;

  cloned_blob_t *cache = (cloned_blob_t *)calloc(col->num_fonts * 6u + 6u, sizeof(*cache));
  if (!cache) return false;
  size_t cache_n = 0;
  bool ok = true;

  uint32_t ivs_tags[3] = {
      SFNT_TAG('H', 'V', 'A', 'R'),
      SFNT_TAG('V', 'V', 'A', 'R'),
      SFNT_TAG('M', 'V', 'A', 'R'),
  };

  for (size_t i = 0; i < col->num_fonts && ok; i++) {
    sfnt_font_t *f = &col->fonts[i];

    const sfnt_table_ref_t *fv = sfnt_find_table(f, SFNT_TAG('f', 'v', 'a', 'r'));
    if (!fv && orig_axes != 0) {
      ok = false;
      break;
    }
    size_t flen = 0;
    uint8_t *fbuf = extend_fvar_blob(col, cache, &cache_n, fv, orig_axes, new_axes, &flen);
    if (!fbuf || !sfnt_font_set_table(f, SFNT_TAG('f', 'v', 'a', 'r'), fbuf, flen)) {
      ok = false;
      break;
    }

    const sfnt_table_ref_t *av = sfnt_find_table(f, SFNT_TAG('a', 'v', 'a', 'r'));
    if (av) {
      size_t alen = 0;
      uint8_t *abuf = extend_avar_blob(col, cache, &cache_n, av, orig_axes, new_axes, &alen);
      if (!abuf || !sfnt_font_set_table(f, SFNT_TAG('a', 'v', 'a', 'r'), abuf, alen)) {
        ok = false;
        break;
      }
    }

    for (int t = 0; t < 3; t++) {
      const sfnt_table_ref_t *vt = sfnt_find_table(f, ivs_tags[t]);
      if (!vt) continue;
      size_t vlen = 0;
      uint8_t *vbuf = extend_ivs_table_blob(col, cache, &cache_n, vt, ivs_tags[t],
                                            orig_axes, new_axes, &vlen);
      if (!vbuf) {
        ok = false;
        break;
      }
      if (vbuf != vt->data && !sfnt_font_set_table(f, ivs_tags[t], vbuf, vlen)) {
        ok = false;
        break;
      }
    }
  }

  free(cache);
  return ok;
}

bool sfnt_patch_head_and_maxp(sfnt_collection_t *col, uint16_t num_glyphs,
                              uint16_t max_points, uint16_t max_contours,
                              int16_t xmin, int16_t ymin, int16_t xmax,
                              int16_t ymax, const int16_t *extra_hmtx_lsbs,
                              size_t extra_hmtx_lsbs_count,
                              bool extend_mtx) {
  if (!col || col->num_fonts == 0) return false;

  cloned_blob_t *cache = (cloned_blob_t *)calloc(col->num_fonts * 5u + 5u, sizeof(*cache));
  if (!cache) return false;
  size_t cache_n = 0;
  bool ok = true;

  for (size_t i = 0; i < col->num_fonts && ok; i++) {
    sfnt_font_t *f = &col->fonts[i];
    uint16_t orig_num_glyphs = sfnt_read_maxp_num_glyphs(f);
    const sfnt_table_ref_t *head = sfnt_find_table(f, SFNT_TAG('h', 'e', 'a', 'd'));
    if (!head || head->length < 54) {
      ok = false;
      break;
    }
    uint8_t *hbuf = clone_unique_blob(col, cache, &cache_n, head->data, head->length,
                                      head->length);
    if (!hbuf) {
      ok = false;
      break;
    }
    sfnt_put_be32(hbuf + 8, 0); /* checkSumAdjustment zeroed first */
    sfnt_put_be16(hbuf + 36, (uint16_t)xmin);
    sfnt_put_be16(hbuf + 38, (uint16_t)ymin);
    sfnt_put_be16(hbuf + 40, (uint16_t)xmax);
    sfnt_put_be16(hbuf + 42, (uint16_t)ymax);
    sfnt_put_be16(hbuf + 50, 1); /* indexToLocFormat = long */
    sfnt_put_be16(hbuf + 52, 0);
    if (!sfnt_font_set_table(f, SFNT_TAG('h', 'e', 'a', 'd'), hbuf, head->length)) {
      ok = false;
      break;
    }

    const sfnt_table_ref_t *maxp = sfnt_find_table(f, SFNT_TAG('m', 'a', 'x', 'p'));
    if (!maxp || maxp->length < 6) {
      ok = false;
      break;
    }
    uint8_t *mbuf = clone_unique_blob(col, cache, &cache_n, maxp->data, maxp->length, 32);
    if (!mbuf) {
      ok = false;
      break;
    }
    sfnt_put_be32(mbuf + 0, 0x00010000u);
    sfnt_put_be16(mbuf + 4, num_glyphs);
    sfnt_put_be16(mbuf + 6, max_points);
    sfnt_put_be16(mbuf + 8, max_contours);
    memset(mbuf + 10, 0, 22);
    sfnt_put_be16(mbuf + 14, 2); /* maxZones */
    if (!sfnt_font_set_table(f, SFNT_TAG('m', 'a', 'x', 'p'), mbuf, 32)) {
      ok = false;
      break;
    }

    if (extend_mtx && num_glyphs > orig_num_glyphs) {
      size_t extra_cnt = (size_t)(num_glyphs - orig_num_glyphs);
      size_t extra_bytes = extra_cnt * 2u;
      uint32_t mtx_tags[2] = {
          SFNT_TAG('h', 'm', 't', 'x'),
          SFNT_TAG('v', 'm', 't', 'x'),
      };
      for (int m = 0; m < 2; m++) {
        const sfnt_table_ref_t *mt = sfnt_find_table(f, mtx_tags[m]);
        if (mt) {
          size_t nlen = mt->length + extra_bytes;
          uint8_t *nbuf = clone_unique_blob(col, cache, &cache_n, mt->data,
                                            mt->length, nlen);
          if (!nbuf) {
            ok = false;
            break;
          }
          if (m == 0 && extra_hmtx_lsbs) {
            if (extra_cnt > extra_hmtx_lsbs_count) {
              ok = false;
              break;
            }
            for (size_t k = 0; k < extra_cnt; k++) {
              sfnt_put_be16(nbuf + mt->length + k * 2u, (uint16_t)extra_hmtx_lsbs[k]);
            }
          }
          if (!sfnt_font_set_table(f, mtx_tags[m], nbuf, nlen)) {
            ok = false;
            break;
          }
        }
      }
      if (!ok) break;

      const sfnt_table_ref_t *post = sfnt_find_table(f, SFNT_TAG('p', 'o', 's', 't'));
      if (post && post->length >= 34 && sfnt_be32(post->data) == 0x00020000u) {
        uint16_t post_ng = sfnt_be16(post->data + 32);
        size_t idx_end = 34u + (size_t)post_ng * 2u;
        if (post_ng == orig_num_glyphs && idx_end <= post->length) {
          size_t new_plen = post->length + extra_bytes;
          uint8_t *pbuf = find_cloned_blob(cache, cache_n, post->data, post->length, NULL);
          if (!pbuf) {
            pbuf = (uint8_t *)calloc(1, new_plen);
            if (!pbuf) {
              ok = false;
              break;
            }
            memcpy(pbuf, post->data, idx_end);
            sfnt_put_be16(pbuf + 32, num_glyphs);
            if (post->length > idx_end) {
              memcpy(pbuf + idx_end + extra_bytes, post->data + idx_end,
                     post->length - idx_end);
            }
            if (!sfnt_track_blob(col, pbuf)) {
              free(pbuf);
              ok = false;
              break;
            }
            cache[cache_n++] = (cloned_blob_t){post->data, post->length, pbuf, new_plen};
          }
          if (!sfnt_font_set_table(f, SFNT_TAG('p', 'o', 's', 't'), pbuf, new_plen)) {
            ok = false;
            break;
          }
        }
      }
    }
  }

  free(cache);
  return ok;
}

typedef struct {
  uint16_t pid;
  uint16_t eid;
  uint32_t off;
} cmap_rec_t;

static int cmp_cmap_rec(const void *a, const void *b) {
  const cmap_rec_t *ra = (const cmap_rec_t *)a;
  const cmap_rec_t *rb = (const cmap_rec_t *)b;
  if (ra->pid < rb->pid) return -1;
  if (ra->pid > rb->pid) return 1;
  if (ra->eid < rb->eid) return -1;
  if (ra->eid > rb->eid) return 1;
  return 0;
}

bool sfnt_ensure_win_cmap(sfnt_collection_t *col) {
  if (!col || col->num_fonts == 0) return false;

  cloned_blob_t *cache = (cloned_blob_t *)calloc(col->num_fonts + 1u, sizeof(*cache));
  if (!cache) return false;
  size_t cache_n = 0;
  bool ok = true;

  for (size_t i = 0; i < col->num_fonts && ok; i++) {
    sfnt_font_t *f = &col->fonts[i];
    const sfnt_table_ref_t *cmap = sfnt_find_table(f, SFNT_TAG('c', 'm', 'a', 'p'));
    if (!cmap || cmap->length < 4u) continue;

    size_t cached_len = 0;
    uint8_t *cached = find_cloned_blob(cache, cache_n, cmap->data, cmap->length, &cached_len);
    if (cached) {
      if (!sfnt_font_set_table(f, SFNT_TAG('c', 'm', 'a', 'p'), cached, cached_len)) {
        ok = false;
      }
      continue;
    }

    uint16_t version = sfnt_be16(cmap->data + 0);
    uint16_t n_sub = sfnt_be16(cmap->data + 2);
    size_t hdr_size = 4u + (size_t)n_sub * 8u;
    if (version != 0u || n_sub == 0u || hdr_size > cmap->length) continue;

    bool has_win_ucs4 = false;
    bool has_win_bmp = false;
    bool has_u_full = false;
    bool has_u_bmp = false;
    uint32_t u_full_off = 0;
    uint32_t u_bmp_off = 0;
    bool offsets_valid = true;

    for (uint16_t r = 0; r < n_sub; r++) {
      const uint8_t *rec = cmap->data + 4u + (size_t)r * 8u;
      uint16_t pid = sfnt_be16(rec + 0);
      uint16_t eid = sfnt_be16(rec + 2);
      uint32_t sub_off = sfnt_be32(rec + 4);
      if ((size_t)sub_off < hdr_size || (size_t)sub_off > cmap->length) {
        offsets_valid = false;
        break;
      }
      if (pid == 3u && eid == 10u) has_win_ucs4 = true;
      if (pid == 3u && eid == 1u) has_win_bmp = true;
      if (!has_u_full && pid == 0u && eid == 4u &&
          cmap->length - (size_t)sub_off >= 2u &&
          sfnt_be16(cmap->data + sub_off) == 12u) {
        has_u_full = true;
        u_full_off = sub_off;
      }
      if (!has_u_bmp && pid == 0u && (eid == 3u || eid == 1u || eid == 0u) &&
          cmap->length - (size_t)sub_off >= 2u &&
          sfnt_be16(cmap->data + sub_off) == 4u) {
        has_u_bmp = true;
        u_bmp_off = sub_off;
      }
    }
    if (!offsets_valid) continue;

    bool add_ucs4 = (!has_win_ucs4 && has_u_full);
    bool add_bmp = (!has_win_bmp && has_u_bmp);
    size_t n_add = (add_ucs4 ? 1u : 0u) + (add_bmp ? 1u : 0u);
    if (n_add == 0u) continue;

    if ((size_t)n_sub + n_add > (size_t)UINT16_MAX) {
      ok = false;
      break;
    }
    size_t shift = n_add * 8u;
    if (cmap->length > SIZE_MAX - shift) {
      ok = false;
      break;
    }

    size_t n_new = (size_t)n_sub + n_add;
    cmap_rec_t *recs = (cmap_rec_t *)malloc(n_new * sizeof(*recs));
    if (!recs) {
      ok = false;
      break;
    }
    size_t out_r = 0;
    for (uint16_t r = 0; r < n_sub; r++) {
      const uint8_t *rec = cmap->data + 4u + (size_t)r * 8u;
      uint32_t sub_off = sfnt_be32(rec + 4);
      if ((size_t)sub_off > (size_t)UINT32_MAX - shift) {
        ok = false;
        break;
      }
      recs[out_r++] = (cmap_rec_t){
          .pid = sfnt_be16(rec + 0),
          .eid = sfnt_be16(rec + 2),
          .off = sub_off + (uint32_t)shift,
      };
    }
    if (!ok) {
      free(recs);
      break;
    }
    if (add_bmp) {
      recs[out_r++] = (cmap_rec_t){
          .pid = 3u,
          .eid = 1u,
          .off = u_bmp_off + (uint32_t)shift,
      };
    }
    if (add_ucs4) {
      recs[out_r++] = (cmap_rec_t){
          .pid = 3u,
          .eid = 10u,
          .off = u_full_off + (uint32_t)shift,
      };
    }
    qsort(recs, n_new, sizeof(*recs), cmp_cmap_rec);

    size_t new_len = cmap->length + shift;
    uint8_t *buf = (uint8_t *)malloc(new_len);
    if (!buf) {
      free(recs);
      ok = false;
      break;
    }
    sfnt_put_be16(buf + 0, 0u);
    sfnt_put_be16(buf + 2, (uint16_t)n_new);
    for (size_t r = 0; r < n_new; r++) {
      uint8_t *dst = buf + 4u + r * 8u;
      sfnt_put_be16(dst + 0, recs[r].pid);
      sfnt_put_be16(dst + 2, recs[r].eid);
      sfnt_put_be32(dst + 4, recs[r].off);
    }
    free(recs);
    memcpy(buf + hdr_size + shift, cmap->data + hdr_size, cmap->length - hdr_size);

    if (!sfnt_track_blob(col, buf)) {
      free(buf);
      ok = false;
      break;
    }
    cache[cache_n++] = (cloned_blob_t){cmap->data, cmap->length, buf, new_len};
    if (!sfnt_font_set_table(f, SFNT_TAG('c', 'm', 'a', 'p'), buf, new_len)) {
      ok = false;
      break;
    }
  }

  free(cache);
  return ok;
}

typedef struct {
  const uint8_t *data;
  size_t length;
  uint32_t tag;
  uint32_t offset;
  uint32_t checksum;
} out_chunk_t;

static int cmp_table_tag(const void *a, const void *b) {
  const sfnt_table_ref_t *ta = *(const sfnt_table_ref_t *const *)a;
  const sfnt_table_ref_t *tb = *(const sfnt_table_ref_t *const *)b;
  if (ta->tag < tb->tag) return -1;
  if (ta->tag > tb->tag) return 1;
  return 0;
}

static uint32_t calc_ot_checksum(const uint8_t *data, size_t len, bool is_head) {
  uint32_t sum = 0;
  size_t i = 0;
  for (; i + 4 <= len; i += 4) {
    uint32_t v = (is_head && i == 8) ? 0u : sfnt_be32(data + i);
    sum += v;
  }
  if (i < len) {
    uint8_t tail[4] = {0, 0, 0, 0};
    memcpy(tail, data + i, len - i);
    sum += sfnt_be32(tail);
  }
  return sum;
}

bool sfnt_write_collection(const sfnt_collection_t *col, const char *path) {
  if (!col || col->num_fonts == 0 || !path || !*path) return false;

  bool ok = false;
  out_chunk_t *chunks = NULL;
  const sfnt_table_ref_t ***font_dirs = NULL;
  size_t *font_ntbl = NULL;
  size_t *font_hdr_off = NULL;
  uint8_t *out = NULL;
  char *tmp_path = NULL;
  FILE *fp = NULL;
  size_t n_dirs_alloc = 0;

  /* Collect unique emitted table chunks & sorted directory per font */
  size_t total_refs = 0;
  for (size_t i = 0; i < col->num_fonts; i++) {
    total_refs += col->fonts[i].num_tables;
  }

  chunks = (out_chunk_t *)calloc(total_refs + 1, sizeof(*chunks));
  size_t n_chunks = 0;
  font_dirs = (const sfnt_table_ref_t ***)calloc(col->num_fonts, sizeof(*font_dirs));
  font_ntbl = (size_t *)calloc(col->num_fonts, sizeof(*font_ntbl));
  font_hdr_off = (size_t *)calloc(col->num_fonts, sizeof(*font_hdr_off));
  if (!chunks || !font_dirs || !font_ntbl || !font_hdr_off) goto cleanup;

  /* Compute header sizes first */
  size_t cur_off = 0;
  if (col->is_ttc) {
    /* Always emit TTC v2.0 (header 12 + 4*num_fonts + 12 dsig zeroes) */
    cur_off = 12 + col->num_fonts * 4 + 12;
  }

  for (size_t f = 0; f < col->num_fonts; f++) {
    const sfnt_font_t *sf = &col->fonts[f];
    const sfnt_table_ref_t **dir =
        (const sfnt_table_ref_t **)calloc(sf->num_tables ? sf->num_tables : 1,
                                          sizeof(*dir));
    if (!dir) goto cleanup;
    font_dirs[f] = dir;
    n_dirs_alloc = f + 1;
    size_t cnt = 0;
    for (size_t j = 0; j < sf->num_tables; j++) {
      if (!sf->tables[j].dropped) dir[cnt++] = &sf->tables[j];
    }
    qsort(dir, cnt, sizeof(*dir), cmp_table_tag);
    if (cnt > SFNT_MAX_TABLES) goto cleanup;
    font_ntbl[f] = cnt;
    font_hdr_off[f] = cur_off;
    cur_off += 12 + cnt * 16;
  }

  /* Pad before first table */
  cur_off = (cur_off + 3u) & ~(size_t)3u;
  if (cur_off > UINT32_MAX) goto cleanup;
  uint32_t head_file_off = 0;
  bool has_head = false;

  for (size_t f = 0; f < col->num_fonts; f++) {
    for (size_t j = 0; j < font_ntbl[f]; j++) {
      const sfnt_table_ref_t *t = font_dirs[f][j];
      bool is_head = (t->tag == SFNT_TAG('h', 'e', 'a', 'd'));
      bool found = false;
      for (size_t c = 0; c < n_chunks; c++) {
        bool c_is_head = (chunks[c].tag == SFNT_TAG('h', 'e', 'a', 'd'));
        if (chunks[c].data == t->data && chunks[c].length == t->length && c_is_head == is_head) {
          found = true;
          break;
        }
      }
      if (!found) {
        if (t->length > (size_t)(UINT32_MAX - 4u) ||
            cur_off > (size_t)(UINT32_MAX - 4u) - t->length) {
          goto cleanup;
        }
        if (is_head && !col->is_ttc) {
          head_file_off = (uint32_t)cur_off;
          has_head = true;
        }
        chunks[n_chunks++] = (out_chunk_t){
            .data = t->data,
            .length = t->length,
            .tag = t->tag,
            .offset = (uint32_t)cur_off,
            .checksum = calc_ot_checksum(t->data, t->length, is_head),
        };
        cur_off += (t->length + 3u) & ~(size_t)3u;
      }
    }
  }

  out = (uint8_t *)calloc(1, cur_off);
  if (!out) goto cleanup;

  if (col->is_ttc) {
    sfnt_put_be32(out + 0, SFNT_TAG('t', 't', 'c', 'f'));
    sfnt_put_be16(out + 4, 2);
    sfnt_put_be16(out + 6, 0);
    sfnt_put_be32(out + 8, (uint32_t)col->num_fonts);
    for (size_t f = 0; f < col->num_fonts; f++) {
      sfnt_put_be32(out + 12 + f * 4, (uint32_t)font_hdr_off[f]);
    }
  }

  for (size_t f = 0; f < col->num_fonts; f++) {
    uint8_t *hdr = out + font_hdr_off[f];
    uint16_t nt = (uint16_t)font_ntbl[f];
    uint16_t entry_sel = 0;
    uint16_t max_pow2 = 1;
    uint16_t search_range = 0;
    uint16_t range_shift = 0;
    if (nt > 0) {
      while ((uint32_t)max_pow2 * 2u <= nt) {
        max_pow2 *= 2u;
        entry_sel++;
      }
      search_range = (uint16_t)(max_pow2 * 16u);
      range_shift = (uint16_t)(nt * 16u - search_range);
    }

    sfnt_put_be32(hdr + 0, col->fonts[f].sfnt_version);
    sfnt_put_be16(hdr + 4, nt);
    sfnt_put_be16(hdr + 6, search_range);
    sfnt_put_be16(hdr + 8, entry_sel);
    sfnt_put_be16(hdr + 10, range_shift);

    for (size_t j = 0; j < nt; j++) {
      const sfnt_table_ref_t *t = font_dirs[f][j];
      bool is_head = (t->tag == SFNT_TAG('h', 'e', 'a', 'd'));
      const out_chunk_t *found = NULL;
      for (size_t c = 0; c < n_chunks; c++) {
        bool c_is_head = (chunks[c].tag == SFNT_TAG('h', 'e', 'a', 'd'));
        if (chunks[c].data == t->data && chunks[c].length == t->length && c_is_head == is_head) {
          found = &chunks[c];
          break;
        }
      }
      uint8_t *rec = hdr + 12 + j * 16;
      sfnt_put_be32(rec + 0, t->tag);
      sfnt_put_be32(rec + 4, found->checksum);
      sfnt_put_be32(rec + 8, found->offset);
      sfnt_put_be32(rec + 12, (uint32_t)found->length);
    }
  }

  for (size_t c = 0; c < n_chunks; c++) {
    if (chunks[c].length > 0 && chunks[c].data) {
      memcpy(out + chunks[c].offset, chunks[c].data, chunks[c].length);
    }
  }

  if (!col->is_ttc && has_head && head_file_off + 12 <= cur_off) {
    sfnt_put_be32(out + head_file_off + 8, 0);
    uint32_t total = calc_ot_checksum(out, cur_off, false);
    sfnt_put_be32(out + head_file_off + 8, 0xB1B0AFBAu - total);
  }

  /* Atomic write via sibling temp file + fchmod + rename */
  size_t path_len = strlen(path);
  tmp_path = (char *)malloc(path_len + 16u);
  if (!tmp_path) goto cleanup;
  snprintf(tmp_path, path_len + 16u, "%s.tmp.XXXXXX", path);
  int fd = mkstemp(tmp_path);
  if (fd < 0) {
    free(tmp_path);
    tmp_path = NULL;
    goto cleanup;
  }
  (void)fchmod(fd, 0644);
  fp = fdopen(fd, "wb");
  if (!fp) {
    close(fd);
    goto cleanup;
  }
  if (fwrite(out, 1, cur_off, fp) != cur_off || fflush(fp) != 0) goto cleanup;
  if (fclose(fp) != 0) {
    fp = NULL;
    goto cleanup;
  }
  fp = NULL;
  if (rename(tmp_path, path) != 0) goto cleanup;
  free(tmp_path);
  tmp_path = NULL;
  ok = true;

cleanup:
  if (fp) fclose(fp);
  if (tmp_path) {
    unlink(tmp_path);
    free(tmp_path);
  }
  free(out);
  if (font_dirs) {
    for (size_t k = 0; k < n_dirs_alloc; k++) free(font_dirs[k]);
    free(font_dirs);
  }
  free(font_ntbl);
  free(font_hdr_off);
  free(chunks);
  return ok;
}
