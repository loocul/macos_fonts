/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "backend_glyf.h"
#include "backend_varc.h"
#include "hvgl.h"
#include "ot_var.h"
#include "sfnt.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(expr)                                                           \
  do {                                                                        \
    if (!(expr)) {                                                            \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);         \
      abort();                                                                \
    }                                                                         \
  } while (0)

typedef struct {
  uint8_t *data;
  size_t len;
  size_t cap;
} mem_buf_t;

static void mb_reserve(mem_buf_t *b, size_t extra) {
  if (b->len + extra <= b->cap) return;
  size_t nc = b->cap ? b->cap * 2u : 512u;
  while (nc < b->len + extra) nc *= 2u;
  uint8_t *p = (uint8_t *)realloc(b->data, nc);
  CHECK(p != NULL);
  b->data = p;
  b->cap = nc;
}

static void mb_u8(mem_buf_t *b, uint8_t v) {
  mb_reserve(b, 1);
  b->data[b->len++] = v;
}

static void mb_le16(mem_buf_t *b, uint16_t v) {
  mb_reserve(b, 2);
  b->data[b->len++] = (uint8_t)v;
  b->data[b->len++] = (uint8_t)(v >> 8);
}

static void mb_le32(mem_buf_t *b, uint32_t v) {
  mb_reserve(b, 4);
  b->data[b->len++] = (uint8_t)v;
  b->data[b->len++] = (uint8_t)(v >> 8);
  b->data[b->len++] = (uint8_t)(v >> 16);
  b->data[b->len++] = (uint8_t)(v >> 24);
}

static void mb_f32le(mem_buf_t *b, float v) {
  uint32_t u = 0;
  memcpy(&u, &v, sizeof(u));
  mb_le32(b, u);
}

static void mb_f64le(mem_buf_t *b, double v) {
  uint64_t u = 0;
  memcpy(&u, &v, sizeof(u));
  mb_le32(b, (uint32_t)u);
  mb_le32(b, (uint32_t)(u >> 32));
}

static void mb_patch_le32(mem_buf_t *b, size_t off, uint32_t v) {
  b->data[off + 0] = (uint8_t)v;
  b->data[off + 1] = (uint8_t)(v >> 8);
  b->data[off + 2] = (uint8_t)(v >> 16);
  b->data[off + 3] = (uint8_t)(v >> 24);
}

static void build_shape_record(mem_buf_t *out, uint16_t n_ax, const double base_pts[3][4],
                               const double ext_neg[3][4], const double ext_pos[3][4]) {
  mb_le16(out, 0);    /* flags: shape */
  mb_le16(out, n_ax); /* n_ax */
  mb_le16(out, 1);    /* n_cnt */
  mb_le16(out, 3);    /* n_pts */
  mb_le16(out, 3);    /* contour_counts[0] */
  mb_u8(out, 1);      /* blend_type 1 */
  mb_u8(out, 1);      /* blend_type 1 */
  mb_u8(out, 1);      /* blend_type 1 */
  while (out->len & 7u) mb_u8(out, 0);
  for (int i = 0; i < 3; i++) {
    for (int k = 0; k < 4; k++) mb_f64le(out, base_pts[i][k]);
  }
  if (n_ax > 0) {
    for (int i = 0; i < 3; i++) {
      for (int k = 0; k < 4; k++) mb_f64le(out, ext_neg[i][k]);
    }
    for (int i = 0; i < 3; i++) {
      for (int k = 0; k < 4; k++) mb_f64le(out, ext_pos[i][k]);
    }
  }
  if (out->len & 1u) mb_u8(out, 0);
}

