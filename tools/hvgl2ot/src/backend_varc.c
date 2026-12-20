/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "backend_varc.h"
#include "backend_glyf.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define VARC_EPS (DBL_EPSILON * 1e6)
#define VARC_MAX_DEPTH 50u

/* ---- MultiItemVariationStore Builder ---- */

typedef struct {
  uint16_t axis_index;
  int16_t start_q;
  int16_t peak_q;
  int16_t end_q;
} mivs_region_axis_t;

typedef struct {
  mivs_region_axis_t *axes;
  uint16_t n_axes;
  uint32_t hash;
} mivs_region_t;

typedef struct {
  uint16_t *region_indices;
  uint16_t n_regions;
  uint32_t hash;
  ot_buf_t **delta_sets;
  size_t n_items;
  size_t cap_items;
} mivs_vardata_t;

typedef struct {
  mivs_region_t *regions;
  size_t n_regions;
  size_t cap_regions;
  uint32_t *reg_hash_table;
  size_t reg_hash_cap;

  mivs_vardata_t *datasets;
  size_t n_datasets;
  size_t cap_datasets;
} mivs_builder_t;

static uint32_t fnv1a_bytes(const void *p, size_t n) {
  const uint8_t *b = (const uint8_t *)p;
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; i++) {
    h ^= b[i];
    h *= 16777619u;
  }
  return h;
}

static void mivs_init(mivs_builder_t *m) {
  memset(m, 0, sizeof(*m));
}

static void mivs_free(mivs_builder_t *m) {
  for (size_t i = 0; i < m->n_regions; i++) free(m->regions[i].axes);
  free(m->regions);
  free(m->reg_hash_table);
  for (size_t i = 0; i < m->n_datasets; i++) {
    free(m->datasets[i].region_indices);
    for (size_t j = 0; j < m->datasets[i].n_items; j++) {
      ot_buf_free(m->datasets[i].delta_sets[j]);
      free(m->datasets[i].delta_sets[j]);
    }
    free(m->datasets[i].delta_sets);
  }
  free(m->datasets);
  memset(m, 0, sizeof(*m));
}

static int cmp_reg_axis(const void *a, const void *b) {
  const mivs_region_axis_t *ra = (const mivs_region_axis_t *)a;
  const mivs_region_axis_t *rb = (const mivs_region_axis_t *)b;
  if (ra->axis_index != rb->axis_index) {
    return (ra->axis_index < rb->axis_index) ? -1 : 1;
  }
  if (ra->peak_q != rb->peak_q) return (ra->peak_q < rb->peak_q) ? -1 : 1;
  if (ra->start_q != rb->start_q) return (ra->start_q < rb->start_q) ? -1 : 1;
  if (ra->end_q != rb->end_q) return (ra->end_q < rb->end_q) ? -1 : 1;
  return 0;
}

static bool mivs_rehash_regions(mivs_builder_t *m, size_t ncap) {
  uint32_t *ht = (uint32_t *)malloc(ncap * sizeof(uint32_t));
  if (!ht) return false;
  for (size_t i = 0; i < ncap; i++) ht[i] = UINT32_MAX;
  size_t mask = ncap - 1u;
  for (size_t i = 0; i < m->n_regions; i++) {
    size_t pos = m->regions[i].hash & mask;
    while (ht[pos] != UINT32_MAX) pos = (pos + 1u) & mask;
    ht[pos] = (uint32_t)i;
  }
  free(m->reg_hash_table);
  m->reg_hash_table = ht;
  m->reg_hash_cap = ncap;
  return true;
}

static uint16_t mivs_intern_region(mivs_builder_t *m,
                                   const mivs_region_axis_t *axes_in,
                                   uint16_t n_axes) {
  mivs_region_axis_t sorted[16];
  mivs_region_axis_t *tmp = sorted;
  if (n_axes > 16) {
    tmp = (mivs_region_axis_t *)malloc(n_axes * sizeof(*tmp));
    if (!tmp) return UINT16_MAX;
  }
  memcpy(tmp, axes_in, n_axes * sizeof(*tmp));
  qsort(tmp, n_axes, sizeof(*tmp), cmp_reg_axis);
  uint32_t h = fnv1a_bytes(tmp, n_axes * sizeof(*tmp));

  if ((m->n_regions + 1u) * 2u >= m->reg_hash_cap) {
    size_t ncap = m->reg_hash_cap ? m->reg_hash_cap * 2u : 256u;
    if (!mivs_rehash_regions(m, ncap)) {
      if (tmp != sorted) free(tmp);
      return UINT16_MAX;
    }
  }
  size_t mask = m->reg_hash_cap - 1u;
  size_t pos = h & mask;
  while (m->reg_hash_table[pos] != UINT32_MAX) {
    uint32_t idx = m->reg_hash_table[pos];
    if (m->regions[idx].hash == h && m->regions[idx].n_axes == n_axes &&
        memcmp(m->regions[idx].axes, tmp, n_axes * sizeof(*tmp)) == 0) {
      if (tmp != sorted) free(tmp);
      return (uint16_t)idx;
    }
    pos = (pos + 1u) & mask;
  }

  if (m->n_regions >= 65535u) {
    if (tmp != sorted) free(tmp);
    return UINT16_MAX;
  }
  if (m->n_regions == m->cap_regions) {
    size_t nc = m->cap_regions ? m->cap_regions * 2u : 128u;
    mivs_region_t *nr = (mivs_region_t *)realloc(m->regions, nc * sizeof(*nr));
    if (!nr) {
      if (tmp != sorted) free(tmp);
      return UINT16_MAX;
    }
    m->regions = nr;
    m->cap_regions = nc;
  }

  mivs_region_axis_t *cp = (mivs_region_axis_t *)malloc(n_axes * sizeof(*cp));
  if (!cp) {
    if (tmp != sorted) free(tmp);
    return UINT16_MAX;
  }
  memcpy(cp, tmp, n_axes * sizeof(*cp));
  if (tmp != sorted) free(tmp);

  uint16_t id = (uint16_t)m->n_regions++;
  m->regions[id] = (mivs_region_t){.axes = cp, .n_axes = n_axes, .hash = h};
  m->reg_hash_table[pos] = id;
  return id;
}

static uint32_t mivs_add_item(mivs_builder_t *m, const uint16_t *reg_indices,
                              uint16_t n_reg, const int32_t *tuple_deltas,
                              size_t tuple_len) {
  uint32_t h = fnv1a_bytes(reg_indices, n_reg * sizeof(uint16_t));
  size_t ds_idx = SIZE_MAX;
  for (size_t i = 0; i < m->n_datasets; i++) {
    if (m->datasets[i].hash == h && m->datasets[i].n_regions == n_reg &&
        m->datasets[i].n_items < 65535u &&
        memcmp(m->datasets[i].region_indices, reg_indices, n_reg * sizeof(uint16_t)) == 0) {
      ds_idx = i;
      break;
    }
  }
  if (ds_idx == SIZE_MAX) {
    if (m->n_datasets >= 65535u) return 0xFFFFFFFFu;
    if (m->n_datasets == m->cap_datasets) {
      size_t nc = m->cap_datasets ? m->cap_datasets * 2u : 64u;
      mivs_vardata_t *nd = (mivs_vardata_t *)realloc(m->datasets, nc * sizeof(*nd));
      if (!nd) return 0xFFFFFFFFu;
      m->datasets = nd;
      m->cap_datasets = nc;
    }
    uint16_t *ridx = (uint16_t *)malloc((n_reg ? n_reg : 1) * sizeof(uint16_t));
    if (!ridx) return 0xFFFFFFFFu;
    if (n_reg > 0) memcpy(ridx, reg_indices, n_reg * sizeof(uint16_t));
    ds_idx = m->n_datasets++;
    mivs_vardata_t *ds = &m->datasets[ds_idx];
    memset(ds, 0, sizeof(*ds));
    ds->n_regions = n_reg;
    ds->hash = h;
    ds->region_indices = ridx;
  }

  mivs_vardata_t *ds = &m->datasets[ds_idx];
  if (ds->n_items == ds->cap_items) {
    size_t nc = ds->cap_items ? ds->cap_items * 2u : 32u;
    ot_buf_t **narr = (ot_buf_t **)realloc(ds->delta_sets, nc * sizeof(*narr));
    if (!narr) return 0xFFFFFFFFu;
    ds->delta_sets = narr;
    ds->cap_items = nc;
  }
  ot_buf_t *tb = (ot_buf_t *)calloc(1, sizeof(ot_buf_t));
  if (!tb) return 0xFFFFFFFFu;
  ot_buf_init(tb);
  ot_write_packed_deltas(tb, tuple_deltas, (size_t)n_reg * tuple_len, true);
  if (tb->error) {
    ot_buf_free(tb);
    free(tb);
    return 0xFFFFFFFFu;
  }
  uint16_t inner = (uint16_t)ds->n_items++;
  ds->delta_sets[inner] = tb;
  return ((uint32_t)ds_idx << 16) | (uint32_t)inner;
}

static void mivs_serialize(const mivs_builder_t *m, ot_buf_t *out) {
  size_t base = out->len;
  ot_buf_u16(out, 1); /* format */
  ot_buf_u32(out, 0); /* variationRegionListOffset */
  ot_buf_u16(out, (uint16_t)m->n_datasets);
  size_t ds_offs_pos = out->len;
  for (size_t i = 0; i < m->n_datasets; i++) ot_buf_u32(out, 0);

  /* SparseVariationRegionList */
  size_t rlist_start = out->len;
  ot_buf_patch_u32(out, base + 2u, (uint32_t)(rlist_start - base));
  ot_buf_u32(out, (uint32_t)m->n_regions);
  size_t r_offs_pos = out->len;
  for (size_t r = 0; r < m->n_regions; r++) ot_buf_u32(out, 0);

  for (size_t r = 0; r < m->n_regions; r++) {
    size_t reg_start = out->len;
    ot_buf_patch_u32(out, r_offs_pos + r * 4u, (uint32_t)(reg_start - rlist_start));
    uint16_t na = m->regions[r].n_axes;
    ot_buf_u16(out, na);
    uint32_t axis_base_off = 2u + (uint32_t)na * 4u;
    for (uint16_t a = 0; a < na; a++) {
      ot_buf_u32(out, axis_base_off + (uint32_t)a * 8u);
    }
    for (uint16_t a = 0; a < na; a++) {
      const mivs_region_axis_t *ax = &m->regions[r].axes[a];
      ot_buf_u16(out, ax->axis_index);
      ot_buf_i16(out, ax->start_q);
      ot_buf_i16(out, ax->peak_q);
      ot_buf_i16(out, ax->end_q);
    }
  }

  /* MultiVarData subtables */
  for (size_t i = 0; i < m->n_datasets; i++) {
    const mivs_vardata_t *ds = &m->datasets[i];
    size_t vd_start = out->len;
    ot_buf_patch_u32(out, ds_offs_pos + i * 4u, (uint32_t)(vd_start - base));
    ot_buf_u8(out, 1); /* format */
    ot_buf_u16(out, ds->n_regions);
    for (uint16_t r = 0; r < ds->n_regions; r++) {
      ot_buf_u16(out, ds->region_indices[r]);
    }
    uint32_t dsets_off = 1u + 2u + (uint32_t)ds->n_regions * 2u + 4u;
    ot_buf_u32(out, dsets_off);

    const uint8_t **ptrs = (const uint8_t **)malloc((ds->n_items ? ds->n_items : 1) * sizeof(*ptrs));
    size_t *lens = (size_t *)malloc((ds->n_items ? ds->n_items : 1) * sizeof(*lens));
    if (!ptrs || !lens) {
      free(ptrs);
      free(lens);
      out->error = true;
      return;
    }
    for (size_t k = 0; k < ds->n_items; k++) {
      ptrs[k] = ds->delta_sets[k]->data;
      lens[k] = ds->delta_sets[k]->len;
    }
    ot_write_cff2_index(out, ptrs, lens, ds->n_items);
    free(ptrs);
    free(lens);
  }
}