/* Construct a valid 2-glyph single-TTF with fvar(1 axis) + hvgl(part0=shape, part1=comp) + hvpm(0->1, 1->0) */
static void build_synthetic_font(mem_buf_t *sfnt_out) {
  /* Build hvgl with 2 parts:
     part 0: shape (triangle with 1 axis)
     part 1: composite (n_ax=1, n_sub=1 -> part 0, with ext_tr + ext_rot screw motion) */
  mem_buf_t shape = {0};
  const double base[3][4] = {
      {100, 0, 100, 0},
      {500, 0, 500, 0},
      {300, 600, 300, 600},
  };
  const double neg[3][4] = {
      {-20, 0, -20, 0},
      {20, 0, 20, 0},
      {0, -40, 0, -40},
  };
  const double pos[3][4] = {
      {-10, 0, -10, 0},
      {40, 0, 40, 0},
      {0, 60, 0, 60},
  };
  build_shape_record(&shape, 1, base, neg, pos);

  mem_buf_t comp = {0};
  /* Header: 36 bytes (words 0..17) */
  mb_le16(&comp, 1); /* flags: composite */
  mb_le16(&comp, 1); /* n_ax */
  mb_le16(&comp, 1); /* n_sub */
  mb_le16(&comp, 2); /* n_all_sub */
  mb_le16(&comp, 2); /* n_all_ax */
  mb_le16(&comp, 2); /* max_ext */
  mb_le16(&comp, 0); /* n_def_ax */
  mb_le16(&comp, 1); /* n_ext_ax (for +1 axis -> child axis 0 = +1) */
  mb_le16(&comp, 1); /* n_def_tr */
  mb_le16(&comp, 0); /* n_def_rot */
  mb_le16(&comp, 1); /* n_ext_tr */
  mb_le16(&comp, 1); /* n_ext_rot */

  /* Layout word offsets (36 bytes = 9 words) */
  size_t o_sub_w = 9;    /* 1 * 8B = 8B -> 2 words */
  size_t o_axidx_w = 11; /* row_offsets(3*2=6B) + ext_ax_idx(2B) = 8B -> 2 words */
  size_t o_defax_w = 13; /* 0B */
  size_t o_extax_w = 13; /* 1 * 4B = 4B -> 1 word */
  size_t o_tr_w = 14;    /* def_tr(8B) + ext_tr(8B) + ext_tr_keys(4B) + def_tr_keys(2B) = 22B -> 6 words */
  size_t o_rot_w = 20;   /* ext_rot(4B) + ext_rot_keys(4B) = 8B -> 2 words */
  mb_le16(&comp, (uint16_t)o_sub_w);
  mb_le16(&comp, (uint16_t)o_axidx_w);
  mb_le16(&comp, (uint16_t)o_defax_w);
  mb_le16(&comp, (uint16_t)o_extax_w);
  mb_le16(&comp, (uint16_t)o_tr_w);
  mb_le16(&comp, (uint16_t)o_rot_w);

  /* subparts: part_idx=0, tsub=0, tax=0 */
  mb_le32(&comp, 0);
  mb_le16(&comp, 0);
  mb_le16(&comp, 0);

  /* axis indices CSR: two_ax=2 -> 3 offsets: [0, 0, 1], ext_ax_idx=[0] */
  mb_le16(&comp, 0);
  mb_le16(&comp, 0);
  mb_le16(&comp, 1);
  mb_le16(&comp, 0);

  /* ext_ax_val: 1.0f */
  mb_f32le(&comp, 1.0f);

  /* tr: def_tr(50, 0), ext_tr(20, 10), ext_tr_keys(sub=0, ext=1), def_tr_keys(sub=0) */
  mb_f32le(&comp, 50.0f);
  mb_f32le(&comp, 0.0f);
  mb_f32le(&comp, 20.0f);
  mb_f32le(&comp, 10.0f);
  mb_le16(&comp, 0);
  mb_le16(&comp, 1);
  mb_le16(&comp, 0);
  mb_le16(&comp, 0); /* align to word 20 */

  /* rot: ext_rot(0.25 rad), ext_rot_keys(sub=0, ext=1) */
  mb_f32le(&comp, 0.25f);
  mb_le16(&comp, 0);
  mb_le16(&comp, 1);

  /* hvgl container */
  mem_buf_t hvgl = {0};
  mb_le16(&hvgl, 3);  /* major */
  mb_le16(&hvgl, 1);  /* minor */
  mb_le32(&hvgl, 0);  /* flags */
  mb_le32(&hvgl, 2);  /* part_count */
  mb_le32(&hvgl, 24); /* part_table_offset */
  mb_le32(&hvgl, 2);  /* glyph_count */
  mb_le32(&hvgl, 0);
  uint32_t tbl_min = 12u;
  uint32_t p0_off = tbl_min;
  uint32_t p1_off = p0_off + (uint32_t)shape.len;
  uint32_t p2_off = p1_off + (uint32_t)comp.len;
  mb_le32(&hvgl, p0_off);
  mb_le32(&hvgl, p1_off);
  mb_le32(&hvgl, p2_off);
  mb_reserve(&hvgl, shape.len + comp.len);
  memcpy(hvgl.data + hvgl.len, shape.data, shape.len);
  hvgl.len += shape.len;
  memcpy(hvgl.data + hvgl.len, comp.data, comp.len);
  hvgl.len += comp.len;

  /* hvpm swapping gid 0 -> part 1 (composite), gid 1 -> part 0 (shape) */
  mem_buf_t hvpm = {0};
  mb_le16(&hvpm, 1);  /* version */
  mb_le16(&hvpm, 0);
  mb_le32(&hvpm, 8);  /* map_off */
  mb_le32(&hvpm, 2);  /* range_count */
  mb_le32(&hvpm, 0); mb_le32(&hvpm, 0); mb_le32(&hvpm, 1);
  mb_le32(&hvpm, 1); mb_le32(&hvpm, 1); mb_le32(&hvpm, 0);

  /* Minimal fvar (1 axis 'wght' 100..400..900) */
  uint8_t fvar[36] = {0};
  sfnt_put_be32(fvar + 0, 0x00010000);
  sfnt_put_be16(fvar + 4, 16); /* axisOffset */
  sfnt_put_be16(fvar + 6, 2);
  sfnt_put_be16(fvar + 8, 1);  /* axisCount */
  sfnt_put_be16(fvar + 10, 20); /* axisSize */
  sfnt_put_be32(fvar + 16, SFNT_TAG('w', 'g', 'h', 't'));
  sfnt_put_be32(fvar + 20, 100 << 16);
  sfnt_put_be32(fvar + 24, 400 << 16);
  sfnt_put_be32(fvar + 28, 900 << 16);

  uint8_t head[54] = {0};
  sfnt_put_be32(head + 0, 0x00010000);
  sfnt_put_be32(head + 12, 0x5F0F3CF5);
  sfnt_put_be16(head + 18, 1000);

  uint8_t hhea[36] = {0};
  sfnt_put_be32(hhea + 0, 0x00010000);
  sfnt_put_be16(hhea + 4, 800);
  sfnt_put_be16(hhea + 6, (uint16_t)-200);
  sfnt_put_be16(hhea + 34, 2);

  uint8_t hmtx[8] = {0};
  sfnt_put_be16(hmtx + 0, 700);
  sfnt_put_be16(hmtx + 2, 100);
  sfnt_put_be16(hmtx + 4, 700);
  sfnt_put_be16(hmtx + 6, 100);

  uint8_t maxp[32] = {0};
  sfnt_put_be32(maxp + 0, 0x00010000);
  sfnt_put_be16(maxp + 4, 2);

  struct {
    uint32_t tag;
    const uint8_t *data;
    size_t len;
  } tbls[7] = {
      {SFNT_TAG('f', 'v', 'a', 'r'), fvar, sizeof(fvar)},
      {SFNT_TAG('h', 'e', 'a', 'd'), head, sizeof(head)},
      {SFNT_TAG('h', 'h', 'e', 'a'), hhea, sizeof(hhea)},
      {SFNT_TAG('h', 'm', 't', 'x'), hmtx, sizeof(hmtx)},
      {SFNT_TAG('h', 'v', 'g', 'l'), hvgl.data, hvgl.len},
      {SFNT_TAG('h', 'v', 'p', 'm'), hvpm.data, hvpm.len},
      {SFNT_TAG('m', 'a', 'x', 'p'), maxp, sizeof(maxp)},
  };

  size_t off = 12 + 7 * 16;
  mb_reserve(sfnt_out, off);
  sfnt_put_be32(sfnt_out->data + 0, 0x00010000);
  sfnt_put_be16(sfnt_out->data + 4, 7);
  sfnt_put_be16(sfnt_out->data + 6, 64);
  sfnt_put_be16(sfnt_out->data + 8, 2);
  sfnt_put_be16(sfnt_out->data + 10, 48);
  sfnt_out->len = off;

  for (int i = 0; i < 7; i++) {
    size_t dir = 12 + (size_t)i * 16;
    sfnt_put_be32(sfnt_out->data + dir + 0, tbls[i].tag);
    sfnt_put_be32(sfnt_out->data + dir + 4, 0);
    sfnt_put_be32(sfnt_out->data + dir + 8, (uint32_t)sfnt_out->len);
    sfnt_put_be32(sfnt_out->data + dir + 12, (uint32_t)tbls[i].len);
    mb_reserve(sfnt_out, tbls[i].len + 4);
    memcpy(sfnt_out->data + sfnt_out->len, tbls[i].data, tbls[i].len);
    sfnt_out->len += tbls[i].len;
    while (sfnt_out->len & 3u) mb_u8(sfnt_out, 0);
  }

  free(shape.data);
  free(comp.data);
  free(hvgl.data);
  free(hvpm.data);
}