/* ---- axisIndicesList Deduplicator ---- */

typedef struct {
  int32_t *indices;
  size_t count;
  uint32_t hash;
  ot_buf_t encoded;
} axis_list_entry_t;

typedef struct {
  axis_list_entry_t *entries;
  size_t count;
  size_t cap;
  uint32_t *ht;
  size_t ht_cap;
} axis_list_pool_t;

static void axis_pool_init(axis_list_pool_t *p) { memset(p, 0, sizeof(*p)); }

static void axis_pool_free(axis_list_pool_t *p) {
  for (size_t i = 0; i < p->count; i++) {
    free(p->entries[i].indices);
    ot_buf_free(&p->entries[i].encoded);
  }
  free(p->entries);
  free(p->ht);
  memset(p, 0, sizeof(*p));
}

static uint32_t axis_pool_intern(axis_list_pool_t *p, const int32_t *indices,
                                 size_t count) {
  uint32_t h = fnv1a_bytes(indices, count * sizeof(int32_t));
  if ((p->count + 1u) * 2u >= p->ht_cap) {
    size_t nc = p->ht_cap ? p->ht_cap * 2u : 256u;
    uint32_t *ht = (uint32_t *)malloc(nc * sizeof(uint32_t));
    if (!ht) return UINT32_MAX;
    for (size_t i = 0; i < nc; i++) ht[i] = UINT32_MAX;
    size_t mask = nc - 1u;
    for (size_t i = 0; i < p->count; i++) {
      size_t pos = p->entries[i].hash & mask;
      while (ht[pos] != UINT32_MAX) pos = (pos + 1u) & mask;
      ht[pos] = (uint32_t)i;
    }
    free(p->ht);
    p->ht = ht;
    p->ht_cap = nc;
  }
  size_t mask = p->ht_cap - 1u;
  size_t pos = h & mask;
  while (p->ht[pos] != UINT32_MAX) {
    uint32_t id = p->ht[pos];
    if (p->entries[id].hash == h && p->entries[id].count == count &&
        memcmp(p->entries[id].indices, indices, count * sizeof(int32_t)) == 0) {
      return id;
    }
    pos = (pos + 1u) & mask;
  }
  if (p->count == p->cap) {
    size_t nc = p->cap ? p->cap * 2u : 128u;
    axis_list_entry_t *ne = (axis_list_entry_t *)realloc(p->entries, nc * sizeof(*ne));
    if (!ne) return UINT32_MAX;
    p->entries = ne;
    p->cap = nc;
  }
  int32_t *idx_copy = (int32_t *)malloc((count ? count : 1) * sizeof(int32_t));
  if (!idx_copy) return UINT32_MAX;
  if (count > 0) memcpy(idx_copy, indices, count * sizeof(int32_t));
  ot_buf_t enc;
  ot_buf_init(&enc);
  ot_write_packed_deltas(&enc, indices, count, true);
  if (enc.error) {
    free(idx_copy);
    ot_buf_free(&enc);
    return UINT32_MAX;
  }
  uint32_t id = (uint32_t)p->count++;
  axis_list_entry_t *e = &p->entries[id];
  memset(e, 0, sizeof(*e));
  e->count = count;
  e->hash = h;
  e->indices = idx_copy;
  e->encoded = enc;
  p->ht[pos] = id;
  return id;
}

/* ---- Part GID Assignment & Subtree Resolution ---- */

typedef struct {
  uint32_t part_idx;
  uint32_t ref_count;
} comp_ref_t;

static int cmp_comp_ref_desc(const void *a, const void *b) {
  const comp_ref_t *ra = (const comp_ref_t *)a;
  const comp_ref_t *rb = (const comp_ref_t *)b;
  if (ra->ref_count != rb->ref_count) return (ra->ref_count > rb->ref_count) ? -1 : 1;
  if (ra->part_idx != rb->part_idx) return (ra->part_idx < rb->part_idx) ? -1 : 1;
  return 0;
}

static bool parent_overrides_subtree(const hvgl_composite_t *parent,
                                     uint32_t tsub_lo, uint32_t tsub_hi_excl,
                                     uint32_t tax_lo, uint32_t tax_hi_excl) {
  return hvgl_composite_overrides_ranges(parent, 0, 0, tsub_lo, tsub_hi_excl, tax_lo, tax_hi_excl);
}

/* Mark reachable parts up to limit glyphs */
static void mark_reachable_rec(hvgl_font_t *font, uint32_t pidx, uint8_t *reach,
                               uint32_t depth) {
  if (depth >= VARC_MAX_DEPTH || reach[pidx]) return;
  reach[pidx] = 1;
  const hvgl_part_t *p = hvgl_get_part(font, pidx);
  if (!p || p->is_empty || !p->is_composite) return;
  for (uint16_t s = 0; s < p->u.comp.n_sub; s++) {
    uint32_t cidx = hvgl_le32(p->u.comp.subparts_le + s * 8u);
    mark_reachable_rec(font, cidx, reach, depth + 1u);
  }
}

/* ---- Leaf Shape gvar Generation ---- */

typedef struct {
  int16_t coords[128];
} varc_peak_t;

static int16_t quantize_f2_unclamped(double v) {
  return ot_f2dot14(v);
}

typedef struct {
  bool has_interm;
  int16_t shared_idx;
  int16_t start_val; /* for active axis */
  int16_t peak_val;
  int16_t end_val;
  uint16_t ax1;
  uint16_t ax2;
  int16_t pk1;
  int16_t pk2;
  double max_err;
  int32_t *dx;
  int32_t *dy;
} shape_tup_t;

static bool eval_shape_xy_local(const hvgl_shape_t *sh, const double *la,
                                hvgl_eval_ws_t *ws, hvgl_outline_t *ol,
                                size_t expected_tt, double *ox, double *oy) {
  if (!hvgl_eval_shape_direct(sh, la, sh->n_ax, ws, ol)) return false;
  if (ol->num_pts * 2u != expected_tt) return false;
  for (size_t i = 0; i < ol->num_pts; i++) {
    ox[2u * i + 0] = ol->pts[i].on_x;
    oy[2u * i + 0] = ol->pts[i].on_y;
    ox[2u * i + 1] = ol->pts[i].ctrl_x;
    oy[2u * i + 1] = ol->pts[i].ctrl_y;
  }
  return true;
}

typedef struct {
  uint16_t e1;
  uint16_t e2;
  double score;
  int32_t *dx;
  int32_t *dy;
} shape_2d_cand_t;

static int cmp_2d_cand_desc(const void *a, const void *b) {
  const shape_2d_cand_t *ca = (const shape_2d_cand_t *)a;
  const shape_2d_cand_t *cb = (const shape_2d_cand_t *)b;
  if (ca->score > cb->score) return -1;
  if (ca->score < cb->score) return 1;
  return 0;
}

static bool encode_shape_gvar(ot_buf_t *gvar_data, const hvgl_shape_t *sh,
                              uint16_t axis_base, uint16_t total_gvar_axes,
                              double tol, hvgl_eval_ws_t *ws, hvgl_outline_t *ol,
                              uint64_t *dropped_out) {
  if (dropped_out) *dropped_out = 0;
  if (sh->n_ax == 0 || sh->n_pts == 0) return true;
  if ((uint32_t)axis_base + (uint32_t)sh->n_ax > 2047u) return false;

  if (!hvgl_eval_shape_direct(sh, NULL, 0, ws, ol)) return false;
  if (ol->num_pts == 0 || ol->num_contours == 0) return true;

  size_t n_tt = ol->num_pts * 2u;
  size_t n_pts_ph = n_tt + 4u;
  double *bx = (double *)malloc(n_tt * sizeof(double));
  double *by = (double *)malloc(n_tt * sizeof(double));
  double *ex = (double *)malloc(n_tt * sizeof(double));
  double *ey = (double *)malloc(n_tt * sizeof(double));
  if (!bx || !by || !ex || !ey) {
    free(bx); free(by); free(ex); free(ey);
    return false;
  }
  for (size_t i = 0; i < ol->num_pts; i++) {
    bx[2u * i + 0] = (double)ot_round_i32(ol->pts[i].on_x);
    by[2u * i + 0] = (double)ot_round_i32(ol->pts[i].on_y);
    bx[2u * i + 1] = (double)ot_round_i32(ol->pts[i].ctrl_x);
    by[2u * i + 1] = (double)ot_round_i32(ol->pts[i].ctrl_y);
  }

  size_t n_ext = (size_t)sh->n_ax * 2u;
  int32_t **d1_x = (int32_t **)calloc(n_ext, sizeof(int32_t *));
  int32_t **d1_y = (int32_t **)calloc(n_ext, sizeof(int32_t *));
  double *la = (double *)calloc(sh->n_ax, sizeof(double));
  if (!d1_x || !d1_y || !la) {
    free(bx); free(by); free(ex); free(ey); free(d1_x); free(d1_y); free(la);
    return false;
  }

  shape_tup_t *tups = NULL;
  size_t n_tups = 0, cap_tups = 0;
  uint64_t dropped = 0;
  bool ok = true;

  /* 1. 1D extremes */
  for (size_t e = 0; e < n_ext && ok; e++) {
    size_t k = e >> 1;
    double sign = (e & 1u) ? 1.0 : -1.0;
    la[k] = sign;
    if (!eval_shape_xy_local(sh, la, ws, ol, n_tt, ex, ey)) {
      ok = false;
      break;
    }
    la[k] = 0.0;

    d1_x[e] = (int32_t *)calloc(n_pts_ph, sizeof(int32_t));
    d1_y[e] = (int32_t *)calloc(n_pts_ph, sizeof(int32_t));
    if (!d1_x[e] || !d1_y[e]) {
      ok = false;
      break;
    }
    bool nz = false;
    for (size_t j = 0; j < n_tt; j++) {
      d1_x[e][j] = ot_round_i32(ex[j] - bx[j]);
      d1_y[e][j] = ot_round_i32(ey[j] - by[j]);
      if (d1_x[e][j] != 0 || d1_y[e][j] != 0) nz = true;
    }
    if (nz) {
      if (n_tups >= 4095u) {
        dropped++;
      } else {
        if (n_tups == cap_tups) {
          size_t ncap = cap_tups ? cap_tups * 2u : 64u;
          shape_tup_t *ntups = (shape_tup_t *)realloc(tups, ncap * sizeof(*tups));
          if (!ntups) { ok = false; break; }
          tups = ntups;
          cap_tups = ncap;
        }
        int32_t *dx = (int32_t *)calloc(n_pts_ph, sizeof(int32_t));
        int32_t *dy = (int32_t *)calloc(n_pts_ph, sizeof(int32_t));
        if (!dx || !dy) {
          free(dx); free(dy);
          ok = false;
          break;
        }
        memcpy(dx, d1_x[e], n_pts_ph * sizeof(int32_t));
        memcpy(dy, d1_y[e], n_pts_ph * sizeof(int32_t));
        tups[n_tups++] = (shape_tup_t){
            .has_interm = false,
            .shared_idx = (int16_t)(axis_base * 2u + (uint16_t)e),
            .ax1 = axis_base + (uint16_t)k,
            .pk1 = (int16_t)(sign * 16384),
            .ax2 = UINT16_MAX,
            .dx = dx,
            .dy = dy,
        };
      }
    }
  }

  /* Budget for embedded headers: dataOffset is uint16_t (< 65535).
     1D shared headers = 4B each. Embedded peak = 4 + 2*total_gvar_axes B,
     Embedded interm = 4 + 6*total_gvar_axes B. */
  size_t hdr_used = 4u + n_tups * 4u;
  size_t hdr_budget = (hdr_used < 65000u) ? (65000u - hdr_used) : 0u;
  size_t emb_size = 4u + 2u * (size_t)total_gvar_axes;
  size_t emb_int_size = 4u + 6u * (size_t)total_gvar_axes;

  /* 2. 1D midpoint checks (0.5 along each extreme) */
  for (size_t e = 0; e < n_ext && ok; e++) {
    size_t k = e >> 1;
    double sign = (e & 1u) ? 1.0 : -1.0;
    la[k] = 0.5 * sign;
    if (!eval_shape_xy_local(sh, la, ws, ol, n_tt, ex, ey)) {
      ok = false;
      break;
    }
    la[k] = 0.0;

    double merr = 0.0;
    for (size_t j = 0; j < n_tt; j++) {
      double px = bx[j] + 0.5 * d1_x[e][j];
      double py = by[j] + 0.5 * d1_y[e][j];
      double rx = fabs(ex[j] - px), ry = fabs(ey[j] - py);
      if (rx > merr) merr = rx;
      if (ry > merr) merr = ry;
    }
    if (merr > tol) {
      if (hdr_budget < emb_int_size || n_tups >= 4095u) {
        dropped++;
        continue;
      }
      int32_t *dx = (int32_t *)calloc(n_pts_ph, sizeof(int32_t));
      int32_t *dy = (int32_t *)calloc(n_pts_ph, sizeof(int32_t));
      if (!dx || !dy) {
        free(dx); free(dy);
        ok = false;
        break;
      }
      for (size_t j = 0; j < n_tt; j++) {
        dx[j] = ot_round_i32(ex[j] - (bx[j] + 0.5 * d1_x[e][j]));
        dy[j] = ot_round_i32(ey[j] - (by[j] + 0.5 * d1_y[e][j]));
      }
      if (n_tups == cap_tups) {
        size_t ncap = cap_tups ? cap_tups * 2u : 64u;
        shape_tup_t *ntups = (shape_tup_t *)realloc(tups, ncap * sizeof(*tups));
        if (!ntups) {
          free(dx); free(dy);
          ok = false;
          break;
        }
        tups = ntups;
        cap_tups = ncap;
      }
      tups[n_tups++] = (shape_tup_t){
          .has_interm = true,
          .shared_idx = -1,
          .start_val = (sign > 0) ? 0 : -16384,
          .peak_val = (int16_t)(sign * 8192),
          .end_val = (sign > 0) ? 16384 : 0,
          .ax1 = axis_base + (uint16_t)k,
          .ax2 = UINT16_MAX,
          .dx = dx,
          .dy = dy,
      };
      hdr_budget -= emb_int_size;
    }
  }

  /* 3. 2D bilinear cross-terms (BlendTypes 0, 2, 3 are all non-linear!) */
  bool has_nonlinear_bt = false;
  for (uint16_t p = 0; p < sh->n_pts; p++) {
    if (sh->blend_types[p] != 1) { has_nonlinear_bt = true; break; }
  }
  shape_2d_cand_t *cands = NULL;
  size_t n_cands = 0, cap_cands = 0;
  if (ok && has_nonlinear_bt) {
    for (size_t e1 = 0; e1 < n_ext && ok; e1++) {
      for (size_t e2 = e1 + 1; e2 < n_ext && ok; e2++) {
        if ((e1 >> 1) == (e2 >> 1)) continue;
        size_t k1 = e1 >> 1, k2 = e2 >> 1;
        la[k1] = (e1 & 1u) ? 1.0 : -1.0;
        la[k2] = (e2 & 1u) ? 1.0 : -1.0;
        if (!eval_shape_xy_local(sh, la, ws, ol, n_tt, ex, ey)) {
          ok = false;
          break;
        }
        la[k1] = 0.0;
        la[k2] = 0.0;

        double merr = 0.0;
        for (size_t j = 0; j < n_tt; j++) {
          double px = bx[j] + d1_x[e1][j] + d1_x[e2][j];
          double py = by[j] + d1_y[e1][j] + d1_y[e2][j];
          double rx = fabs(ex[j] - px), ry = fabs(ey[j] - py);
          if (rx > merr) merr = rx;
          if (ry > merr) merr = ry;
        }
        if (merr > tol) {
          int32_t *dx = (int32_t *)calloc(n_pts_ph, sizeof(int32_t));
          int32_t *dy = (int32_t *)calloc(n_pts_ph, sizeof(int32_t));
          if (!dx || !dy) {
            free(dx); free(dy);
            ok = false;
            break;
          }
          for (size_t j = 0; j < n_tt; j++) {
            dx[j] = ot_round_i32(ex[j] - (bx[j] + d1_x[e1][j] + d1_x[e2][j]));
            dy[j] = ot_round_i32(ey[j] - (by[j] + d1_y[e1][j] + d1_y[e2][j]));
          }
          if (n_cands == cap_cands) {
            size_t ncap = cap_cands ? cap_cands * 2u : 128u;
            shape_2d_cand_t *ncands = (shape_2d_cand_t *)realloc(cands, ncap * sizeof(*cands));
            if (!ncands) {
              free(dx); free(dy);
              ok = false;
              break;
            }
            cands = ncands;
            cap_cands = ncap;
          }
          cands[n_cands++] = (shape_2d_cand_t){(uint16_t)e1, (uint16_t)e2, merr, dx, dy};
        }
      }
    }
    if (ok && n_cands > 1) qsort(cands, n_cands, sizeof(*cands), cmp_2d_cand_desc);
    for (size_t i = 0; i < n_cands; i++) {
      if (ok && hdr_budget >= emb_size && n_tups < 4095u) {
        if (n_tups == cap_tups) {
          size_t ncap = cap_tups ? cap_tups * 2u : 64u;
          shape_tup_t *ntups = (shape_tup_t *)realloc(tups, ncap * sizeof(*tups));
          if (!ntups) {
            free(cands[i].dx);
            free(cands[i].dy);
            ok = false;
            continue;
          }
          tups = ntups;
          cap_tups = ncap;
        }
        tups[n_tups++] = (shape_tup_t){
            .has_interm = false,
            .shared_idx = -1,
            .ax1 = axis_base + (cands[i].e1 >> 1),
            .pk1 = (cands[i].e1 & 1u) ? 16384 : -16384,
            .ax2 = axis_base + (cands[i].e2 >> 1),
            .pk2 = (cands[i].e2 & 1u) ? 16384 : -16384,
            .dx = cands[i].dx,
            .dy = cands[i].dy,
        };
        hdr_budget -= emb_size;
      } else {
        if (ok) dropped++;
        free(cands[i].dx);
        free(cands[i].dy);
      }
    }
    free(cands);
  }

  if (ok && n_tups > 0) {
    ot_buf_t ser;
    ot_buf_init(&ser);
    ot_buf_u8(&ser, 0);
    size_t *tsizes = (size_t *)malloc(n_tups * sizeof(size_t));
    if (!tsizes) {
      ok = false;
    } else {
      for (size_t t = 0; t < n_tups; t++) {
        size_t p0 = ser.len;
        ot_write_packed_deltas(&ser, tups[t].dx, n_pts_ph, true);
        ot_write_packed_deltas(&ser, tups[t].dy, n_pts_ph, true);
        tsizes[t] = ser.len - p0;
        if (ser.error || tsizes[t] > 65535u) {
          ok = false;
          break;
        }
      }
    }

    if (ok) {
      size_t hstart = gvar_data->len;
      ot_buf_u16(gvar_data, (uint16_t)(n_tups | 0x8000u));
      ot_buf_u16(gvar_data, 0);
      for (size_t t = 0; t < n_tups; t++) {
        const shape_tup_t *tp = &tups[t];
        ot_buf_u16(gvar_data, (uint16_t)tsizes[t]);
        if (!tp->has_interm && tp->shared_idx >= 0) {
          ot_buf_u16(gvar_data, (uint16_t)tp->shared_idx);
        } else {
          uint16_t fl = 0x8000u | (tp->has_interm ? 0x4000u : 0x0000u);
          ot_buf_u16(gvar_data, fl);
          for (uint16_t a = 0; a < total_gvar_axes; a++) {
            int16_t v = 0;
            if (a == tp->ax1) v = tp->has_interm ? tp->peak_val : tp->pk1;
            else if (a == tp->ax2) v = tp->pk2;
            ot_buf_i16(gvar_data, v);
          }
          if (tp->has_interm) {
            for (uint16_t a = 0; a < total_gvar_axes; a++) {
              ot_buf_i16(gvar_data, (a == tp->ax1) ? tp->start_val : 0);
            }
            for (uint16_t a = 0; a < total_gvar_axes; a++) {
              ot_buf_i16(gvar_data, (a == tp->ax1) ? tp->end_val : 0);
            }
          }
        }
      }
      size_t data_off = gvar_data->len - hstart;
      if (data_off > 65535u) {
        gvar_data->error = true;
      } else {
        ot_buf_patch_u16(gvar_data, hstart + 2u, (uint16_t)data_off);
        ot_buf_bytes(gvar_data, ser.data, ser.len);
        ot_buf_align4(gvar_data);
      }
    }
    free(tsizes);
    ot_buf_free(&ser);
  }

  for (size_t t = 0; t < n_tups; t++) {
    free(tups[t].dx);
    free(tups[t].dy);
  }
  free(tups);
  for (size_t e = 0; e < n_ext; e++) {
    free(d1_x[e]);
    free(d1_y[e]);
  }
  free(d1_x);
  free(d1_y);
  free(la);
  free(bx);
  free(by);
  free(ex);
  free(ey);
  if (dropped_out) *dropped_out = dropped;
  return ok && !gvar_data->error;
}

/* ---- Subtree Edge Expansion & Partial Evaluation for VARC ---- */