static void test_synthetic_end_to_end(void) {
  mem_buf_t raw = {0};
  build_synthetic_font(&raw);

  /* 1. Test glyf+gvar compilation on single-TTF + hvpm */
  sfnt_collection_t col_g;
  CHECK(sfnt_load_memory(raw.data, raw.len, &col_g));
  const sfnt_table_ref_t *hvgl_t = sfnt_find_table(&col_g.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
  const sfnt_table_ref_t *hvpm_t = sfnt_find_table(&col_g.fonts[0], SFNT_TAG('h', 'v', 'p', 'm'));
  CHECK(hvgl_t && hvpm_t);

  hvgl_font_t hf;
  CHECK(hvgl_open(hvgl_t->data, hvgl_t->length, hvpm_t->data, hvpm_t->length, &hf));
  CHECK(hvgl_glyph_to_part(&hf, 0) == 1);
  CHECK(hvgl_glyph_to_part(&hf, 1) == 0);
  CHECK(hvgl_validate_dag(&hf));

  glyf_compile_opts_t gopts = {.gvar_tol = 1.0, .glyph_limit = 0};
  glyf_compile_stats_t gst;
  CHECK(compile_hvgl_to_glyf(&col_g, &hf, &gopts, &gst));
  CHECK(gst.compiled_glyphs == 2 && gst.non_empty_glyphs == 2);

  char tmp_glyf[] = "/tmp/hvgl2ot_syn_glyf_XXXXXX";
  int fd1 = mkstemp(tmp_glyf);
  CHECK(fd1 >= 0);
  close(fd1);
  CHECK(sfnt_write_collection(&col_g, tmp_glyf));

  sfnt_collection_t reloaded_g;
  CHECK(sfnt_load_file(tmp_glyf, &reloaded_g));
  CHECK(sfnt_find_table(&reloaded_g.fonts[0], SFNT_TAG('g', 'l', 'y', 'f')) != NULL);
  CHECK(sfnt_find_table(&reloaded_g.fonts[0], SFNT_TAG('g', 'v', 'a', 'r')) != NULL);
  CHECK(sfnt_find_table(&reloaded_g.fonts[0], SFNT_TAG('h', 'v', 'g', 'l')) == NULL);
  sfnt_free(&reloaded_g);
  unlink(tmp_glyf);
  hvgl_close(&hf);
  sfnt_free(&col_g);

  /* 2. Test VARC compilation on single-TTF + hvpm + composite head bbox */
  sfnt_collection_t col_v;
  CHECK(sfnt_load_memory(raw.data, raw.len, &col_v));
  hvgl_t = sfnt_find_table(&col_v.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
  hvpm_t = sfnt_find_table(&col_v.fonts[0], SFNT_TAG('h', 'v', 'p', 'm'));
  CHECK(hvgl_open(hvgl_t->data, hvgl_t->length, hvpm_t->data, hvpm_t->length, &hf));

  varc_compile_opts_t vopts = {.varc_tol = 1.0, .glyph_limit = 0};
  varc_compile_stats_t vst;
  CHECK(compile_hvgl_to_varc(&col_v, &hf, &vopts, &vst));
  CHECK(vst.composite_glyphs == 1 && vst.shape_glyphs == 1);
  CHECK(vst.total_var_components == 1);
  const sfnt_table_ref_t *head_t = sfnt_find_table(&col_v.fonts[0], SFNT_TAG('h', 'e', 'a', 'd'));
  CHECK(head_t && head_t->length >= 54);
  int16_t h_xmax = sfnt_be16s(head_t->data + 40);
  CHECK(h_xmax >= 545); /* includes composite def_tr +50 on xMax=500 */

  char tmp_varc[] = "/tmp/hvgl2ot_syn_varc_XXXXXX";
  int fd2 = mkstemp(tmp_varc);
  CHECK(fd2 >= 0);
  close(fd2);
  CHECK(sfnt_write_collection(&col_v, tmp_varc));

  sfnt_collection_t reloaded_v;
  CHECK(sfnt_load_file(tmp_varc, &reloaded_v));
  CHECK(sfnt_find_table(&reloaded_v.fonts[0], SFNT_TAG('V', 'A', 'R', 'C')) != NULL);
  sfnt_free(&reloaded_v);
  unlink(tmp_varc);
  hvgl_close(&hf);
  sfnt_free(&col_v);

  /* 3. Regression for P1-3: VARC --glyph-limit=1 must still emit referenced dependency glyph 1 */
  sfnt_collection_t col_lim;
  CHECK(sfnt_load_memory(raw.data, raw.len, &col_lim));
  hvgl_t = sfnt_find_table(&col_lim.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
  hvpm_t = sfnt_find_table(&col_lim.fonts[0], SFNT_TAG('h', 'v', 'p', 'm'));
  CHECK(hvgl_open(hvgl_t->data, hvgl_t->length, hvpm_t->data, hvpm_t->length, &hf));
  varc_compile_opts_t vopts_lim = {.varc_tol = 1.0, .glyph_limit = 1};
  varc_compile_stats_t vst_lim;
  CHECK(compile_hvgl_to_varc(&col_lim, &hf, &vopts_lim, &vst_lim));
  CHECK(vst_lim.composite_glyphs == 1 && vst_lim.shape_glyphs == 1);
  const sfnt_table_ref_t *loca_lim = sfnt_find_table(&col_lim.fonts[0], SFNT_TAG('l', 'o', 'c', 'a'));
  CHECK(loca_lim && loca_lim->length >= 12);
  uint32_t g1_off = sfnt_be32(loca_lim->data + 4);
  uint32_t g1_end = sfnt_be32(loca_lim->data + 8);
  CHECK(g1_end > g1_off); /* dependency glyph 1 has non-empty glyf payload! */

  /* Sanity-check sfnt_set_table_shared add + replace atomicity */
  uint8_t *b1 = (uint8_t *)malloc(4);
  uint8_t *b2 = (uint8_t *)malloc(4);
  CHECK(b1 && b2);
  memset(b1, 0xAA, 4);
  memset(b2, 0xBB, 4);
  CHECK(sfnt_set_table_shared(&col_lim, SFNT_TAG('T', 'E', 'S', 'T'), b1, 4));
  CHECK(sfnt_set_table_shared(&col_lim, SFNT_TAG('T', 'E', 'S', 'T'), b2, 4));
  const sfnt_table_ref_t *tst = sfnt_find_table(&col_lim.fonts[0], SFNT_TAG('T', 'E', 'S', 'T'));
  CHECK(tst && tst->data == b2 && tst->length == 4);
  sfnt_free(&col_lim);

  hvgl_close(&hf);
  free(raw.data);
  printf("PASS synthetic_end_to_end\n");
}

static void test_security_rejections(void) {
  /* 1. C7: uint32 wraparounds in hvgl_open (part_count = UINT32_MAX, map_off = 0xFFFFFFFD) */
  uint8_t bad_hvgl[32] = {0};
  bad_hvgl[0] = 3; bad_hvgl[2] = 1;
  bad_hvgl[8] = 0xFF; bad_hvgl[9] = 0xFF; bad_hvgl[10] = 0xFF; bad_hvgl[11] = 0xFF;
  bad_hvgl[12] = 24;
  hvgl_font_t hf;
  CHECK(!hvgl_open(bad_hvgl, sizeof(bad_hvgl), NULL, 0, &hf));

  uint8_t ok_hvgl[32] = {0};
  ok_hvgl[0] = 3; ok_hvgl[2] = 1;
  ok_hvgl[8] = 1; ok_hvgl[12] = 24; ok_hvgl[16] = 1;
  uint8_t bad_hvpm[16] = {0};
  bad_hvpm[0] = 1;
  bad_hvpm[4] = 0xFD; bad_hvpm[5] = 0xFF; bad_hvpm[6] = 0xFF; bad_hvpm[7] = 0xFF;
  CHECK(!hvgl_open(ok_hvgl, sizeof(ok_hvgl), bad_hvpm, sizeof(bad_hvpm), &hf));

  /* 2. C4: Cyclic composite A -> B -> A must be rejected cleanly without stack overflow */
  mem_buf_t cyc = {0};
  mb_le16(&cyc, 3); mb_le16(&cyc, 1);
  mb_le32(&cyc, 0); mb_le32(&cyc, 2);
  mb_le32(&cyc, 24); mb_le32(&cyc, 2);
  mb_le32(&cyc, 0);
  size_t o0_pos = cyc.len; mb_le32(&cyc, 0);
  size_t o1_pos = cyc.len; mb_le32(&cyc, 0);
  size_t o2_pos = cyc.len; mb_le32(&cyc, 0);
  for (uint32_t p = 0; p < 2; p++) {
    mb_patch_le32(&cyc, (p == 0 ? o0_pos : o1_pos), (uint32_t)(cyc.len - 24u));
    mb_le16(&cyc, 1); mb_le16(&cyc, 0); mb_le16(&cyc, 1);
    mb_le16(&cyc, 4); mb_le16(&cyc, 0); mb_le16(&cyc, 0);
    mb_le16(&cyc, 0); mb_le16(&cyc, 0); mb_le16(&cyc, 0);
    mb_le16(&cyc, 0); mb_le16(&cyc, 0); mb_le16(&cyc, 0);
    mb_le16(&cyc, 9); mb_le16(&cyc, 11); mb_le16(&cyc, 12);
    mb_le16(&cyc, 12); mb_le16(&cyc, 12); mb_le16(&cyc, 12);
    mb_le32(&cyc, p == 0 ? 1u : 0u);
    mb_le16(&cyc, 0); mb_le16(&cyc, 0);
    mb_le16(&cyc, 0); mb_le16(&cyc, 0); /* row_offsets[0] + pad */
  }
  mb_patch_le32(&cyc, o2_pos, (uint32_t)(cyc.len - 24u));
  CHECK(hvgl_open(cyc.data, cyc.len, NULL, 0, &hf));
  CHECK(!hvgl_validate_dag(&hf));
  hvgl_eval_ws_t ws;
  hvgl_outline_t ol;
  hvgl_ws_init(&ws);
  hvgl_outline_init(&ol);
  CHECK(!hvgl_eval_part(&hf, 0, NULL, 0, &ws, &ol));
  hvgl_ws_free(&ws);
  hvgl_outline_free(&ol);
  hvgl_close(&hf);

  /* 3. C1: OOB composite def_tr key (sk >= rem_sub) rejected by hvgl_get_part */
  size_t rec0 = 24u + 12u;
  /* Patch def_tr=1, tr_word=12 (before rot), and append key=99 at end of record 0 */
  cyc.data[rec0 + 16] = 1;
  CHECK(hvgl_open(cyc.data, cyc.len, NULL, 0, &hf));
  CHECK(hvgl_get_part(&hf, 0) == NULL);
  hvgl_close(&hf);
  free(cyc.data);

  /* 4. M1: Single-TTF sfnt_write_collection without 'head' must not corrupt SFNT header */
  uint8_t dummy_tbl[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  sfnt_collection_t col;
  memset(&col, 0, sizeof(col));
  col.num_fonts = 1;
  col.fonts = (sfnt_font_t *)calloc(1, sizeof(sfnt_font_t));
  CHECK(col.fonts != NULL);
  col.fonts[0].sfnt_version = 0x00010000;
  col.fonts[0].num_tables = 1;
  col.fonts[0].cap_tables = 1;
  col.fonts[0].tables = (sfnt_table_ref_t *)calloc(1, sizeof(sfnt_table_ref_t));
  col.fonts[0].tables[0].tag = SFNT_TAG('n', 'a', 'm', 'e');
  col.fonts[0].tables[0].data = dummy_tbl;
  col.fonts[0].tables[0].length = sizeof(dummy_tbl);

  char tmp_nohead[] = "/tmp/hvgl2ot_nohead_XXXXXX";
  int fd3 = mkstemp(tmp_nohead);
  CHECK(fd3 >= 0);
  close(fd3);
  CHECK(sfnt_write_collection(&col, tmp_nohead));
  sfnt_free(&col);

  sfnt_collection_t col_nh;
  CHECK(sfnt_load_file(tmp_nohead, &col_nh));
  CHECK(sfnt_be16(col_nh.raw + 6) == 16); /* searchRange */
  CHECK(sfnt_be16(col_nh.raw + 8) == 0);  /* entrySelector intact! */
  CHECK(sfnt_be16(col_nh.raw + 10) == 0); /* rangeShift intact! */
  sfnt_free(&col_nh);
  unlink(tmp_nohead);

  /* 5. C6: Truncated SFNT rejected cleanly */
  uint8_t tiny[10] = {0};
  CHECK(!sfnt_load_memory(tiny, sizeof(tiny), &col));

  printf("PASS security_rejections\n");
}

static void test_glyph_count_validation(void) {
  mem_buf_t raw = {0};
  build_synthetic_font(&raw);

  for (int variant = 0; variant < 2; variant++) {
    sfnt_collection_t col;
    CHECK(sfnt_load_memory(raw.data, raw.len, &col));
    const sfnt_table_ref_t *hvgl_t =
        sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
    const sfnt_table_ref_t *hvpm_t =
        sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'p', 'm'));
    CHECK(hvgl_t && hvpm_t);

    hvgl_font_t hf;
    CHECK(hvgl_open(hvgl_t->data, hvgl_t->length, hvpm_t->data, hvpm_t->length, &hf));

    const sfnt_table_ref_t *maxp = sfnt_find_table(&col.fonts[0], SFNT_TAG('m', 'a', 'x', 'p'));
    CHECK(maxp && maxp->length >= 6);
    uint8_t *maxp_data = (uint8_t *)maxp->data;
    maxp_data[4] = 0;
    maxp_data[5] = 1;

    if (variant == 0) {
      glyf_compile_opts_t opts = {.gvar_tol = 1.0, .glyph_limit = 0};
      glyf_compile_stats_t st;
      CHECK(!compile_hvgl_to_glyf(&col, &hf, &opts, &st));
    } else {
      varc_compile_opts_t opts = {.varc_tol = 1.0, .glyph_limit = 0};
      varc_compile_stats_t st;
      CHECK(!compile_hvgl_to_varc(&col, &hf, &opts, &st));
    }
    hvgl_close(&hf);
    sfnt_free(&col);
  }
  free(raw.data);
  printf("PASS glyph_count_validation\n");
}

static void test_audit_regressions(void) {
  hvgl_font_t hf;

  /* 1. hvgl_open zeroes out on failure even if previously dirty */
  memset(&hf, 0xAA, sizeof(hf));
  uint8_t bad_hdr[32] = {0};
  CHECK(!hvgl_open(bad_hdr, sizeof(bad_hdr), NULL, 0, &hf));
  CHECK(hf.data == NULL && hf.cached_parts == NULL && hf.part_count == 0);

  /* Also test hvpm failure zeroes out */
  uint8_t ok_hvgl[32] = {0};
  ok_hvgl[0] = 3; ok_hvgl[2] = 1;
  ok_hvgl[8] = 1; ok_hvgl[12] = 24; ok_hvgl[16] = 1;
  ok_hvgl[24] = 8; ok_hvgl[28] = 8;
  uint8_t bad_hvpm[12] = {2, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0};
  memset(&hf, 0x55, sizeof(hf));
  CHECK(!hvgl_open(ok_hvgl, sizeof(ok_hvgl), bad_hvpm, sizeof(bad_hvpm), &hf));
  CHECK(hf.data == NULL && hf.part_table == NULL && hf.hvpm_ranges_le == NULL);

  /* 2. sz == 2 part treated as empty (RE 2.1) */
  mem_buf_t small_p = {0};
  mb_le16(&small_p, 3); mb_le16(&small_p, 1);
  mb_le32(&small_p, 0); mb_le32(&small_p, 1);
  mb_le32(&small_p, 24); mb_le32(&small_p, 1);
  mb_le32(&small_p, 0);
  mb_le32(&small_p, 8);
  mb_le32(&small_p, 10);
  mb_le16(&small_p, 0); /* 2-byte part */
  CHECK(hvgl_open(small_p.data, small_p.len, NULL, 0, &hf));
  const hvgl_part_t *ep = hvgl_get_part(&hf, 0);
  CHECK(ep != NULL && ep->is_empty);
  hvgl_close(&hf);
  free(small_p.data);

  /* 3. Shape with trailing extra bytes (end != sz) rejected (RE 2.3) */
  mem_buf_t sh_extra = {0};
  const double tri[3][4] = {{0, 0, 0, 0}, {100, 0, 100, 0}, {50, 100, 50, 100}};
  build_shape_record(&sh_extra, 0, tri, NULL, NULL);
  mb_le16(&sh_extra, 0); /* 2 extra trailing bytes */
  mem_buf_t hv_extra = {0};
  mb_le16(&hv_extra, 3); mb_le16(&hv_extra, 1);
  mb_le32(&hv_extra, 0); mb_le32(&hv_extra, 1);
  mb_le32(&hv_extra, 24); mb_le32(&hv_extra, 1);
  mb_le32(&hv_extra, 0);
  mb_le32(&hv_extra, 8);
  mb_le32(&hv_extra, 8u + (uint32_t)sh_extra.len);
  mb_reserve(&hv_extra, sh_extra.len);
  memcpy(hv_extra.data + hv_extra.len, sh_extra.data, sh_extra.len);
  hv_extra.len += sh_extra.len;
  CHECK(hvgl_open(hv_extra.data, hv_extra.len, NULL, 0, &hf));
  CHECK(hvgl_get_part(&hf, 0) == NULL);
  hvgl_close(&hf);
  free(sh_extra.data);
  free(hv_extra.data);

  /* 4. Depth guard: chain of 50 parts (max_depth = 49, 50 levels) accepted;
        chain of 51 parts (max_depth = 50, 51 levels) rejected. */
  for (int chain_len = 50; chain_len <= 51; chain_len++) {
    mem_buf_t ch = {0};
    mb_le16(&ch, 3); mb_le16(&ch, 1);
    mb_le32(&ch, 0); mb_le32(&ch, (uint32_t)chain_len);
    mb_le32(&ch, 24); mb_le32(&ch, 1);
    mb_le32(&ch, 0);
    size_t off_pos = ch.len;
    for (int i = 0; i <= chain_len; i++) mb_le32(&ch, 0);
    for (int i = 0; i < chain_len; i++) {
      mb_patch_le32(&ch, off_pos + (size_t)i * 4u, (uint32_t)(ch.len - 24u));
      if (i == chain_len - 1) {
        /* Leaf empty shape */
        mb_le16(&ch, 0); mb_le16(&ch, 0); mb_le16(&ch, 0); mb_le16(&ch, 0);
      } else {
        uint16_t n_all_sub = (uint16_t)(chain_len - i);
        mb_le16(&ch, 1); mb_le16(&ch, 0); mb_le16(&ch, 1);
        mb_le16(&ch, n_all_sub); mb_le16(&ch, 1); mb_le16(&ch, 0);
        mb_le16(&ch, 0); mb_le16(&ch, 0); mb_le16(&ch, 0);
        mb_le16(&ch, 0); mb_le16(&ch, 0); mb_le16(&ch, 0);
        mb_le16(&ch, 9); mb_le16(&ch, 11); mb_le16(&ch, 12);
        mb_le16(&ch, 12); mb_le16(&ch, 12); mb_le16(&ch, 12);
        mb_le32(&ch, (uint32_t)(i + 1));
        mb_le16(&ch, 0); mb_le16(&ch, 0);
        mb_le16(&ch, 0); mb_le16(&ch, 0);
      }
    }
    mb_patch_le32(&ch, off_pos + (size_t)chain_len * 4u, (uint32_t)(ch.len - 24u));
    CHECK(hvgl_open(ch.data, ch.len, NULL, 0, &hf));
    bool ok = hvgl_validate_dag(&hf);
    CHECK(chain_len == 50 ? ok : !ok);
    hvgl_close(&hf);
    free(ch.data);
  }

  /* 5. Unmapped gid in hvpm returns UINT32_MAX and compiles as empty glyph */
  {
    mem_buf_t raw = {0};
    build_synthetic_font(&raw);
    sfnt_collection_t col;
    CHECK(sfnt_load_memory(raw.data, raw.len, &col));
    const sfnt_table_ref_t *ht = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
    /* hvpm only maps gid 1 -> part 0; gid 0 is unmapped */
    mem_buf_t hvpm1 = {0};
    mb_le16(&hvpm1, 1); mb_le16(&hvpm1, 0); mb_le32(&hvpm1, 8);
    mb_le32(&hvpm1, 1);
    mb_le32(&hvpm1, 1); mb_le32(&hvpm1, 1); mb_le32(&hvpm1, 0);
    CHECK(hvgl_open(ht->data, ht->length, hvpm1.data, hvpm1.len, &hf));
    CHECK(hvgl_glyph_to_part(&hf, 0) == UINT32_MAX);
    CHECK(hvgl_glyph_to_part(&hf, 1) == 0);
    CHECK(hvgl_glyph_to_part(&hf, 2) == UINT32_MAX);

    glyf_compile_opts_t gopts = {.gvar_tol = 1.0, .glyph_limit = 0};
    glyf_compile_stats_t gst;
    CHECK(compile_hvgl_to_glyf(&col, &hf, &gopts, &gst));
    CHECK(gst.non_empty_glyphs == 1);
    hvgl_close(&hf);
    sfnt_free(&col);

    CHECK(sfnt_load_memory(raw.data, raw.len, &col));
    ht = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
    CHECK(hvgl_open(ht->data, ht->length, hvpm1.data, hvpm1.len, &hf));
    varc_compile_opts_t vopts = {.varc_tol = 1.0, .glyph_limit = 0};
    varc_compile_stats_t vst;
    CHECK(compile_hvgl_to_varc(&col, &hf, &vopts, &vst));
    CHECK(vst.shape_glyphs == 1 && vst.composite_glyphs == 0);
    hvgl_close(&hf);
    sfnt_free(&col);
    free(hvpm1.data);
    free(raw.data);
  }

  /* 6. BlendType 2-only shape generates 2D cross-term tuples in VARC gvar */
  {
    mem_buf_t sh2 = {0};
    mb_le16(&sh2, 0); /* shape */
    mb_le16(&sh2, 2); /* 2 axes */
    mb_le16(&sh2, 1); /* 1 contour */
    mb_le16(&sh2, 3); /* 3 pts */
    mb_le16(&sh2, 3);
    mb_u8(&sh2, 2); mb_u8(&sh2, 2); mb_u8(&sh2, 2); /* BlendType 2 only */
    while (sh2.len & 7u) mb_u8(&sh2, 0);
    const double base[3][4] = {
        {0, 0, 0, 0},
        {200, 0, 400, 0},
        {200, 400, 200, 400},
    };
    const double zero[3][4] = {{0}};
    const double pos0[3][4] = {
        {0, 0, 0, 0},
        {0, 200, 0, 200},
        {0, 0, 0, 0},
    };
    const double pos1[3][4] = {
        {0, 0, 0, 0},
        {100, 0, 0, 0},
        {0, 0, 0, 0},
    };
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) mb_f64le(&sh2, base[i][k]);
    /* ext 0 (-a0), ext 1 (+a0), ext 2 (-a1), ext 3 (+a1) */
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) mb_f64le(&sh2, zero[i][k]);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) mb_f64le(&sh2, pos0[i][k]);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) mb_f64le(&sh2, zero[i][k]);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) mb_f64le(&sh2, pos1[i][k]);

    mem_buf_t hv = {0};
    mb_le16(&hv, 3); mb_le16(&hv, 1);
    mb_le32(&hv, 0); mb_le32(&hv, 1);
    mb_le32(&hv, 24); mb_le32(&hv, 1);
    mb_le32(&hv, 0);
    mb_le32(&hv, 8);
    mb_le32(&hv, 8u + (uint32_t)sh2.len);
    mb_reserve(&hv, sh2.len);
    memcpy(hv.data + hv.len, sh2.data, sh2.len);
    hv.len += sh2.len;

    uint8_t fvar2[56] = {0};
    sfnt_put_be32(fvar2, 0x00010000);
    sfnt_put_be16(fvar2 + 4, 16); sfnt_put_be16(fvar2 + 6, 2);
    sfnt_put_be16(fvar2 + 8, 2);  sfnt_put_be16(fvar2 + 10, 20);
    sfnt_put_be32(fvar2 + 16, SFNT_TAG('w', 'g', 'h', 't'));
    sfnt_put_be32(fvar2 + 20, 100 << 16); sfnt_put_be32(fvar2 + 24, 400 << 16); sfnt_put_be32(fvar2 + 28, 900 << 16);
    sfnt_put_be32(fvar2 + 36, SFNT_TAG('w', 'd', 't', 'h'));
    sfnt_put_be32(fvar2 + 40, 50 << 16); sfnt_put_be32(fvar2 + 44, 100 << 16); sfnt_put_be32(fvar2 + 48, 200 << 16);
    uint8_t head[54] = {0}; sfnt_put_be32(head, 0x00010000); sfnt_put_be16(head + 18, 1000);
    uint8_t maxp[32] = {0}; sfnt_put_be32(maxp, 0x00010000); sfnt_put_be16(maxp + 4, 1);

    sfnt_collection_t col;
    memset(&col, 0, sizeof(col));
    col.num_fonts = 1;
    col.fonts = (sfnt_font_t *)calloc(1, sizeof(sfnt_font_t));
    CHECK(col.fonts != NULL);
    col.fonts[0].sfnt_version = 0x00010000;
    col.fonts[0].tables = (sfnt_table_ref_t *)calloc(4, sizeof(sfnt_table_ref_t));
    col.fonts[0].num_tables = 4; col.fonts[0].cap_tables = 4;
    col.fonts[0].tables[0] = (sfnt_table_ref_t){SFNT_TAG('f', 'v', 'a', 'r'), fvar2, sizeof(fvar2), false};
    col.fonts[0].tables[1] = (sfnt_table_ref_t){SFNT_TAG('h', 'e', 'a', 'd'), head, sizeof(head), false};
    col.fonts[0].tables[2] = (sfnt_table_ref_t){SFNT_TAG('h', 'v', 'g', 'l'), hv.data, hv.len, false};
    col.fonts[0].tables[3] = (sfnt_table_ref_t){SFNT_TAG('m', 'a', 'x', 'p'), maxp, sizeof(maxp), false};

    CHECK(hvgl_open(hv.data, hv.len, NULL, 0, &hf));
    varc_compile_opts_t vopts = {.varc_tol = 1.0, .glyph_limit = 0};
    varc_compile_stats_t vst;
    CHECK(compile_hvgl_to_varc(&col, &hf, &vopts, &vst));
    const sfnt_table_ref_t *gv = sfnt_find_table(&col.fonts[0], SFNT_TAG('g', 'v', 'a', 'r'));
    CHECK(gv && gv->length >= 20);
    uint32_t data_off = sfnt_be32(gv->data + 16);
    CHECK(data_off + 2 <= gv->length);
    uint16_t tup_cnt = (uint16_t)(sfnt_be16(gv->data + data_off) & 0x0FFFu);
    CHECK(tup_cnt >= 3); /* 2 nonzero 1D extremes (+a0, +a1) + at least one 2D cross-term */
    hvgl_close(&hf);
    sfnt_free(&col);
    free(hv.data);
    free(sh2.data);
  }

  /* 7. Tiny screw rotation (ot_f4dot12 == 0) + nonzero etx/ety falls back to affine path */
  {
    mem_buf_t raw = {0};
    build_synthetic_font(&raw);
    sfnt_collection_t col;
    CHECK(sfnt_load_memory(raw.data, raw.len, &col));
    const sfnt_table_ref_t *ht = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'g', 'l'));
    const sfnt_table_ref_t *hpt = sfnt_find_table(&col.fonts[0], SFNT_TAG('h', 'v', 'p', 'm'));
    uint8_t *hv_copy = (uint8_t *)malloc(ht->length);
    CHECK(hv_copy != NULL);
    memcpy(hv_copy, ht->data, ht->length);
    /* In build_synthetic_font, part 1 composite ends with 4-byte ext_rot (0.25f) + 4-byte keys.
       Replace 0.25f with 1e-4f (ot_f4dot12(1e-4/pi) == 0). */
    float tiny_rot = 1e-4f;
    memcpy(hv_copy + ht->length - 8, &tiny_rot, 4);
    CHECK(hvgl_open(hv_copy, ht->length, hpt->data, hpt->length, &hf));
    varc_compile_opts_t vopts = {.varc_tol = 1.0, .glyph_limit = 0};
    varc_compile_stats_t vst;
    CHECK(compile_hvgl_to_varc(&col, &hf, &vopts, &vst));
    /* General affine path must still emit transform variation data for etx=20, ety=10 */
    const sfnt_table_ref_t *vt = sfnt_find_table(&col.fonts[0], SFNT_TAG('V', 'A', 'R', 'C'));
    CHECK(vt && vt->length >= 24);
    uint32_t gr_off = sfnt_be32(vt->data + 20);
    /* CFF2 index: count=1 (4B), offSize=1 (1B), offs=[1, len+1] (2B) -> record starts at gr_off+7 */
    CHECK(gr_off + 8 <= vt->length);
    uint8_t vc_flags = vt->data[gr_off + 7];
    CHECK((vc_flags & (1u << 3)) != 0); /* TRANSFORM_HAS_VARIATION (not dropped!) */
    hvgl_close(&hf);
    sfnt_free(&col);
    free(hv_copy);
    free(raw.data);
  }

  /* 8. sfnt_extend_var_axes extends fvar (preserving instances + psNameID), avar, HVAR, and post v2 */
  {
    /* fvar: 1 axis, 1 instance with postScriptNameID */
    uint8_t fvar[46] = {0};
    sfnt_put_be32(fvar + 0, 0x00010000);
    sfnt_put_be16(fvar + 4, 16); sfnt_put_be16(fvar + 6, 2);
    sfnt_put_be16(fvar + 8, 1);  sfnt_put_be16(fvar + 10, 20);
    sfnt_put_be16(fvar + 12, 1); sfnt_put_be16(fvar + 14, 10);
    sfnt_put_be32(fvar + 16, SFNT_TAG('w', 'g', 'h', 't'));
    sfnt_put_be32(fvar + 20, 100 << 16); sfnt_put_be32(fvar + 24, 400 << 16); sfnt_put_be32(fvar + 28, 900 << 16);
    sfnt_put_be16(fvar + 32, 0); sfnt_put_be16(fvar + 34, 257);
    sfnt_put_be16(fvar + 36, 300); sfnt_put_be16(fvar + 38, 0);
    sfnt_put_be32(fvar + 40, 700 << 16);
    sfnt_put_be16(fvar + 44, 301); /* postScriptNameID */

    /* avar v1.0: 1 axis, 3 pairs */
    uint8_t avar[22] = {0};
    sfnt_put_be32(avar + 0, 0x00010000);
    sfnt_put_be16(avar + 6, 1);
    sfnt_put_be16(avar + 8, 3);
    sfnt_put_be16(avar + 10, (uint16_t)-16384); sfnt_put_be16(avar + 12, (uint16_t)-16384);
    sfnt_put_be16(avar + 14, 0); sfnt_put_be16(avar + 16, 0);
    sfnt_put_be16(avar + 18, 16384); sfnt_put_be16(avar + 20, 16384);

    /* HVAR v1.0: IVS at 20 with 1 region over 1 axis */
    uint8_t hvar[42] = {0};
    sfnt_put_be32(hvar + 0, 0x00010000);
    sfnt_put_be32(hvar + 4, 20); /* ivs_off */
    sfnt_put_be16(hvar + 20, 1); /* ivs fmt */
    sfnt_put_be32(hvar + 22, 12); /* rlo */
    sfnt_put_be16(hvar + 26, 1); /* dataCount */
    sfnt_put_be32(hvar + 28, 100); /* dummy ivd offset */
    sfnt_put_be16(hvar + 32, 1); /* regAxisCount = 1 */
    sfnt_put_be16(hvar + 34, 1); /* regCount = 1 */
    sfnt_put_be16(hvar + 36, 0);
    sfnt_put_be16(hvar + 38, 16384);
    sfnt_put_be16(hvar + 40, 16384);

    /* post v2.0: 2 glyphs + 1 Pascal string "\x03foo" */
    uint8_t post[42] = {0};
    sfnt_put_be32(post + 0, 0x00020000);
    sfnt_put_be16(post + 32, 2);
    sfnt_put_be16(post + 34, 0);
    sfnt_put_be16(post + 36, 258);
    post[38] = 3; post[39] = 'f'; post[40] = 'o'; post[41] = 'o';

    uint8_t head[54] = {0}; sfnt_put_be32(head, 0x00010000);
    uint8_t maxp[32] = {0}; sfnt_put_be32(maxp, 0x00010000); sfnt_put_be16(maxp + 4, 2);

    sfnt_collection_t col;
    memset(&col, 0, sizeof(col));
    col.num_fonts = 1;
    col.fonts = (sfnt_font_t *)calloc(1, sizeof(sfnt_font_t));
    col.fonts[0].sfnt_version = 0x00010000;
    col.fonts[0].tables = (sfnt_table_ref_t *)calloc(6, sizeof(sfnt_table_ref_t));
    col.fonts[0].num_tables = 6; col.fonts[0].cap_tables = 6;
    col.fonts[0].tables[0] = (sfnt_table_ref_t){SFNT_TAG('f', 'v', 'a', 'r'), fvar, sizeof(fvar), false};
    col.fonts[0].tables[1] = (sfnt_table_ref_t){SFNT_TAG('a', 'v', 'a', 'r'), avar, sizeof(avar), false};
    col.fonts[0].tables[2] = (sfnt_table_ref_t){SFNT_TAG('H', 'V', 'A', 'R'), hvar, sizeof(hvar), false};
    col.fonts[0].tables[3] = (sfnt_table_ref_t){SFNT_TAG('p', 'o', 's', 't'), post, sizeof(post), false};
    col.fonts[0].tables[4] = (sfnt_table_ref_t){SFNT_TAG('h', 'e', 'a', 'd'), head, sizeof(head), false};
    col.fonts[0].tables[5] = (sfnt_table_ref_t){SFNT_TAG('m', 'a', 'x', 'p'), maxp, sizeof(maxp), false};

    CHECK(sfnt_extend_var_axes(&col, 1, 3));
    const sfnt_table_ref_t *nfv = sfnt_find_table(&col.fonts[0], SFNT_TAG('f', 'v', 'a', 'r'));
    CHECK(nfv && sfnt_be16(nfv->data + 8) == 3 && sfnt_be16(nfv->data + 14) == 18);
    CHECK(sfnt_be16(nfv->data + 16 + 20 + 16) == 1); /* HIDDEN_AXIS */
    CHECK(sfnt_be16(nfv->data + 16 + 60 + 16) == 301); /* preserved postScriptNameID */
    const sfnt_table_ref_t *nav = sfnt_find_table(&col.fonts[0], SFNT_TAG('a', 'v', 'a', 'r'));
    CHECK(nav && sfnt_be16(nav->data + 6) == 3 && nav->length == 22 + 2 * 14);
    const sfnt_table_ref_t *nhv = sfnt_find_table(&col.fonts[0], SFNT_TAG('H', 'V', 'A', 'R'));
    uint32_t new_rlo = sfnt_be32(nhv->data + 22);
    CHECK(sfnt_be16(nhv->data + 20 + new_rlo) == 3);
    CHECK(sfnt_be16(nhv->data + 20 + new_rlo + 2) == 1);
    CHECK(sfnt_be16(nhv->data + 20 + new_rlo + 4 + 2) == 16384);
    CHECK(sfnt_be16(nhv->data + 20 + new_rlo + 4 + 8) == 0); /* neutral trailing axis */

    CHECK(sfnt_patch_head_and_maxp(&col, 4, 10, 2, 0, 0, 100, 100, NULL, 0, true));
    const sfnt_table_ref_t *npo = sfnt_find_table(&col.fonts[0], SFNT_TAG('p', 'o', 's', 't'));
    CHECK(npo && npo->length == 46 && sfnt_be16(npo->data + 32) == 4);
    CHECK(sfnt_be16(npo->data + 38) == 0 && sfnt_be16(npo->data + 40) == 0);
    CHECK(npo->data[42] == 3 && npo->data[43] == 'f' && npo->data[44] == 'o' && npo->data[45] == 'o');
    sfnt_free(&col);
  }

  /* 9. TTC consistency check */
  {
    uint8_t maxp[32] = {0}; sfnt_put_be32(maxp, 0x00010000); sfnt_put_be16(maxp + 4, 2);
    uint8_t hv1[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint8_t hv2[8] = {9, 2, 3, 4, 5, 6, 7, 8};
    uint8_t fv_a[36] = {0}, fv_b[36] = {0}, fv_c[36] = {0};
    sfnt_put_be32(fv_a, 0x00010000); sfnt_put_be16(fv_a + 4, 16); sfnt_put_be16(fv_a + 8, 1); sfnt_put_be16(fv_a + 10, 20);
    sfnt_put_be32(fv_a + 16, SFNT_TAG('w', 'g', 'h', 't')); sfnt_put_be32(fv_a + 24, 400 << 16);
    memcpy(fv_b, fv_a, 36); sfnt_put_be32(fv_b + 24, 500 << 16); /* different default, same tag: OK */
    memcpy(fv_c, fv_a, 36); sfnt_put_be32(fv_c + 16, SFNT_TAG('w', 'd', 't', 'h')); /* different tag: REJECT */

    sfnt_collection_t col;
    memset(&col, 0, sizeof(col));
    col.is_ttc = true; col.num_fonts = 2;
    col.fonts = (sfnt_font_t *)calloc(2, sizeof(sfnt_font_t));
    for (int i = 0; i < 2; i++) {
      col.fonts[i].tables = (sfnt_table_ref_t *)calloc(3, sizeof(sfnt_table_ref_t));
      col.fonts[i].num_tables = 3; col.fonts[i].cap_tables = 3;
      col.fonts[i].tables[0] = (sfnt_table_ref_t){SFNT_TAG('m', 'a', 'x', 'p'), maxp, sizeof(maxp), false};
      col.fonts[i].tables[1] = (sfnt_table_ref_t){SFNT_TAG('h', 'v', 'g', 'l'), hv1, sizeof(hv1), false};
      col.fonts[i].tables[2] = (sfnt_table_ref_t){SFNT_TAG('f', 'v', 'a', 'r'), i == 0 ? fv_a : fv_b, 36, false};
    }
    char err[128] = {0};
    size_t n_ax = 0;
    CHECK(sfnt_validate_ttc_hvgl_consistency(&col, 2, &n_ax, err, sizeof(err)) && n_ax == 1);

    col.fonts[1].tables[1].data = hv2;
    CHECK(!sfnt_validate_ttc_hvgl_consistency(&col, 2, &n_ax, err, sizeof(err)));

    col.fonts[1].tables[1].data = hv1;
    col.fonts[1].tables[2].data = fv_c;
    CHECK(!sfnt_validate_ttc_hvgl_consistency(&col, 2, &n_ax, err, sizeof(err)));
    sfnt_free(&col);
  }

  /* 10. ot_write_coverage rejects unsorted/duplicate GIDs;
         ot_write_packed_deltas rejects 16-bit overflow before writing partial bytes. */
  {
    ot_buf_t b;
    ot_buf_init(&b);
    uint16_t dup[2] = {5, 5};
    ot_write_coverage(&b, dup, 2);
    CHECK(b.error);
    ot_buf_clear(&b);
    uint16_t uns[2] = {7, 3};
    ot_write_coverage(&b, uns, 2);
    CHECK(b.error);
    ot_buf_clear(&b);
    int32_t ov[2] = {1, 40000};
    ot_write_packed_deltas(&b, ov, 2, false);
    CHECK(b.error && b.len == 0);
    ot_buf_free(&b);
  }

  /* 11. sfnt_ensure_win_cmap mirrors (0,4) fmt12 -> (3,10) while keeping TTC sharing,
         preserving (0,5) fmt14 offsets, and remaining idempotent. */
  {
    uint8_t cmap_in[20 + 28 + 14];
    memset(cmap_in, 0, sizeof(cmap_in));
    sfnt_put_be16(cmap_in + 0, 0);   /* version */
    sfnt_put_be16(cmap_in + 2, 2);   /* numTables */
    sfnt_put_be16(cmap_in + 4, 0);   /* (0, 4) fmt 12 at off 20 */
    sfnt_put_be16(cmap_in + 6, 4);
    sfnt_put_be32(cmap_in + 8, 20);
    sfnt_put_be16(cmap_in + 12, 0);  /* (0, 5) fmt 14 at off 48 */
    sfnt_put_be16(cmap_in + 14, 5);
    sfnt_put_be32(cmap_in + 16, 48);
    /* fmt 12 payload (28 bytes) */
    sfnt_put_be16(cmap_in + 20, 12);
    sfnt_put_be32(cmap_in + 24, 28);
    sfnt_put_be32(cmap_in + 32, 1);
    sfnt_put_be32(cmap_in + 36, 0x4E00);
    sfnt_put_be32(cmap_in + 40, 0x4E01);
    sfnt_put_be32(cmap_in + 44, 1);
    /* fmt 14 payload (14 bytes) */
    sfnt_put_be16(cmap_in + 48, 14);
    sfnt_put_be32(cmap_in + 50, 14);
    sfnt_put_be32(cmap_in + 54, 0);

    sfnt_collection_t col;
    memset(&col, 0, sizeof(col));
    col.is_ttc = true;
    col.num_fonts = 2;
    col.fonts = (sfnt_font_t *)calloc(2, sizeof(sfnt_font_t));
    CHECK(col.fonts != NULL);
    for (int i = 0; i < 2; i++) {
      col.fonts[i].tables = (sfnt_table_ref_t *)calloc(1, sizeof(sfnt_table_ref_t));
      CHECK(col.fonts[i].tables != NULL);
      col.fonts[i].num_tables = 1;
      col.fonts[i].cap_tables = 1;
      col.fonts[i].tables[0] = (sfnt_table_ref_t){
          SFNT_TAG('c', 'm', 'a', 'p'), cmap_in, sizeof(cmap_in), false};
    }

    CHECK(sfnt_ensure_win_cmap(&col));
    const sfnt_table_ref_t *c0 = sfnt_find_table(&col.fonts[0], SFNT_TAG('c', 'm', 'a', 'p'));
    const sfnt_table_ref_t *c1 = sfnt_find_table(&col.fonts[1], SFNT_TAG('c', 'm', 'a', 'p'));
    CHECK(c0 && c1 && c0->data == c1->data);
    CHECK(c0->length == sizeof(cmap_in) + 8u);
    CHECK(sfnt_be16(c0->data + 0) == 0 && sfnt_be16(c0->data + 2) == 3);
    /* Sorted records: (0,4)->28, (0,5)->56, (3,10)->28 */
    CHECK(sfnt_be16(c0->data + 4) == 0 && sfnt_be16(c0->data + 6) == 4 && sfnt_be32(c0->data + 8) == 28);
    CHECK(sfnt_be16(c0->data + 12) == 0 && sfnt_be16(c0->data + 14) == 5 && sfnt_be32(c0->data + 16) == 56);
    CHECK(sfnt_be16(c0->data + 20) == 3 && sfnt_be16(c0->data + 22) == 10 && sfnt_be32(c0->data + 24) == 28);
    CHECK(sfnt_be16(c0->data + 28) == 12 && sfnt_be16(c0->data + 56) == 14);
    CHECK(memcmp(c0->data + 28, cmap_in + 20, sizeof(cmap_in) - 20) == 0);

    /* Idempotency check */
    const uint8_t *prev_ptr = c0->data;
    size_t prev_len = c0->length;
    CHECK(sfnt_ensure_win_cmap(&col));
    c0 = sfnt_find_table(&col.fonts[0], SFNT_TAG('c', 'm', 'a', 'p'));
    CHECK(c0 && c0->data == prev_ptr && c0->length == prev_len && sfnt_be16(c0->data + 2) == 3);
    sfnt_free(&col);
  }

  printf("PASS audit_regressions\n");
}

int main(void) {
  test_synthetic_end_to_end();
  test_security_rejections();
  test_glyph_count_validation();
  test_audit_regressions();
  return 0;
}