typedef struct {
  uint32_t target_pidx;
  uint16_t target_gid;
  uint16_t tsub_in_P; /* 1 + treeSubpartIdx in P's mats[] */
  uint16_t tax_in_P;  /* P->n_ax + treeAxisIdx in P's axes[] */
  uint16_t n_target_ax;
} varc_edge_t;

typedef struct {
  varc_edge_t *items;
  size_t count;
  size_t cap;
} varc_edge_list_t;

typedef struct {
  const hvgl_composite_t *comp;
  uint32_t tsub_in_root;
  uint32_t tax_in_root;
} varc_ancestor_t;

static bool collect_edges_rec(hvgl_font_t *font, const hvgl_composite_t *root_p,
                              uint32_t pidx, uint16_t tsub_in_p,
                              uint16_t tax_in_p, const uint32_t *part_to_gid,
                              bool is_root_call, uint32_t depth,
                              const varc_ancestor_t *ancestors, size_t n_ancestors,
                              varc_edge_list_t *out) {
  if (depth >= VARC_MAX_DEPTH) return false;
  const hvgl_part_t *pt = hvgl_get_part(font, pidx);
  if (!pt) return false;
  if (pt->is_empty) return true;

  if (!is_root_call && part_to_gid[pidx] != UINT32_MAX) {
    bool blocked = false;
    if (pt->is_composite) {
      const hvgl_composite_t *c = &pt->u.comp;
      if (c->n_all_sub > 1u || c->n_all_ax > c->n_ax) {
        uint32_t sub_lo = (uint32_t)tsub_in_p + 1u;
        uint32_t sub_hi = (uint32_t)tsub_in_p + c->n_all_sub;
        uint32_t ax_lo = (uint32_t)tax_in_p + c->n_ax;
        uint32_t ax_hi = (uint32_t)tax_in_p + c->n_all_ax;
        if (parent_overrides_subtree(root_p, sub_lo, sub_hi, ax_lo, ax_hi)) {
          blocked = true;
        }
        for (size_t a = 0; a < n_ancestors && !blocked; a++) {
          const varc_ancestor_t *an = &ancestors[a];
          if (hvgl_composite_overrides_ranges(an->comp, an->tsub_in_root + 1u,
                                              an->tax_in_root + an->comp->n_ax,
                                              sub_lo, sub_hi, ax_lo, ax_hi)) {
            blocked = true;
          }
        }
      }
    }
    if (!blocked) {
      uint16_t na = pt->is_composite ? pt->u.comp.n_ax : pt->u.shape.n_ax;
      if ((size_t)1u + tsub_in_p >= root_p->n_all_sub ||
          (size_t)root_p->n_ax + tax_in_p + na > root_p->n_all_ax) {
        return false;
      }
      if (out->count == out->cap) {
        size_t nc = out->cap ? out->cap * 2u : 32u;
        varc_edge_t *ni = (varc_edge_t *)realloc(out->items, nc * sizeof(*ni));
        if (!ni) return false;
        out->items = ni;
        out->cap = nc;
      }
      out->items[out->count++] = (varc_edge_t){
          .target_pidx = pidx,
          .target_gid = (uint16_t)part_to_gid[pidx],
          .tsub_in_P = tsub_in_p,
          .tax_in_P = tax_in_p,
          .n_target_ax = na,
      };
      return true;
    }
  }

  if (!pt->is_composite) return true;
  const hvgl_composite_t *c = &pt->u.comp;
  varc_ancestor_t stack_ancestors[VARC_MAX_DEPTH + 2u];
  const varc_ancestor_t *child_ancestors = ancestors;
  size_t child_ancestor_count = n_ancestors;
  if (!is_root_call) {
    if (n_ancestors >= VARC_MAX_DEPTH + 1u) return false;
    if (n_ancestors > 0) {
      memcpy(stack_ancestors, ancestors, n_ancestors * sizeof(*ancestors));
    }
    stack_ancestors[n_ancestors] =
        (varc_ancestor_t){c, tsub_in_p, tax_in_p};
    child_ancestors = stack_ancestors;
    child_ancestor_count = n_ancestors + 1u;
  }
  for (uint16_t s = 0; s < c->n_sub; s++) {
    uint32_t c_pidx = hvgl_le32(c->subparts_le + s * 8u);
    uint16_t tsub = hvgl_le16(c->subparts_le + s * 8u + 4u);
    uint16_t tax = hvgl_le16(c->subparts_le + s * 8u + 6u);
    size_t next_tsub = is_root_call ? (size_t)tsub : ((size_t)tsub_in_p + 1u + tsub);
    size_t next_tax = is_root_call ? (size_t)tax : ((size_t)tax_in_p + c->n_ax + tax);
    if (next_tsub + 1u >= root_p->n_all_sub ||
        (size_t)root_p->n_ax + next_tax > root_p->n_all_ax) {
      return false;
    }
    if (!collect_edges_rec(font, root_p, c_pidx, (uint16_t)next_tsub,
                           (uint16_t)next_tax, part_to_gid, false,
                           depth + 1u, child_ancestors, child_ancestor_count, out)) {
      return false;
    }
  }
  return true;
}

/* Lightweight composite-only tree propagation for edge evaluation */
static bool prop_comp_tree_rec(hvgl_font_t *font, uint32_t pidx, size_t mat_off,
                               size_t ax_off, size_t max_mats, size_t max_axes,
                               uint32_t depth, const uint8_t *stop_flags,
                               double *axes, double *mats) {
  if (depth >= VARC_MAX_DEPTH) return false;
  const hvgl_part_t *part = hvgl_get_part(font, pidx);
  if (!part || part->is_empty || !part->is_composite) return true;
  if (mat_off >= max_mats) return false;
  if (stop_flags[mat_off]) return true; /* Edge stopped here; do not recurse inside it */

  const hvgl_composite_t *c = &part->u.comp;
  if (c->n_all_sub > max_mats - mat_off || ax_off > max_axes || c->n_all_ax > max_axes - ax_off) {
    return false;
  }
  size_t desc_ax = ax_off + c->n_ax;

  hvgl_apply_composite_step(c, mat_off, ax_off, axes, mats);

  const double *parent_m = mats + mat_off * 6u;
  for (uint16_t s = 0; s < c->n_sub; s++) {
    uint32_t c_pidx = hvgl_le32(c->subparts_le + (size_t)s * 8u);
    uint16_t tsub = hvgl_le16(c->subparts_le + (size_t)s * 8u + 4u);
    uint16_t tax = hvgl_le16(c->subparts_le + (size_t)s * 8u + 6u);
    size_t c_mat = mat_off + 1u + tsub;
    hvgl_mat_mul(mats + c_mat * 6u, mats + c_mat * 6u, parent_m);
    if (!stop_flags[c_mat]) {
      if (!prop_comp_tree_rec(font, c_pidx, c_mat, desc_ax + tax, max_mats, max_axes,
                              depth + 1u, stop_flags, axes, mats)) {
        return false;
      }
    }
  }
  return true;
}

/* Check single direct-child exact screw rotation fast path */
static bool try_extract_direct_screw(const hvgl_composite_t *comp, uint16_t tsub,
                                     double tol,
                                     double *out_tx, double *out_ty,
                                     double *out_rot, double *out_tcx,
                                     double *out_tcy, uint16_t *out_ext,
                                     double *out_dth) {
  if (comp->n_ext_rot == 0) return false;
  /* Must have 0 def_rot on this child and exactly 1 ext_rot entry on this child */
  for (uint16_t i = 0; i < comp->n_def_rot; i++) {
    if (hvgl_le16(comp->def_rot_keys_le16 + (size_t)i * 2u) == tsub) return false;
  }
  uint16_t found_e = UINT16_MAX;
  double er = 0.0;
  for (uint16_t i = 0; i < comp->n_ext_rot; i++) {
    if (hvgl_le16(comp->ext_rot_keys_le16 + (size_t)i * 4u) == tsub) {
      if (found_e != UINT16_MAX) return false;
      found_e = hvgl_le16(comp->ext_rot_keys_le16 + (size_t)i * 4u + 2u);
      er = (double)hvgl_f32(comp->ext_rot_le32 + (size_t)i * 4u);
    }
  }
  if (found_e == UINT16_MAX || !isfinite(er)) return false;
  double dth = remainder(er, 2.0 * M_PI);
  if (!isfinite(dth) || fabs(dth) <= VARC_EPS) return false;
  int16_t r_delta_q = ot_f4dot12(dth / M_PI);
  if (r_delta_q == 0) return false;

  /* Must have no other ext_tr on this child besides found_e */
  double dtx = 0.0, dty = 0.0, etx = 0.0, ety = 0.0;
  for (uint16_t i = 0; i < comp->n_def_tr; i++) {
    if (hvgl_le16(comp->def_tr_keys_le16 + (size_t)i * 2u) == tsub) {
      dtx = (double)hvgl_f32(comp->def_tr_le32 + (size_t)i * 8u);
      dty = (double)hvgl_f32(comp->def_tr_le32 + (size_t)i * 8u + 4u);
    }
  }
  for (uint16_t i = 0; i < comp->n_ext_tr; i++) {
    if (hvgl_le16(comp->ext_tr_keys_le16 + (size_t)i * 4u) == tsub) {
      if (hvgl_le16(comp->ext_tr_keys_le16 + (size_t)i * 4u + 2u) != found_e) return false;
      etx = (double)hvgl_f32(comp->ext_tr_le32 + (size_t)i * 8u);
      ety = (double)hvgl_f32(comp->ext_tr_le32 + (size_t)i * 8u + 4u);
    }
  }
  if (!isfinite(dtx) || !isfinite(dty) || !isfinite(etx) || !isfinite(ety)) return false;
  double cd = cos(dth), sd = sin(dth);
  double ar = 1.0 - cd, ai = -sd;
  double denom = ar * ar + ai * ai;
  if (!(denom > 0.0) || !isfinite(denom)) return false;
  double cx = (etx * ar + ety * ai) / denom;
  double cy = (ety * ar - etx * ai) / denom;
  if (!isfinite(cx) || !isfinite(cy) || fabs(cx) > 16000.0 || fabs(cy) > 16000.0) {
    return false;
  }

  /* Verify quantized tCenter + F4Dot12 rotation reproduces endpoint translation within tol */
  double tcx_q = (double)ot_round_i16(cx);
  double tcy_q = (double)ot_round_i16(cy);
  double qth = ((double)r_delta_q / 4096.0) * M_PI;
  double qc = cos(qth), qs = sin(qth);
  double qx = tcx_q * (1.0 - qc) + tcy_q * qs;
  double qy = tcy_q * (1.0 - qc) - tcx_q * qs;
  if (fabs(qx - etx) > tol || fabs(qy - ety) > tol) return false;

  *out_tx = dtx;
  *out_ty = dty;
  *out_rot = 0.0;
  *out_tcx = cx;
  *out_tcy = cy;
  *out_ext = found_e;
  *out_dth = dth;
  return true;
}

typedef struct {
  double ax[128];
  double mat[6];
} eval_snapshot_t;

static double eval_region_scalar(const mivs_region_t *r, const double *coords,
                                 size_t n_coords) {
  double v = 1.0;
  for (uint16_t i = 0; i < r->n_axes; i++) {
    uint16_t idx = r->axes[i].axis_index;
    double c = (idx < n_coords) ? coords[idx] : 0.0;
    double st = (double)r->axes[i].start_q / 16384.0;
    double pk = (double)r->axes[i].peak_q / 16384.0;
    double en = (double)r->axes[i].end_q / 16384.0;
    if (pk == 0.0) continue;
    if (c == 0.0) return 0.0;
    if (c <= st || c >= en) {
      if (c == pk && (pk == st || pk == en)) continue;
      return 0.0;
    }
    if (c < pk) v *= (c - st) / (pk - st);
    else if (c > pk) v *= (en - c) / (en - pk);
  }
  return v;
}

bool compile_hvgl_to_varc(sfnt_collection_t *col, hvgl_font_t *font,
                          const varc_compile_opts_t *opts,
                          varc_compile_stats_t *out_stats) {
  varc_compile_stats_t stats;
  memset(&stats, 0, sizeof(stats));
  if (!col || col->num_fonts == 0 || !font) {
    snprintf(stats.error_msg, sizeof(stats.error_msg), "invalid input arguments");
    if (out_stats) *out_stats = stats;
    return false;
  }
  if (font->glyph_count == 0 || font->glyph_count > 65535u) {
    snprintf(stats.error_msg, sizeof(stats.error_msg),
             "hvgl glyphCount=%u out of supported range [1..65535]", font->glyph_count);
    if (out_stats) *out_stats = stats;
    return false;
  }
  size_t num_fvar_axes = 0;
  if (!sfnt_validate_ttc_hvgl_consistency(col, (uint16_t)font->glyph_count, &num_fvar_axes,
                                          stats.error_msg, sizeof(stats.error_msg))) {
    if (out_stats) *out_stats = stats;
    return false;
  }
  if (!hvgl_validate_dag(font)) {
    snprintf(stats.error_msg, sizeof(stats.error_msg), "hvgl DAG validation failed");
    if (out_stats) *out_stats = stats;
    return false;
  }
  if (num_fvar_axes > 2047u) {
    snprintf(stats.error_msg, sizeof(stats.error_msg),
             "fvar axisCount=%zu exceeds 2047", num_fvar_axes);
    if (out_stats) *out_stats = stats;
    return false;
  }

  uint32_t glyph_lim = font->glyph_count;
  if (opts && opts->glyph_limit > 0 && opts->glyph_limit < glyph_lim) {
    glyph_lim = opts->glyph_limit;
  }
  double tol = (opts && opts->varc_tol > 0.0) ? opts->varc_tol : 1.0;

  uint8_t *reach = (uint8_t *)calloc(font->part_count ? font->part_count : 1, 1);
  uint32_t *clean_refs = (uint32_t *)calloc(font->part_count ? font->part_count : 1, sizeof(uint32_t));
  uint32_t *part_to_gid = (uint32_t *)malloc((font->part_count ? font->part_count : 1) * sizeof(uint32_t));
  if (!reach || !clean_refs || !part_to_gid) {
    free(reach); free(clean_refs); free(part_to_gid);
    snprintf(stats.error_msg, sizeof(stats.error_msg), "out of memory allocating part maps");
    if (out_stats) *out_stats = stats;
    return false;
  }
  for (uint32_t i = 0; i < font->part_count; i++) part_to_gid[i] = UINT32_MAX;

  for (uint32_t g = 0; g < glyph_lim; g++) {
    uint32_t pidx = hvgl_glyph_to_part(font, g);
    if (pidx == UINT32_MAX) continue;
    const hvgl_part_t *rp = hvgl_get_part(font, pidx);
    if (!rp) {
      snprintf(stats.error_msg, sizeof(stats.error_msg), "gid %u references invalid part %u", g, pidx);
      free(reach); free(clean_refs); free(part_to_gid);
      if (out_stats) *out_stats = stats;
      return false;
    }
    if (!rp->is_empty) {
      uint16_t root_ax = rp->is_composite ? rp->u.comp.n_ax : rp->u.shape.n_ax;
      if (root_ax > num_fvar_axes) {
        snprintf(stats.error_msg, sizeof(stats.error_msg),
                 "gid %u (part %u) n_ax=%u exceeds fvar axisCount=%zu",
                 g, pidx, (unsigned)root_ax, num_fvar_axes);
        free(reach); free(clean_refs); free(part_to_gid);
        if (out_stats) *out_stats = stats;
        return false;
      }
    }
    if (part_to_gid[pidx] == UINT32_MAX) part_to_gid[pidx] = g;
    mark_reachable_rec(font, pidx, reach, 0);
  }
  for (uint32_t g = glyph_lim; g < font->glyph_count; g++) {
    uint32_t pidx = hvgl_glyph_to_part(font, g);
    if (pidx != UINT32_MAX && reach[pidx] && part_to_gid[pidx] == UINT32_MAX) {
      part_to_gid[pidx] = g;
    }
  }

  /* Count clean direct references & find max_shape_axes / max_comp_axes */
  uint16_t max_shape_ax = 0, max_comp_ax = 0, max_all_ax = 0, max_all_sub = 0;
  for (uint32_t i = 0; i < font->part_count; i++) {
    if (!reach[i]) continue;
    const hvgl_part_t *p = hvgl_get_part(font, i);
    if (!p) {
      snprintf(stats.error_msg, sizeof(stats.error_msg), "invalid reachable part %u", i);
      free(reach); free(clean_refs); free(part_to_gid);
      if (out_stats) *out_stats = stats;
      return false;
    }
    if (p->is_empty) continue;
    if (!p->is_composite) {
      if (p->u.shape.n_ax > max_shape_ax) max_shape_ax = p->u.shape.n_ax;
    } else {
      const hvgl_composite_t *c = &p->u.comp;
      if (c->n_ax > max_comp_ax) max_comp_ax = c->n_ax;
      if (c->n_all_ax > max_all_ax) max_all_ax = c->n_all_ax;
      if (c->n_all_sub > max_all_sub) max_all_sub = c->n_all_sub;
      for (uint16_t s = 0; s < c->n_sub; s++) {
        uint32_t c_pidx = hvgl_le32(c->subparts_le + (size_t)s * 8u);
        uint16_t tsub = hvgl_le16(c->subparts_le + (size_t)s * 8u + 4u);
        uint16_t tax = hvgl_le16(c->subparts_le + (size_t)s * 8u + 6u);
        const hvgl_part_t *cp = hvgl_get_part(font, c_pidx);
        if (!cp || cp->is_empty) continue;
        bool clean = true;
        if (cp->is_composite && (cp->u.comp.n_all_sub > 1u || cp->u.comp.n_all_ax > cp->u.comp.n_ax)) {
          clean = !parent_overrides_subtree(
              c, (uint32_t)tsub + 1u,
              (uint32_t)tsub + cp->u.comp.n_all_sub,
              (uint32_t)tax + cp->u.comp.n_ax,
              (uint32_t)tax + cp->u.comp.n_all_ax);
        }
        if (clean) clean_refs[c_pidx]++;
      }
    }
  }

  uint16_t next_gid = (uint16_t)font->glyph_count;

  /* 1. Assign GIDs to all reachable internal Shapes */
  for (uint32_t i = 0; i < font->part_count; i++) {
    if (!reach[i] || part_to_gid[i] != UINT32_MAX) continue;
    const hvgl_part_t *p = hvgl_get_part(font, i);
    if (p && !p->is_empty && !p->is_composite) {
      if (next_gid == 65535u) {
        snprintf(stats.error_msg, sizeof(stats.error_msg),
                 "exceeded 16-bit GID limit (65535) assigning internal shape %u", i);
        free(reach); free(clean_refs); free(part_to_gid);
        if (out_stats) *out_stats = stats;
        return false;
      }
      part_to_gid[i] = next_gid++;
    }
  }

  /* 2. Assign GIDs to multi-use internal Composites (clean_refs >= 2) */
  comp_ref_t *cands = (comp_ref_t *)calloc(font->part_count ? font->part_count : 1, sizeof(*cands));
  if (!cands) {
    free(reach);
    free(clean_refs);
    free(part_to_gid);
    snprintf(stats.error_msg, sizeof(stats.error_msg), "out of memory sorting composite refs");
    if (out_stats) *out_stats = stats;
    return false;
  }
  size_t n_cands = 0;
  for (uint32_t i = 0; i < font->part_count; i++) {
    if (!reach[i] || part_to_gid[i] != UINT32_MAX) continue;
    const hvgl_part_t *p = hvgl_get_part(font, i);
    if (p && p->is_composite && clean_refs[i] >= 2u) {
      cands[n_cands++] = (comp_ref_t){i, clean_refs[i]};
    }
  }
  qsort(cands, n_cands, sizeof(*cands), cmp_comp_ref_desc);
  for (size_t k = 0; k < n_cands && next_gid < 65535u; k++) {
    part_to_gid[cands[k].part_idx] = next_gid++;
  }
  free(cands);
  free(clean_refs);

  uint16_t total_glyphs = next_gid;
  uint16_t max_priv_ax = max_shape_ax > max_comp_ax ? max_shape_ax : max_comp_ax;
  if (num_fvar_axes + max_priv_ax > 2047u) {
    snprintf(stats.error_msg, sizeof(stats.error_msg),
             "total gvar axes (%zu + %u) exceeds 2047",
             num_fvar_axes, (unsigned)max_priv_ax);
    free(reach); free(part_to_gid);
    if (out_stats) *out_stats = stats;
    return false;
  }
  uint16_t total_gvar_axes = (uint16_t)(num_fvar_axes + max_priv_ax);

  /* Build reverse map gid -> part_idx for compiled glyphs */
  uint32_t *gid_to_part = (uint32_t *)malloc((size_t)total_glyphs * sizeof(uint32_t));
  if (!gid_to_part) {
    free(reach); free(part_to_gid);
    snprintf(stats.error_msg, sizeof(stats.error_msg), "out of memory allocating gid_to_part");
    if (out_stats) *out_stats = stats;
    return false;
  }
  for (uint32_t g = 0; g < total_glyphs; g++) gid_to_part[g] = UINT32_MAX;
  for (uint32_t g = 0; g < font->glyph_count; g++) {
    uint32_t pidx = hvgl_glyph_to_part(font, g);
    if (pidx == UINT32_MAX) continue;
    if (g < glyph_lim || (reach[pidx] && part_to_gid[pidx] == g)) {
      gid_to_part[g] = pidx;
    }
  }
  for (uint32_t i = 0; i < font->part_count; i++) {
    uint32_t g = part_to_gid[i];
    if (g >= font->glyph_count && g < total_glyphs) gid_to_part[g] = i;
  }

  /* ---- Pass 1: Build glyf + loca + gvar for leaf Shapes ---- */
  ot_buf_t glyf_buf, loca_buf, gvar_data, gvar_tbl;
  ot_buf_init(&glyf_buf);
  ot_buf_init(&loca_buf);
  ot_buf_init(&gvar_data);
  ot_buf_init(&gvar_tbl);

  uint32_t *gvar_offs = (uint32_t *)calloc((size_t)total_glyphs + 1u, sizeof(uint32_t));
  if (!gvar_offs) {
    free(reach); free(part_to_gid); free(gid_to_part);
    snprintf(stats.error_msg, sizeof(stats.error_msg), "out of memory allocating gvar offsets");
    if (out_stats) *out_stats = stats;
    return false;
  }

  hvgl_eval_ws_t ws;
  hvgl_outline_t ol;
  hvgl_ws_init(&ws);
  hvgl_outline_init(&ol);
  glyf_bbox_stats_t bbox;
  memset(&bbox, 0, sizeof(bbox));

  stats.total_glyphs = total_glyphs;
  stats.gvar_axis_count = total_gvar_axes;

  size_t extra_cnt = (total_glyphs > font->glyph_count)
                         ? (size_t)(total_glyphs - font->glyph_count)
                         : 0u;
  int16_t *extra_lsbs = (int16_t *)calloc(extra_cnt ? extra_cnt : 1u, sizeof(int16_t));
  double *zero_la = (double *)calloc(max_priv_ax ? max_priv_ax : 1, sizeof(double));
  bool ok = (zero_la != NULL && extra_lsbs != NULL);
  if (!ok) {
    snprintf(stats.error_msg, sizeof(stats.error_msg), "out of memory in pass 1");
  }

  for (uint16_t g = 0; g < total_glyphs && ok; g++) {
    ot_buf_u32(&loca_buf, (uint32_t)glyf_buf.len);
    gvar_offs[g] = (uint32_t)gvar_data.len;
    uint32_t pidx = gid_to_part[g];
    if (pidx == UINT32_MAX) continue;
    const hvgl_part_t *p = hvgl_get_part(font, pidx);
    if (!p || p->is_empty || p->is_composite) continue;

    stats.shape_glyphs++;
    const hvgl_shape_t *sh = &p->u.shape;
    if (!hvgl_eval_shape_direct(sh, zero_la, sh->n_ax, &ws, &ol)) {
      snprintf(stats.error_msg, sizeof(stats.error_msg),
               "failed evaluating leaf shape gid %u (part %u)", g, pidx);
      ok = false;
      break;
    }
    glyf_bbox_stats_t gbox;
    memset(&gbox, 0, sizeof(gbox));
    if (!ot_encode_simple_glyf(&glyf_buf, &ol, &gbox)) {
      snprintf(stats.error_msg, sizeof(stats.error_msg),
               "failed encoding leaf shape glyf gid %u (part %u)", g, pidx);
      ok = false;
      break;
    }
    glyf_bbox_merge(&bbox, &gbox);
    if (gbox.has_bbox && g >= font->glyph_count) {
      extra_lsbs[g - font->glyph_count] = gbox.x_min;
    }
    uint16_t abase = (g < font->glyph_count) ? 0u : (uint16_t)num_fvar_axes;
    uint64_t shape_dropped = 0;
    if (!encode_shape_gvar(&gvar_data, sh, abase, total_gvar_axes, tol, &ws, &ol, &shape_dropped)) {
      snprintf(stats.error_msg, sizeof(stats.error_msg),
               "failed encoding leaf shape gvar gid %u (part %u)", g, pidx);
      ok = false;
      break;
    }
    if (shape_dropped > 0) {
      stats.truncated_shape_gvar_glyphs++;
      stats.dropped_shape_gvar_tuples += shape_dropped;
    }
  }
  free(zero_la);
  ot_buf_u32(&loca_buf, (uint32_t)glyf_buf.len);
  gvar_offs[total_glyphs] = (uint32_t)gvar_data.len;
  if (glyf_buf.error || loca_buf.error || gvar_data.error) ok = false;
  if (ok && glyf_buf.len == 0) ot_buf_u32(&glyf_buf, 0);

  /* Shared 1D peaks for gvar: 2 * total_gvar_axes */
  if (ok && total_gvar_axes > 0) {
    uint16_t n_shared = (uint16_t)(2u * total_gvar_axes);
    uint32_t shared_off = 20u + ((uint32_t)total_glyphs + 1u) * 4u;
    uint32_t data_arr_off = shared_off + (uint32_t)n_shared * (uint32_t)total_gvar_axes * 2u;
    ot_buf_u16(&gvar_tbl, 1);
    ot_buf_u16(&gvar_tbl, 0);
    ot_buf_u16(&gvar_tbl, total_gvar_axes);
    ot_buf_u16(&gvar_tbl, n_shared);
    ot_buf_u32(&gvar_tbl, shared_off);
    ot_buf_u16(&gvar_tbl, total_glyphs);
    ot_buf_u16(&gvar_tbl, 1);
    ot_buf_u32(&gvar_tbl, data_arr_off);
    for (uint32_t g = 0; g <= total_glyphs; g++) ot_buf_u32(&gvar_tbl, gvar_offs[g]);
    for (uint16_t k = 0; k < total_gvar_axes; k++) {
      for (int s = -1; s <= 1; s += 2) {
        for (uint16_t a = 0; a < total_gvar_axes; a++) {
          ot_buf_i16(&gvar_tbl, (a == k) ? (int16_t)(s * 16384) : 0);
        }
      }
    }
    ot_buf_bytes(&gvar_tbl, gvar_data.data, gvar_data.len);
    if (gvar_tbl.error) ok = false;
  }

  /* ---- Pass 2: Build VARC records + MultiItemVariationStore ---- */
  mivs_builder_t mivs;
  mivs_init(&mivs);
  axis_list_pool_t axpool;
  axis_pool_init(&axpool);

  uint16_t *cov_gids = (uint16_t *)malloc((total_glyphs ? total_glyphs : 1) * sizeof(uint16_t));
  ot_buf_t *glyph_recs = (ot_buf_t *)calloc(total_glyphs ? total_glyphs : 1, sizeof(ot_buf_t));
  size_t n_cov = 0;

  double *prop_axes = (double *)calloc(max_all_ax ? max_all_ax : 1, sizeof(double));
  double *prop_mats = (double *)calloc((max_all_sub ? max_all_sub : 1) * 6u, sizeof(double));
  uint8_t *stop_flags = (uint8_t *)calloc(max_all_sub ? max_all_sub : 1, 1);
  if (!cov_gids || !glyph_recs || !prop_axes || !prop_mats || !stop_flags) ok = false;

  for (uint16_t g = 0; g < total_glyphs && ok; g++) {
    uint32_t pidx = gid_to_part[g];
    if (pidx == UINT32_MAX) continue;
    const hvgl_part_t *pt = hvgl_get_part(font, pidx);
    if (!pt || pt->is_empty || !pt->is_composite) continue;

    const hvgl_composite_t *comp = &pt->u.comp;
    uint16_t axis_base = (g < font->glyph_count) ? 0u : (uint16_t)num_fvar_axes;
    uint16_t a_p = comp->n_ax;

    varc_edge_list_t edges;
    memset(&edges, 0, sizeof(edges));
    if (!collect_edges_rec(font, comp, pidx, 0, 0, part_to_gid, true, 0, NULL, 0, &edges)) {
      free(edges.items);
      ok = false;
      break;
    }
    if (edges.count == 0) {
      free(edges.items);
      continue;
    }

    if (g < glyph_lim && hvgl_eval_part(font, pidx, NULL, 0, &ws, &ol)) {
      for (size_t i = 0; i < ol.num_pts; i++) {
        glyf_bbox_add_pt(&bbox, ot_round_i16(ol.pts[i].on_x), ot_round_i16(ol.pts[i].on_y));
        glyf_bbox_add_pt(&bbox, ot_round_i16(ol.pts[i].ctrl_x), ot_round_i16(ol.pts[i].ctrl_y));
      }
    }

    cov_gids[n_cov] = g;
    ot_buf_t *grec = &glyph_recs[n_cov];
    ot_buf_init(grec);
    n_cov++;
    stats.composite_glyphs++;

    memset(stop_flags, 0, comp->n_all_sub);
    for (size_t e = 0; e < edges.count; e++) {
      if ((size_t)1u + edges.items[e].tsub_in_P >= comp->n_all_sub) {
        ok = false;
        break;
      }
      stop_flags[1u + edges.items[e].tsub_in_P] = 1;
    }
    if (!ok) {
      free(edges.items);
      break;
    }

    /* Evaluate edge defaults + extremes */
    size_t n_ext_p = (size_t)a_p * 2u;
    eval_snapshot_t *edge_def = (eval_snapshot_t *)calloc(edges.count, sizeof(eval_snapshot_t));
    eval_snapshot_t *edge_ext = (eval_snapshot_t *)calloc(edges.count * (n_ext_p ? n_ext_p : 1),
                                                          sizeof(eval_snapshot_t));
    double *p_coords = (double *)calloc((size_t)axis_base + a_p + 1u, sizeof(double));
    if (!edge_def || !edge_ext || !p_coords) {
      free(edge_def); free(edge_ext); free(p_coords); free(edges.items);
      ok = false;
      break;
    }

    /* Helper loop to run prop_comp_tree_rec for coord vec c[a_p] */
    for (size_t pass = 0; pass <= n_ext_p && ok; pass++) {
      memset(prop_axes, 0, comp->n_all_ax * sizeof(double));
      for (uint16_t m = 0; m < comp->n_all_sub; m++) {
        hvgl_mat_identity(prop_mats + (size_t)m * 6u);
      }
      if (pass > 0) {
        size_t eidx = pass - 1u;
        prop_axes[eidx >> 1] = (eidx & 1u) ? 1.0 : -1.0;
      }
      if (!prop_comp_tree_rec(font, pidx, 0, 0, comp->n_all_sub, comp->n_all_ax,
                              0, stop_flags, prop_axes, prop_mats)) {
        ok = false;
        break;
      }
      for (size_t ei = 0; ei < edges.count; ei++) {
        const varc_edge_t *ed = &edges.items[ei];
        eval_snapshot_t *dst = (pass == 0) ? &edge_def[ei] : &edge_ext[ei * n_ext_p + (pass - 1u)];
        memcpy(dst->mat, prop_mats + (size_t)(1u + ed->tsub_in_P) * 6u, 6u * sizeof(double));
        uint16_t na = ed->n_target_ax;
        if (na > 128u || (size_t)a_p + ed->tax_in_P + na > comp->n_all_ax) {
          ok = false;
          break;
        }
        if (na > 0) {
          memcpy(dst->ax, prop_axes + a_p + ed->tax_in_P, na * sizeof(double));
        }
      }
    }

    /* Emit VarComponent for each edge */
    for (size_t ei = 0; ei < edges.count && ok; ei++) {
      stats.total_var_components++;
      const varc_edge_t *ed = &edges.items[ei];
      uint16_t na = ed->n_target_ax;
      if (na > 128u) {
        snprintf(stats.error_msg, sizeof(stats.error_msg),
                 "composite gid %u target part %u has n_ax=%u > 128",
                 g, ed->target_pidx, (unsigned)na);
        ok = false;
        break;
      }
      uint16_t tgt_ax_base = (ed->target_gid < font->glyph_count) ? 0u : (uint16_t)num_fvar_axes;

      /* 1. Target axis indices & deltas */
      int32_t kept_ax_idx[128];
      int32_t base_ax_q[128];
      size_t n_kept = 0;
      uint16_t ax_reg_idx[64];
      uint16_t n_ax_regs = 0;
      uint16_t active_ext_for_ax[64];

      for (uint16_t k = 0; k < na; k++) {
        int32_t bq = quantize_f2_unclamped(edge_def[ei].ax[k]);
        bool var = false;
        for (size_t ex = 0; ex < n_ext_p; ex++) {
          if (quantize_f2_unclamped(edge_ext[ei * n_ext_p + ex].ax[k]) != bq) {
            var = true;
            break;
          }
        }
        if (bq != 0 || var) {
          kept_ax_idx[n_kept] = (int32_t)(tgt_ax_base + k);
          base_ax_q[n_kept] = bq;
          n_kept++;
        }
      }

      uint32_t ax_var_idx = 0xFFFFFFFFu;
      if (n_kept > 0 && n_ext_p > 0) {
        for (size_t ex = 0; ex < n_ext_p; ex++) {
          bool any = false;
          for (uint16_t k = 0; k < na; k++) {
            int32_t bq = quantize_f2_unclamped(edge_def[ei].ax[k]);
            if (quantize_f2_unclamped(edge_ext[ei * n_ext_p + ex].ax[k]) != bq) {
              any = true;
              break;
            }
          }
          if (any) {
            if (n_ax_regs >= 64u) {
              snprintf(stats.error_msg, sizeof(stats.error_msg),
                       "composite gid %u exceeded 64 axis variation regions", g);
              ok = false;
              break;
            }
            int16_t s = (ex & 1u) ? 16384 : -16384;
            mivs_region_axis_t rax = {
                .axis_index = axis_base + (uint16_t)(ex >> 1),
                .start_q = (s > 0) ? 0 : -16384,
                .peak_q = s,
                .end_q = (s > 0) ? 16384 : 0,
            };
            uint16_t rid = mivs_intern_region(&mivs, &rax, 1);
            if (rid == UINT16_MAX) { ok = false; break; }
            ax_reg_idx[n_ax_regs] = rid;
            active_ext_for_ax[n_ax_regs] = (uint16_t)ex;
            n_ax_regs++;
          }
        }
        if (ok && n_ax_regs > 0) {
          int32_t *deltas = (int32_t *)malloc((size_t)n_ax_regs * n_kept * sizeof(int32_t));
          if (!deltas) {
            ok = false;
          } else {
            for (uint16_t r = 0; r < n_ax_regs; r++) {
              size_t ex = active_ext_for_ax[r];
              size_t ji = 0;
              for (uint16_t k = 0; k < na; k++) {
                int32_t bq = quantize_f2_unclamped(edge_def[ei].ax[k]);
                bool keep = (bq != 0);
                if (!keep) {
                  for (size_t ex2 = 0; ex2 < n_ext_p; ex2++) {
                    if (quantize_f2_unclamped(edge_ext[ei * n_ext_p + ex2].ax[k]) != bq) {
                      keep = true; break;
                    }
                  }
                }
                if (keep) {
                  int32_t eq = quantize_f2_unclamped(edge_ext[ei * n_ext_p + ex].ax[k]);
                  deltas[(size_t)r * n_kept + ji] = eq - bq;
                  ji++;
                }
              }
            }
            ax_var_idx = mivs_add_item(&mivs, ax_reg_idx, n_ax_regs, deltas, n_kept);
            free(deltas);
            if (ax_var_idx == 0xFFFFFFFFu) ok = false;
          }
        }
      }

      uint32_t ax_list_idx = 0;
      if (ok && n_kept > 0) {
        ax_list_idx = axis_pool_intern(&axpool, kept_ax_idx, n_kept);
        if (ax_list_idx == UINT32_MAX) ok = false;
      }

      /* 2. Transform (translateX, translateY, rotation, optional tCenterX/Y) */
      double screw_tx = 0, screw_ty = 0, screw_rot = 0, screw_cx = 0, screw_cy = 0, screw_dth = 0;
      uint16_t screw_ext = 0;
      /* Check if ed is literally a direct subpart of comp matching tsub_in_P */
      bool direct_node = false;
      for (uint16_t s = 0; s < comp->n_sub; s++) {
        if (hvgl_le32(comp->subparts_le + s * 8u) == ed->target_pidx &&
            hvgl_le16(comp->subparts_le + s * 8u + 4u) == ed->tsub_in_P) {
          direct_node = true;
          break;
        }
      }

      bool use_screw = direct_node && try_extract_direct_screw(
          comp, ed->tsub_in_P, tol, &screw_tx, &screw_ty, &screw_rot,
          &screw_cx, &screw_cy, &screw_ext, &screw_dth);

      int16_t tx0 = 0, ty0 = 0, rot0 = 0, tcx0 = 0, tcy0 = 0;
      bool has_tx = false, has_ty = false, has_rot = false, has_tcx = false, has_tcy = false;
      uint32_t tr_var_idx = 0xFFFFFFFFu;

      if (use_screw) {
        tx0 = ot_round_i16(screw_tx);
        ty0 = ot_round_i16(screw_ty);
        tcx0 = ot_round_i16(screw_cx);
        tcy0 = ot_round_i16(screw_cy);
        rot0 = 0;
        has_tx = (tx0 != 0);
        has_ty = (ty0 != 0);
        has_tcx = (tcx0 != 0);
        has_tcy = (tcy0 != 0);
        has_rot = true;

        int32_t r_delta = (int32_t)ot_f4dot12(screw_dth / M_PI);
        int16_t s = (screw_ext & 1u) ? 16384 : -16384;
        mivs_region_axis_t rax = {
            .axis_index = axis_base + (uint16_t)(screw_ext >> 1),
            .start_q = (s > 0) ? 0 : -16384,
            .peak_q = s,
            .end_q = (s > 0) ? 16384 : 0,
        };
        uint16_t rid = mivs_intern_region(&mivs, &rax, 1);
        if (rid == UINT16_MAX) { ok = false; break; }
        int32_t sd[5] = {0, 0, 0, 0, 0};
        size_t rot_slot = (has_tx ? 1u : 0u) + (has_ty ? 1u : 0u);
        size_t ntcomp = rot_slot + 1u + (has_tcx ? 1u : 0u) + (has_tcy ? 1u : 0u);
        sd[rot_slot] = r_delta;
        tr_var_idx = mivs_add_item(&mivs, &rid, 1, sd, ntcomp);
        if (tr_var_idx == 0xFFFFFFFFu) { ok = false; break; }
      } else {
        /* General affine rigid path (tx, ty, optional rot with adaptive 1D refinement for root/small comps) */
        double def_tx = edge_def[ei].mat[4];
        double def_ty = edge_def[ei].mat[5];
        double def_th = remainder(atan2(edge_def[ei].mat[1], edge_def[ei].mat[0]), 2.0 * M_PI);
        tx0 = ot_round_i16(def_tx);
        ty0 = ot_round_i16(def_ty);
        rot0 = ot_f4dot12(def_th / M_PI);

        typedef struct {
          uint16_t rid;
          int32_t dtx, dty, drot;
        } tr_reg_delta_t;
        tr_reg_delta_t tregs[128];
        size_t n_tregs = 0;
        bool any_tx_v = false, any_ty_v = false, any_rot_v = false;

        for (size_t ex = 0; ex < n_ext_p; ex++) {
          double ex_tx = edge_ext[ei * n_ext_p + ex].mat[4];
          double ex_ty = edge_ext[ei * n_ext_p + ex].mat[5];
          double raw_th = atan2(edge_ext[ei * n_ext_p + ex].mat[1],
                                edge_ext[ei * n_ext_p + ex].mat[0]);
          double th = def_th + remainder(raw_th - def_th, 2.0 * M_PI);
          int32_t dtx = ot_round_i32(ex_tx) - (int32_t)tx0;
          int32_t dty = ot_round_i32(ex_ty) - (int32_t)ty0;
          int32_t drot = (int32_t)ot_f4dot12(th / M_PI) - (int32_t)rot0;
          if (dtx != 0 || dty != 0 || drot != 0) {
            if (n_tregs >= 128u) {
              snprintf(stats.error_msg, sizeof(stats.error_msg),
                       "composite gid %u exceeded 128 transform variation regions", g);
              ok = false;
              break;
            }
            if (dtx != 0) any_tx_v = true;
            if (dty != 0) any_ty_v = true;
            if (drot != 0) any_rot_v = true;
            int16_t s = (ex & 1u) ? 16384 : -16384;
            mivs_region_axis_t rax = {
                .axis_index = axis_base + (uint16_t)(ex >> 1),
                .start_q = (s > 0) ? 0 : -16384,
                .peak_q = s,
                .end_q = (s > 0) ? 16384 : 0,
            };
            uint16_t rid = mivs_intern_region(&mivs, &rax, 1);
            if (rid == UINT16_MAX) { ok = false; break; }
            tregs[n_tregs++] = (tr_reg_delta_t){rid, dtx, dty, drot};
          }
        }

        /* Adaptive 1D midpoint check when rotation varies on root/small composites */
        if (ok && any_rot_v && a_p <= 4u) {
          for (size_t ex = 0; ex < n_ext_p && n_tregs + 3u < 128u && ok; ex++) {
            double c_steps[3] = {0.5, 0.25, 0.75};
            double lo_steps[3] = {0.0, 0.0, 0.5};
            double hi_steps[3] = {1.0, 0.5, 1.0};
            for (int si = 0; si < 3 && ok; si++) {
              double frac = c_steps[si];
              double sign = (ex & 1u) ? 1.0 : -1.0;
              memset(prop_axes, 0, comp->n_all_ax * sizeof(double));
              for (uint16_t m = 0; m < comp->n_all_sub; m++) {
                hvgl_mat_identity(prop_mats + (size_t)m * 6u);
              }
              prop_axes[ex >> 1] = sign * frac;
              if (!prop_comp_tree_rec(font, pidx, 0, 0, comp->n_all_sub, comp->n_all_ax,
                                      0, stop_flags, prop_axes, prop_mats)) {
                ok = false;
                break;
              }
              const double *mm = prop_mats + (size_t)(1u + ed->tsub_in_P) * 6u;
              double ext_tx = mm[4], ext_ty = mm[5];
              double ext_th = def_th + remainder(atan2(mm[1], mm[0]) - def_th, 2.0 * M_PI);

              p_coords[axis_base + (ex >> 1)] = sign * frac;
              double ptx = tx0, pty = ty0, prot_q = rot0;
              for (size_t r = 0; r < n_tregs; r++) {
                double sc = eval_region_scalar(&mivs.regions[tregs[r].rid], p_coords, axis_base + a_p);
                ptx += sc * tregs[r].dtx;
                pty += sc * tregs[r].dty;
                prot_q += sc * tregs[r].drot;
              }
              p_coords[axis_base + (ex >> 1)] = 0.0;
              double ex_rq = (double)ot_f4dot12(ext_th / M_PI);
              if (fabs(ext_tx - ptx) > tol || fabs(ext_ty - pty) > tol ||
                  fabs(ex_rq - prot_q) > 2.0) {
                int32_t dtx = ot_round_i32(ext_tx - ptx);
                int32_t dty = ot_round_i32(ext_ty - pty);
                int32_t drot = ot_round_i32(ex_rq - prot_q);
                if (dtx != 0 || dty != 0 || drot != 0) {
                  if (dtx != 0) any_tx_v = true;
                  if (dty != 0) any_ty_v = true;
                  if (drot != 0) any_rot_v = true;
                  int16_t st = ot_f2dot14(sign > 0 ? lo_steps[si] : -hi_steps[si]);
                  int16_t pk = ot_f2dot14(sign * frac);
                  int16_t en = ot_f2dot14(sign > 0 ? hi_steps[si] : -lo_steps[si]);
                  mivs_region_axis_t rax = {axis_base + (uint16_t)(ex >> 1), st, pk, en};
                  uint16_t rid = mivs_intern_region(&mivs, &rax, 1);
                  if (rid == UINT16_MAX) { ok = false; break; }
                  tregs[n_tregs++] = (tr_reg_delta_t){rid, dtx, dty, drot};
                }
              }
            }
          }
        }

        has_tx = (tx0 != 0) || any_tx_v;
        has_ty = (ty0 != 0) || any_ty_v;
        has_rot = (rot0 != 0) || any_rot_v;
        size_t ntcomp = (has_tx ? 1u : 0u) + (has_ty ? 1u : 0u) + (has_rot ? 1u : 0u);
        if (ok && n_tregs > 0 && ntcomp > 0) {
          uint16_t rids[128];
          int32_t *td = (int32_t *)malloc(n_tregs * ntcomp * sizeof(int32_t));
          if (!td) {
            ok = false;
          } else {
            for (size_t r = 0; r < n_tregs; r++) {
              rids[r] = tregs[r].rid;
              size_t c = 0;
              if (has_tx) td[r * ntcomp + c++] = tregs[r].dtx;
              if (has_ty) td[r * ntcomp + c++] = tregs[r].dty;
              if (has_rot) td[r * ntcomp + c++] = tregs[r].drot;
            }
            tr_var_idx = mivs_add_item(&mivs, rids, (uint16_t)n_tregs, td, ntcomp);
            free(td);
            if (tr_var_idx == 0xFFFFFFFFu) ok = false;
          }
        }
      }

      if (!ok) break;

      /* Encode VarComponent record */
      uint32_t flags = (1u << 0); /* RESET_UNSPECIFIED_AXES */
      if (n_kept > 0) flags |= (1u << 1);
      if (ax_var_idx != 0xFFFFFFFFu) flags |= (1u << 2);
      if (tr_var_idx != 0xFFFFFFFFu) flags |= (1u << 3);
      if (has_tx) flags |= (1u << 4);
      if (has_ty) flags |= (1u << 5);
      if (has_rot) flags |= (1u << 6);
      if (has_tcx) flags |= (1u << 10);
      if (has_tcy) flags |= (1u << 11);

      ot_write_uint32var(grec, flags);
      ot_buf_u16(grec, ed->target_gid);
      if (flags & (1u << 1)) {
        ot_write_uint32var(grec, ax_list_idx);
        ot_write_packed_deltas(grec, base_ax_q, n_kept, true);
      }
      if (flags & (1u << 2)) ot_write_uint32var(grec, ax_var_idx);
      if (flags & (1u << 3)) ot_write_uint32var(grec, tr_var_idx);
      if (flags & (1u << 4)) ot_buf_i16(grec, tx0);
      if (flags & (1u << 5)) ot_buf_i16(grec, ty0);
      if (flags & (1u << 6)) ot_buf_i16(grec, rot0);
      if (flags & (1u << 10)) ot_buf_i16(grec, tcx0);
      if (flags & (1u << 11)) ot_buf_i16(grec, tcy0);
    }

    free(p_coords);
    free(edge_def);
    free(edge_ext);
    free(edges.items);
  }

  free(prop_axes);
  free(prop_mats);
  free(stop_flags);
  free(reach);
  free(part_to_gid);
  free(gid_to_part);
  free(gvar_offs);
  hvgl_ws_free(&ws);
  hvgl_outline_free(&ol);

  /* ---- Assemble VARC table ---- */
  ot_buf_t varc_tbl;
  ot_buf_init(&varc_tbl);
  if (ok) {
    ot_buf_u16(&varc_tbl, 1); /* majorVersion */
    ot_buf_u16(&varc_tbl, 0); /* minorVersion */
    ot_buf_u32(&varc_tbl, 0); /* +4 coverage */
    ot_buf_u32(&varc_tbl, 0); /* +8 varStore */
    ot_buf_u32(&varc_tbl, 0); /* +12 conditionList */
    ot_buf_u32(&varc_tbl, 0); /* +16 axisIndicesList */
    ot_buf_u32(&varc_tbl, 0); /* +20 glyphRecords */

    /* Coverage */
    ot_buf_patch_u32(&varc_tbl, 4u, (uint32_t)varc_tbl.len);
    ot_write_coverage(&varc_tbl, cov_gids, n_cov);

    /* MultiItemVariationStore */
    ot_buf_patch_u32(&varc_tbl, 8u, (uint32_t)varc_tbl.len);
    mivs_serialize(&mivs, &varc_tbl);

    /* Empty ConditionList (uint32 count = 0) */
    ot_buf_patch_u32(&varc_tbl, 12u, (uint32_t)varc_tbl.len);
    ot_buf_u32(&varc_tbl, 0);

    /* axisIndicesList */
    ot_buf_patch_u32(&varc_tbl, 16u, (uint32_t)varc_tbl.len);
    const uint8_t **aptrs = (const uint8_t **)malloc((axpool.count ? axpool.count : 1) * sizeof(*aptrs));
    size_t *alens = (size_t *)malloc((axpool.count ? axpool.count : 1) * sizeof(*alens));
    if (!aptrs || !alens) ok = false;
    else {
      for (size_t i = 0; i < axpool.count; i++) {
        aptrs[i] = axpool.entries[i].encoded.data;
        alens[i] = axpool.entries[i].encoded.len;
      }
      ot_write_cff2_index(&varc_tbl, aptrs, alens, axpool.count);
    }
    free(aptrs);
    free(alens);

    /* glyphRecords */
    ot_buf_patch_u32(&varc_tbl, 20u, (uint32_t)varc_tbl.len);
    const uint8_t **gptrs = (const uint8_t **)malloc((n_cov ? n_cov : 1) * sizeof(*gptrs));
    size_t *glens = (size_t *)malloc((n_cov ? n_cov : 1) * sizeof(*glens));
    if (!gptrs || !glens) ok = false;
    else {
      for (size_t i = 0; i < n_cov; i++) {
        if (glyph_recs[i].error) { ok = false; break; }
        gptrs[i] = glyph_recs[i].data;
        glens[i] = glyph_recs[i].len;
      }
      if (ok) ot_write_cff2_index(&varc_tbl, gptrs, glens, n_cov);
    }
    free(gptrs);
    free(glens);

    if (varc_tbl.error) ok = false;
  }

  for (size_t i = 0; i < n_cov; i++) ot_buf_free(&glyph_recs[i]);
  free(glyph_recs);
  free(cov_gids);

  stats.unique_axis_lists = (uint32_t)axpool.count;
  stats.unique_regions = (uint32_t)mivs.n_regions;
  stats.var_data_tables = (uint32_t)mivs.n_datasets;

  mivs_free(&mivs);
  axis_pool_free(&axpool);

  if (ok) {
    stats.glyf_size = glyf_buf.len;
    stats.loca_size = loca_buf.len;
    stats.gvar_size = gvar_tbl.len;
    stats.varc_size = varc_tbl.len;

    size_t glyf_l = 0, loca_l = 0, gvar_l = 0, varc_l = 0;
    uint8_t *glyf_p = ot_buf_detach(&glyf_buf, &glyf_l);
    uint8_t *loca_p = ot_buf_detach(&loca_buf, &loca_l);
    uint8_t *gvar_p = (total_gvar_axes > 0) ? ot_buf_detach(&gvar_tbl, &gvar_l) : NULL;
    uint8_t *varc_p = ot_buf_detach(&varc_tbl, &varc_l);

    if (!glyf_p || !loca_p || !varc_p || (total_gvar_axes > 0 && !gvar_p)) {
      ok = false;
    } else {
      if (sfnt_set_table_shared(col, SFNT_TAG('g', 'l', 'y', 'f'), glyf_p, glyf_l)) {
        glyf_p = NULL;
      } else {
        ok = false;
      }
      if (ok && sfnt_set_table_shared(col, SFNT_TAG('l', 'o', 'c', 'a'), loca_p, loca_l)) {
        loca_p = NULL;
      } else {
        ok = false;
      }
      if (ok && sfnt_set_table_shared(col, SFNT_TAG('V', 'A', 'R', 'C'), varc_p, varc_l)) {
        varc_p = NULL;
      } else {
        ok = false;
      }
      if (ok && total_gvar_axes > 0) {
        if (sfnt_set_table_shared(col, SFNT_TAG('g', 'v', 'a', 'r'), gvar_p, gvar_l)) {
          gvar_p = NULL;
        } else {
          ok = false;
        }
      }
    }
    free(glyf_p); free(loca_p); free(gvar_p); free(varc_p);

    if (ok) {
      sfnt_drop_table(col, SFNT_TAG('h', 'v', 'g', 'l'));
      sfnt_drop_table(col, SFNT_TAG('h', 'v', 'p', 'm'));
      if (!sfnt_patch_head_and_maxp(col, total_glyphs,
                                    bbox.max_points,
                                    bbox.max_contours,
                                    bbox.has_bbox ? bbox.x_min : 0,
                                    bbox.has_bbox ? bbox.y_min : 0,
                                    bbox.has_bbox ? bbox.x_max : 0,
                                    bbox.has_bbox ? bbox.y_max : 0,
                                    extra_lsbs, extra_cnt, true)) {
        snprintf(stats.error_msg, sizeof(stats.error_msg),
                 "failed patching head/maxp/hmtx/vmtx/post tables");
        ok = false;
      } else if (total_gvar_axes > num_fvar_axes &&
                 !sfnt_extend_var_axes(col, (uint16_t)num_fvar_axes, total_gvar_axes)) {
        snprintf(stats.error_msg, sizeof(stats.error_msg),
                 "failed extending fvar/avar/HVAR axes from %zu to %u",
                 num_fvar_axes, (unsigned)total_gvar_axes);
        ok = false;
      } else if (!sfnt_ensure_win_cmap(col)) {
        snprintf(stats.error_msg, sizeof(stats.error_msg), "failed patching cmap table");
        ok = false;
      }
    }
  } else if (stats.error_msg[0] == '\0') {
    snprintf(stats.error_msg, sizeof(stats.error_msg), "VARC compilation failed");
  }

  free(extra_lsbs);
  ot_buf_free(&glyf_buf);
  ot_buf_free(&loca_buf);
  ot_buf_free(&gvar_data);
  ot_buf_free(&gvar_tbl);
  ot_buf_free(&varc_tbl);
  if (out_stats) *out_stats = stats;
  return ok;
}
