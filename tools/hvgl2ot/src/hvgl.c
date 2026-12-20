/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "hvgl.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HVGL_MAX_PARTS (1u << 24)
#define HVGL_MAX_DEPTH 50u
#define HVGL_MAX_VISITS 100000u
#define HVGL_EPS (DBL_EPSILON * 1e6)

static inline double hvgl_f64(const uint8_t *p) {
  uint64_t u = (uint64_t)hvgl_le32(p) | ((uint64_t)hvgl_le32(p + 4) << 32);
  double d;
  memcpy(&d, &u, sizeof(d));
  return d;
}

void hvgl_mat_mul(double out[6], const double a[6], const double b[6]) {
  double r[6];
  r[0] = a[0] * b[0] + a[1] * b[2];
  r[1] = a[0] * b[1] + a[1] * b[3];
  r[2] = a[2] * b[0] + a[3] * b[2];
  r[3] = a[2] * b[1] + a[3] * b[3];
  r[4] = a[4] * b[0] + a[5] * b[2] + b[4];
  r[5] = a[4] * b[1] + a[5] * b[3] + b[5];
  memcpy(out, r, sizeof(r));
}

void hvgl_mat_rot(double out[6], double theta) {
  if (theta == 0.0) {
    hvgl_mat_identity(out);
    return;
  }
  double c = cos(theta);
  double s = sin(theta);
  out[0] = c;
  out[1] = s;
  out[2] = -s;
  out[3] = c;
  out[4] = 0.0;
  out[5] = 0.0;
}

static void hvgl_mat_trans(double out[6], double tx, double ty) {
  out[0] = 1.0; out[1] = 0.0;
  out[2] = 0.0; out[3] = 1.0;
  out[4] = tx;  out[5] = ty;
}

void hvgl_compute_screw_step(double weight, double rot_delta, double dx,
                             double dy, double out[6]) {
  if (!isfinite(weight) || !isfinite(rot_delta) || !isfinite(dx) || !isfinite(dy)) {
    hvgl_mat_identity(out);
    return;
  }
  double dth = remainder(rot_delta, 2.0 * M_PI);
  if (fabs(dth) > HVGL_EPS) {
    double cd = cos(dth);
    double sd = sin(dth);
    double ar = 1.0 - cd;
    double ai = -sd;
    double denom = ar * ar + ai * ai;
    if (!(denom > 0.0) || !isfinite(denom)) {
      hvgl_mat_trans(out, weight * dx, weight * dy);
      return;
    }
    double cx = (dx * ar + dy * ai) / denom;
    double cy = (dy * ar - dx * ai) / denom;
    double tm[6], rm[6], tp[6], tmp[6];
    hvgl_mat_trans(tm, -cx, -cy);
    hvgl_mat_rot(rm, weight * dth);
    hvgl_mat_trans(tp, cx, cy);
    hvgl_mat_mul(tmp, tm, rm);
    hvgl_mat_mul(out, tmp, tp);
  } else {
    hvgl_mat_trans(out, weight * dx, weight * dy);
  }
}

bool hvgl_open(const uint8_t *hvgl_data, size_t hvgl_len,
               const uint8_t *hvpm_data, size_t hvpm_len, hvgl_font_t *out) {
  memset(out, 0, sizeof(*out));
  if (!hvgl_data || hvgl_len <= 24) return false;

  uint16_t major = hvgl_le16(hvgl_data + 0);
  uint16_t minor = hvgl_le16(hvgl_data + 2);
  if (major != 3 || minor == 0) return false;

  uint32_t flags = hvgl_le32(hvgl_data + 4);
  uint32_t part_count = hvgl_le32(hvgl_data + 8);
  uint32_t part_tbl_off = hvgl_le32(hvgl_data + 12);
  uint32_t glyph_count = hvgl_le32(hvgl_data + 16);

  if (part_count > HVGL_MAX_PARTS || part_tbl_off > hvgl_len || part_count < glyph_count) {
    return false;
  }
  if (((uint64_t)part_count + 1u) * 4u > hvgl_len - part_tbl_off) return false;

  const uint8_t *part_tbl = hvgl_data + part_tbl_off;
  uint64_t tbl_min = ((uint64_t)part_count + 1u) * 4u;
  uint64_t tbl_avail = (uint64_t)(hvgl_len - part_tbl_off);
  uint32_t prev_off = 0;
  for (uint32_t i = 0; i <= part_count; i++) {
    uint32_t off = hvgl_le32(part_tbl + (size_t)i * 4u);
    if ((off & 1u) != 0 || (uint64_t)off < tbl_min || (uint64_t)off > tbl_avail) {
      return false;
    }
    if (i > 0 && off < prev_off) return false;
    prev_off = off;
  }

  out->data = hvgl_data;
  out->length = hvgl_len;
  out->major = major;
  out->minor = minor;
  out->flags = flags;
  out->part_count = part_count;
  out->part_table_offset = part_tbl_off;
  out->glyph_count = glyph_count;
  out->part_table = part_tbl;

  if (hvpm_data && hvpm_len > 0) {
    if (hvpm_len <= 8) {
      memset(out, 0, sizeof(*out));
      return false;
    }
    if (hvgl_le16(hvpm_data) != 1) {
      memset(out, 0, sizeof(*out));
      return false;
    }
    uint32_t map_off = hvgl_le32(hvpm_data + 4);
    if (map_off > hvpm_len || hvpm_len - map_off < 4) {
      memset(out, 0, sizeof(*out));
      return false;
    }
    uint32_t rcnt = hvgl_le32(hvpm_data + map_off);
    if ((uint64_t)rcnt * 12u > hvpm_len - ((size_t)map_off + 4u)) {
      memset(out, 0, sizeof(*out));
      return false;
    }
    const uint8_t *rp = hvpm_data + map_off + 4;
    uint32_t prev_end = 0;
    for (uint32_t i = 0; i < rcnt; i++) {
      uint32_t sg = hvgl_le32(rp + (size_t)i * 12u);
      uint32_t eg = hvgl_le32(rp + (size_t)i * 12u + 4u);
      uint32_t sp = hvgl_le32(rp + (size_t)i * 12u + 8u);
      if ((i > 0 && sg <= prev_end) || eg < sg) {
        memset(out, 0, sizeof(*out));
        return false;
      }
      if ((uint64_t)sp + (uint64_t)(eg - sg) >= part_count) {
        memset(out, 0, sizeof(*out));
        return false;
      }
      prev_end = eg;
    }
    out->hvpm_ranges_le = rp;
    out->hvpm_range_count = rcnt;
  }

  out->cached_parts = (hvgl_part_t *)calloc(part_count ? part_count : 1,
                                            sizeof(hvgl_part_t));
  out->cached_valid = (uint8_t *)calloc(part_count ? part_count : 1, 1);
  if (!out->cached_parts || !out->cached_valid) {
    hvgl_close(out);
    return false;
  }
  return true;
}

void hvgl_close(hvgl_font_t *font) {
  if (!font) return;
  free(font->cached_parts);
  free(font->cached_valid);
  memset(font, 0, sizeof(*font));
}

uint32_t hvgl_glyph_to_part(const hvgl_font_t *font, uint32_t gid) {
  if (!font || gid >= font->glyph_count) return UINT32_MAX;
  if (font->hvpm_range_count == 0) return gid;
  uint32_t lo = 0;
  uint32_t hi = font->hvpm_range_count - 1;
  while (lo < hi) {
    uint32_t mid = lo + (hi - lo + 1) / 2;
    uint32_t sg = hvgl_le32(font->hvpm_ranges_le + (size_t)mid * 12);
    if (gid >= sg) lo = mid;
    else hi = mid - 1;
  }
  const uint8_t *r = font->hvpm_ranges_le + (size_t)hi * 12;
  uint32_t sg = hvgl_le32(r);
  uint32_t eg = hvgl_le32(r + 4);
  uint32_t sp = hvgl_le32(r + 8);
  if (gid >= sg && gid <= eg) return sp + (gid - sg);
  return UINT32_MAX;
}

static bool parse_shape_record(const uint8_t *p, size_t sz, hvgl_part_t *part) {
  if (sz < 8) return false;
  uint16_t n_ax = hvgl_le16(p + 2);
  uint16_t n_cnt = hvgl_le16(p + 4);
  uint16_t n_pts = hvgl_le16(p + 6);
  uint64_t off1 = 8u + 2u * (uint64_t)n_cnt;
  uint64_t off2 = (off1 + (uint64_t)n_pts + 7u) & ~(uint64_t)7u;
  uint64_t off3 = off2 + 32u * (uint64_t)n_pts;
  uint64_t end = off3 + 64u * (uint64_t)n_ax * (uint64_t)n_pts;
  if (end != sz) return false;

  uint32_t sum = 0;
  for (uint16_t i = 0; i < n_cnt; i++) {
    sum += hvgl_le16(p + 8u + 2u * i);
  }
  if (sum != n_pts) return false;

  for (uint16_t i = 0; i < n_pts; i++) {
    if (p[off1 + i] >= 4) return false;
  }

  part->is_empty = false;
  part->is_composite = false;
  part->u.shape = (hvgl_shape_t){
      .n_ax = n_ax,
      .n_cnt = n_cnt,
      .n_pts = n_pts,
      .contour_counts_le16 = p + 8u,
      .blend_types = p + off1,
      .base_pts_le64 = p + off2,
      .ext_deltas_le64 = p + off3,
  };
  return true;
}

static bool parse_composite_record(const hvgl_font_t *font, const uint8_t *p,
                                   size_t sz, hvgl_part_t *part) {
  if (sz < 36) return false;
  hvgl_composite_t c;
  memset(&c, 0, sizeof(c));
  c.n_ax = hvgl_le16(p + 2);
  c.n_sub = hvgl_le16(p + 4);
  c.n_all_sub = hvgl_le16(p + 6);
  c.n_all_ax = hvgl_le16(p + 8);
  c.max_ext = hvgl_le16(p + 10);
  c.n_def_ax = hvgl_le16(p + 12);
  c.n_ext_ax = hvgl_le16(p + 14);
  c.n_def_tr = hvgl_le16(p + 16);
  c.n_def_rot = hvgl_le16(p + 18);
  c.n_ext_tr = hvgl_le16(p + 20);
  c.n_ext_rot = hvgl_le16(p + 22);

  size_t o_sub = (size_t)hvgl_le16(p + 24) * 4u;
  size_t o_axidx = (size_t)hvgl_le16(p + 26) * 4u;
  size_t o_defax = (size_t)hvgl_le16(p + 28) * 4u;
  size_t o_extax = (size_t)hvgl_le16(p + 30) * 4u;
  size_t o_tr = (size_t)hvgl_le16(p + 32) * 4u;
  size_t o_rot = (size_t)hvgl_le16(p + 34) * 4u;

  if (c.n_all_sub == 0 || c.n_ax > c.n_all_ax || c.n_sub >= c.n_all_sub) {
    return false;
  }
  uint32_t rem_ax = c.n_all_ax - c.n_ax;
  uint32_t rem_sub = c.n_all_sub - 1;
  uint32_t two_ax = 2u * c.n_ax;
  if (c.n_def_ax > rem_ax || (uint64_t)c.n_ext_ax > (uint64_t)rem_ax * two_ax) {
    return false;
  }
  if (c.n_def_tr > rem_sub || c.n_def_rot > rem_sub) return false;
  if ((uint64_t)c.n_ext_tr > (uint64_t)rem_sub * two_ax ||
      (uint64_t)c.n_ext_rot > (uint64_t)rem_sub * two_ax ||
      c.max_ext > 2u * c.n_all_ax) {
    return false;
  }

  /* Subparts */
  if (o_sub + (size_t)c.n_sub * 8u > sz) return false;
  c.subparts_le = p + o_sub;
  for (uint16_t s = 0; s < c.n_sub; s++) {
    uint32_t pidx = hvgl_le32(c.subparts_le + (size_t)s * 8u);
    uint16_t tsub = hvgl_le16(c.subparts_le + (size_t)s * 8u + 4);
    uint16_t tax = hvgl_le16(c.subparts_le + (size_t)s * 8u + 6);
    if (pidx >= font->part_count || tsub >= rem_sub || tax >= rem_ax) {
      return false;
    }
  }

  /* Axis indices CSR */
  size_t rows_bytes = (size_t)(two_ax + 1u) * 2u;
  size_t defax_idx_bytes = (size_t)c.n_def_ax * 2u;
  size_t extax_idx_bytes = (size_t)c.n_ext_ax * 2u;
  if (o_axidx + rows_bytes + defax_idx_bytes + extax_idx_bytes > sz) {
    return false;
  }
  c.row_offsets_le16 = p + o_axidx;
  c.def_ax_idx_le16 = c.row_offsets_le16 + rows_bytes;
  c.ext_ax_idx_le16 = c.def_ax_idx_le16 + defax_idx_bytes;

  uint16_t prev_r = 0;
  for (uint32_t e = 0; e <= two_ax; e++) {
    uint16_t r = hvgl_le16(c.row_offsets_le16 + e * 2u);
    if (r < prev_r || r > c.n_ext_ax) return false;
    prev_r = r;
  }
  if (prev_r != c.n_ext_ax) return false;
  for (uint16_t i = 0; i < c.n_def_ax; i++) {
    if (hvgl_le16(c.def_ax_idx_le16 + i * 2u) >= rem_ax) return false;
  }
  for (uint16_t i = 0; i < c.n_ext_ax; i++) {
    if (hvgl_le16(c.ext_ax_idx_le16 + i * 2u) >= rem_ax) return false;
  }

  /* Axis values */
  if (o_defax + (size_t)c.n_def_ax * 4u > sz) return false;
  if (o_extax + (size_t)c.n_ext_ax * 4u > sz) return false;
  c.def_ax_val_le32 = p + o_defax;
  c.ext_ax_val_le32 = p + o_extax;

  /* Translations */
  size_t deftr_bytes = (size_t)c.n_def_tr * 8u;
  size_t exttr_bytes = (size_t)c.n_ext_tr * 8u;
  size_t exttr_kbytes = (size_t)c.n_ext_tr * 4u;
  size_t deftr_kbytes = (size_t)c.n_def_tr * 2u;
  if (o_tr > sz || deftr_bytes + exttr_bytes + exttr_kbytes + deftr_kbytes > sz - o_tr) {
    return false;
  }
  c.def_tr_le32 = p + o_tr;
  c.ext_tr_le32 = c.def_tr_le32 + deftr_bytes;
  c.ext_tr_keys_le16 = c.ext_tr_le32 + exttr_bytes;
  c.def_tr_keys_le16 = c.ext_tr_keys_le16 + exttr_kbytes;

  /* Rotations */
  size_t defrot_bytes = (size_t)c.n_def_rot * 4u;
  size_t extrot_bytes = (size_t)c.n_ext_rot * 4u;
  size_t extrot_kbytes = (size_t)c.n_ext_rot * 4u;
  size_t defrot_kbytes = (size_t)c.n_def_rot * 2u;
  if (o_rot > sz || defrot_bytes + extrot_bytes + extrot_kbytes + defrot_kbytes > sz - o_rot) {
    return false;
  }
  c.def_rot_le32 = p + o_rot;
  c.ext_rot_le32 = c.def_rot_le32 + defrot_bytes;
  c.ext_rot_keys_le16 = c.ext_rot_le32 + extrot_bytes;
  c.def_rot_keys_le16 = c.ext_rot_keys_le16 + extrot_kbytes;

  /* Validate transform & rotation key bounds and ascending ordering */
  for (uint16_t i = 0; i < c.n_def_tr; i++) {
    uint16_t sk = hvgl_le16(c.def_tr_keys_le16 + (size_t)i * 2u);
    if (sk >= rem_sub) return false;
    if (i > 0 && sk <= hvgl_le16(c.def_tr_keys_le16 + (size_t)(i - 1u) * 2u)) return false;
  }
  for (uint16_t i = 0; i < c.n_def_rot; i++) {
    uint16_t sk = hvgl_le16(c.def_rot_keys_le16 + (size_t)i * 2u);
    if (sk >= rem_sub) return false;
    if (i > 0 && sk <= hvgl_le16(c.def_rot_keys_le16 + (size_t)(i - 1u) * 2u)) return false;
  }
  for (uint16_t i = 0; i < c.n_ext_tr; i++) {
    uint16_t sk = hvgl_le16(c.ext_tr_keys_le16 + (size_t)i * 4u);
    uint16_t ex = hvgl_le16(c.ext_tr_keys_le16 + (size_t)i * 4u + 2u);
    if (sk >= rem_sub || ex >= two_ax) return false;
    if (i > 0) {
      uint16_t psk = hvgl_le16(c.ext_tr_keys_le16 + (size_t)(i - 1u) * 4u);
      uint16_t pex = hvgl_le16(c.ext_tr_keys_le16 + (size_t)(i - 1u) * 4u + 2u);
      if (sk < psk || (sk == psk && ex <= pex)) return false;
    }
  }
  for (uint16_t i = 0; i < c.n_ext_rot; i++) {
    uint16_t sk = hvgl_le16(c.ext_rot_keys_le16 + (size_t)i * 4u);
    uint16_t ex = hvgl_le16(c.ext_rot_keys_le16 + (size_t)i * 4u + 2u);
    if (sk >= rem_sub || ex >= two_ax) return false;
    if (i > 0) {
      uint16_t psk = hvgl_le16(c.ext_rot_keys_le16 + (size_t)(i - 1u) * 4u);
      uint16_t pex = hvgl_le16(c.ext_rot_keys_le16 + (size_t)(i - 1u) * 4u + 2u);
      if (sk < psk || (sk == psk && ex <= pex)) return false;
    }
  }

  part->is_empty = false;
  part->is_composite = true;
  part->u.comp = c;
  return true;
}

const hvgl_part_t *hvgl_get_part(hvgl_font_t *font, uint32_t part_idx) {
  if (!font || part_idx >= font->part_count) return NULL;
  if (font->cached_valid[part_idx] == 1) return &font->cached_parts[part_idx];
  if (font->cached_valid[part_idx] == 2) return NULL;

  uint32_t o0 = hvgl_le32(font->part_table + (size_t)part_idx * 4u);
  uint32_t o1 = hvgl_le32(font->part_table + ((size_t)part_idx + 1u) * 4u);
  uint64_t tbl_min = ((uint64_t)font->part_count + 1u) * 4u;
  if ((o0 & 1u) != 0 || o1 < o0 || (uint64_t)o0 < tbl_min ||
      (uint64_t)font->part_table_offset + (uint64_t)o1 > font->length) {
    font->cached_valid[part_idx] = 2;
    return NULL;
  }
  size_t sz = (size_t)(o1 - o0);
  hvgl_part_t parsed;
  memset(&parsed, 0, sizeof(parsed));
  if (sz < 3) {
    parsed.is_empty = true;
    font->cached_parts[part_idx] = parsed;
    font->cached_valid[part_idx] = 1;
    return &font->cached_parts[part_idx];
  }
  const uint8_t *p = font->part_table + o0;
  uint16_t flags = hvgl_le16(p);
  bool ok = ((flags & 1u) == 0)
                ? parse_shape_record(p, sz, &parsed)
                : parse_composite_record(font, p, sz, &parsed);
  if (!ok) {
    font->cached_valid[part_idx] = 2;
    return NULL;
  }
  font->cached_parts[part_idx] = parsed;
  font->cached_valid[part_idx] = 1;
  return &font->cached_parts[part_idx];
}

bool hvgl_composite_overrides_ranges(const hvgl_composite_t *parent,
                                     uint32_t tsub_offset, uint32_t tax_offset,
                                     uint32_t tsub_lo, uint32_t tsub_hi_excl,
                                     uint32_t tax_lo, uint32_t tax_hi_excl) {
  if (tsub_lo < tsub_hi_excl) {
    for (uint16_t i = 0; i < parent->n_def_tr; i++) {
      uint32_t k = (uint32_t)hvgl_le16(parent->def_tr_keys_le16 + (size_t)i * 2u) + tsub_offset;
      if (k >= tsub_lo && k < tsub_hi_excl) return true;
    }
    for (uint16_t i = 0; i < parent->n_ext_tr; i++) {
      uint32_t k = (uint32_t)hvgl_le16(parent->ext_tr_keys_le16 + (size_t)i * 4u) + tsub_offset;
      if (k >= tsub_lo && k < tsub_hi_excl) return true;
    }
    for (uint16_t i = 0; i < parent->n_def_rot; i++) {
      uint32_t k = (uint32_t)hvgl_le16(parent->def_rot_keys_le16 + (size_t)i * 2u) + tsub_offset;
      if (k >= tsub_lo && k < tsub_hi_excl) return true;
    }
    for (uint16_t i = 0; i < parent->n_ext_rot; i++) {
      uint32_t k = (uint32_t)hvgl_le16(parent->ext_rot_keys_le16 + (size_t)i * 4u) + tsub_offset;
      if (k >= tsub_lo && k < tsub_hi_excl) return true;
    }
  }
  if (tax_lo < tax_hi_excl) {
    for (uint16_t i = 0; i < parent->n_def_ax; i++) {
      uint32_t k = (uint32_t)hvgl_le16(parent->def_ax_idx_le16 + (size_t)i * 2u) + tax_offset;
      if (k >= tax_lo && k < tax_hi_excl) return true;
    }
    for (uint16_t i = 0; i < parent->n_ext_ax; i++) {
      uint32_t k = (uint32_t)hvgl_le16(parent->ext_ax_idx_le16 + (size_t)i * 2u) + tax_offset;
      if (k >= tax_lo && k < tax_hi_excl) return true;
    }
  }
  return false;
}

static bool compute_depth_rec(hvgl_font_t *font, uint32_t idx, uint32_t *memo,
                              uint8_t *color, uint32_t cur_depth) {
  if (cur_depth >= HVGL_MAX_DEPTH) return false;
  if (color[idx] == 1) return false; /* Cycle detected */
  if (color[idx] == 2) return true;
  color[idx] = 1;

  const hvgl_part_t *p = hvgl_get_part(font, idx);
  if (!p) return false;
  if (p->is_empty || !p->is_composite) {
    memo[idx] = 0;
    color[idx] = 2;
    return true;
  }
  const hvgl_composite_t *c = &p->u.comp;
  uint32_t max_c = 0;
  for (uint16_t s = 0; s < c->n_sub; s++) {
    uint32_t cidx = hvgl_le32(c->subparts_le + (size_t)s * 8u);
    uint16_t tsub = hvgl_le16(c->subparts_le + (size_t)s * 8u + 4u);
    uint16_t tax = hvgl_le16(c->subparts_le + (size_t)s * 8u + 6u);
    if (!compute_depth_rec(font, cidx, memo, color, cur_depth + 1u)) return false;
    const hvgl_part_t *cp = hvgl_get_part(font, cidx);
    if (!cp) return false;
    if (!cp->is_empty) {
      if (cp->is_composite) {
        if ((uint32_t)1u + tsub + cp->u.comp.n_all_sub > c->n_all_sub ||
            (uint32_t)c->n_ax + tax + cp->u.comp.n_all_ax > c->n_all_ax) {
          return false;
        }
      } else {
        if ((uint32_t)1u + tsub >= c->n_all_sub ||
            (uint32_t)c->n_ax + tax + cp->u.shape.n_ax > c->n_all_ax) {
          return false;
        }
      }
    }
    if (memo[cidx] + 1u > max_c) max_c = memo[cidx] + 1u;
  }
  if (max_c >= HVGL_MAX_DEPTH) return false;
  memo[idx] = max_c;
  color[idx] = 2;
  return true;
}

bool hvgl_validate_dag(hvgl_font_t *font) {
  if (!font || font->part_count == 0) return false;
  uint32_t *memo = (uint32_t *)calloc(font->part_count, sizeof(uint32_t));
  uint8_t *color = (uint8_t *)calloc(font->part_count, 1);
  if (!memo || !color) {
    free(memo);
    free(color);
    return false;
  }
  bool ok = true;
  for (uint32_t i = 0; i < font->part_count && ok; i++) {
    if (color[i] == 0 && !compute_depth_rec(font, i, memo, color, 0)) {
      ok = false;
    }
  }
  free(memo);
  free(color);
  return ok;
}

bool hvgl_validate_all(hvgl_font_t *font, hvgl_stats_t *stats) {
  hvgl_stats_t st;
  memset(&st, 0, sizeof(st));
  if (!font) return false;

  uint32_t *memo = (uint32_t *)malloc((size_t)(font->part_count ? font->part_count : 1) * sizeof(uint32_t));
  uint8_t *color = (uint8_t *)calloc(font->part_count ? font->part_count : 1, 1);
  if (!memo || !color) {
    free(memo);
    free(color);
    return false;
  }
  for (uint32_t i = 0; i < font->part_count; i++) memo[i] = UINT32_MAX;

  for (uint32_t i = 0; i < font->part_count; i++) {
    const hvgl_part_t *p = hvgl_get_part(font, i);
    if (!p) {
      free(memo);
      free(color);
      return false;
    }
    if (p->is_empty) {
      st.empty_count++;
      continue;
    }
    if (!p->is_composite) {
      const hvgl_shape_t *sh = &p->u.shape;
      st.shape_count++;
      if (sh->n_ax > st.max_shape_axes) st.max_shape_axes = sh->n_ax;
      for (uint16_t j = 0; j < sh->n_pts; j++) {
        st.blend_type_counts[sh->blend_types[j]]++;
      }
    } else {
      const hvgl_composite_t *c = &p->u.comp;
      st.composite_count++;
      if (c->n_ax > st.max_comp_axes) st.max_comp_axes = c->n_ax;
      if (c->n_all_ax > st.max_all_axes) st.max_all_axes = c->n_all_ax;
      if (c->n_all_sub > st.max_all_subparts) st.max_all_subparts = c->n_all_sub;
      if (c->n_def_rot > 0) st.comp_with_def_rot++;
      if (c->n_ext_rot > 0) st.comp_with_ext_rot++;

      bool has_override = false;
      for (uint16_t s = 0; s < c->n_sub && !has_override; s++) {
        uint32_t cidx = hvgl_le32(c->subparts_le + (size_t)s * 8u);
        uint16_t tsub = hvgl_le16(c->subparts_le + (size_t)s * 8u + 4u);
        uint16_t tax = hvgl_le16(c->subparts_le + (size_t)s * 8u + 6u);
        const hvgl_part_t *cp = hvgl_get_part(font, cidx);
        if (cp && !cp->is_empty && cp->is_composite) {
          const hvgl_composite_t *cc = &cp->u.comp;
          if (hvgl_composite_overrides_ranges(
                  c, 0, 0,
                  (uint32_t)tsub + 1u, (uint32_t)tsub + cc->n_all_sub,
                  (uint32_t)tax + cc->n_ax, (uint32_t)tax + cc->n_all_ax)) {
            has_override = true;
          }
        }
      }
      if (has_override) st.comp_with_tree_override++;
    }
  }

  for (uint32_t g = 0; g < font->glyph_count; g++) {
    uint32_t p = hvgl_glyph_to_part(font, g);
    if (p == UINT32_MAX) continue;
    if (!compute_depth_rec(font, p, memo, color, 0)) {
      free(memo);
      free(color);
      return false;
    }
    if (memo[p] > st.max_depth) st.max_depth = memo[p];
  }
  free(memo);
  free(color);
  if (stats) *stats = st;
  return true;
}

void hvgl_outline_init(hvgl_outline_t *ol) {
  memset(ol, 0, sizeof(*ol));
}

void hvgl_outline_clear(hvgl_outline_t *ol) {
  ol->num_pts = 0;
  ol->num_contours = 0;
}

void hvgl_outline_free(hvgl_outline_t *ol) {
  free(ol->pts);
  free(ol->contour_ends);
  memset(ol, 0, sizeof(*ol));
}

void hvgl_ws_init(hvgl_eval_ws_t *ws) {
  memset(ws, 0, sizeof(*ws));
}

void hvgl_ws_free(hvgl_eval_ws_t *ws) {
  free(ws->axes);
  free(ws->mats);
  free(ws->shape_pts);
  memset(ws, 0, sizeof(*ws));
}

static bool ws_ensure_axes(hvgl_eval_ws_t *ws, size_t n) {
  if (n <= ws->cap_axes) return true;
  size_t nc = n * 2u;
  if (nc < 256) nc = 256;
  double *p = (double *)realloc(ws->axes, nc * sizeof(double));
  if (!p) return false;
  ws->axes = p;
  ws->cap_axes = nc;
  return true;
}

static bool ws_ensure_mats(hvgl_eval_ws_t *ws, size_t n) {
  if (n <= ws->cap_mats) return true;
  size_t nc = n * 2u;
  if (nc < 128) nc = 128;
  double *p = (double *)realloc(ws->mats, nc * 6u * sizeof(double));
  if (!p) return false;
  ws->mats = p;
  ws->cap_mats = nc;
  return true;
}

static bool ws_ensure_shape_pts(hvgl_eval_ws_t *ws, size_t n_pts) {
  size_t n4 = n_pts * 4u;
  if (n4 <= ws->cap_shape_pts) return true;
  size_t nc = n4 * 2u;
  if (nc < 256) nc = 256;
  double *p = (double *)realloc(ws->shape_pts, nc * sizeof(double));
  if (!p) return false;
  ws->shape_pts = p;
  ws->cap_shape_pts = nc;
  return true;
}

static bool outline_append_contour(hvgl_outline_t *out, const double *pts,
                                   uint16_t n_pts, const double mat[6]) {
  if (n_pts <= 2) return true;
  if (n_pts > 65535u - out->num_pts) return false;
  size_t need_pts = out->num_pts + (size_t)n_pts;
  if (need_pts > out->cap_pts) {
    size_t nc = out->cap_pts ? out->cap_pts : 256u;
    while (nc < need_pts) {
      if (nc >= 65535u) { nc = 65535u; break; }
      nc *= 2u;
    }
    if (nc < need_pts) nc = need_pts;
    hvgl_qpt_t *p = (hvgl_qpt_t *)realloc(out->pts, nc * sizeof(hvgl_qpt_t));
    if (!p) return false;
    out->pts = p;
    out->cap_pts = nc;
  }
  if (out->num_contours + 1 > out->cap_contours) {
    size_t nc = out->cap_contours ? out->cap_contours * 2u : 32u;
    uint16_t *e = (uint16_t *)realloc(out->contour_ends, nc * sizeof(uint16_t));
    if (!e) return false;
    out->contour_ends = e;
    out->cap_contours = nc;
  }
  for (uint16_t i = 0; i < n_pts; i++) {
    double ox = pts[i * 4u + 0];
    double oy = pts[i * 4u + 1];
    double cx = pts[i * 4u + 2];
    double cy = pts[i * 4u + 3];
    if (!isfinite(ox) || !isfinite(oy) || !isfinite(cx) || !isfinite(cy)) return false;
    if (mat) {
      double mox = ox * mat[0] + oy * mat[2] + mat[4];
      double moy = ox * mat[1] + oy * mat[3] + mat[5];
      double mcx = cx * mat[0] + cy * mat[2] + mat[4];
      double mcy = cx * mat[1] + cy * mat[3] + mat[5];
      if (!isfinite(mox) || !isfinite(moy) || !isfinite(mcx) || !isfinite(mcy)) return false;
      out->pts[out->num_pts + i] = (hvgl_qpt_t){
          .on_x = mox,
          .on_y = moy,
          .ctrl_x = mcx,
          .ctrl_y = mcy,
      };
    } else {
      out->pts[out->num_pts + i] = (hvgl_qpt_t){ox, oy, cx, cy};
    }
  }
  out->num_pts += n_pts;
  out->contour_ends[out->num_contours++] = (uint16_t)(out->num_pts - 1u);
  return true;
}

static void proj_segment_clamped(double px, double py, double ax, double ay,
                                 double bx, double by, double *ox, double *oy) {
  double dx = bx - ax;
  double dy = by - ay;
  double lin = fmax(fabs(dx), fabs(dy));
  if (!isfinite(lin) || lin == 0.0 || !isfinite(px) || !isfinite(py)) {
    *ox = ax;
    *oy = ay;
    return;
  }
  double nx = dx / lin;
  double ny = dy / lin;
  double inv = 1.0 / sqrt(nx * nx + ny * ny);
  double ux = nx * inv;
  double uy = ny * inv;
  double len = lin / inv;
  double proj = (px - ax) * ux + (py - ay) * uy;
  if (!isfinite(proj) || proj < 0.0) proj = 0.0;
  else if (proj > len) proj = len;
  *ox = ax + ux * proj;
  *oy = ay + uy * proj;
}

static void adjust_shape_contour(double *pts, uint16_t n, const uint8_t *bt) {
  if (n == 0) return;
  for (uint16_t i = 0; i < n; i++) {
    uint16_t prev = (i == 0) ? (uint16_t)(n - 1) : (uint16_t)(i - 1);
    uint16_t nxt = (i == n - 1) ? 0 : (uint16_t)(i + 1);
    double ax = pts[prev * 4u + 2];
    double ay = pts[prev * 4u + 3];
    double bx = pts[i * 4u + 2];
    double by = pts[i * 4u + 3];
    uint8_t t = bt[i];
    if (t == 0) {
      double s = pts[i * 4u + 0];
      if (s < 0.0) s = 0.0;
      else if (s > 1.0) s = 1.0;
      pts[i * 4u + 0] = ax + s * (bx - ax);
      pts[i * 4u + 1] = ay + s * (by - ay);
    } else if (t == 2) {
      double px = pts[i * 4u + 0];
      double py = pts[i * 4u + 1];
      proj_segment_clamped(px, py, ax, ay, bx, by, &pts[i * 4u + 0],
                           &pts[i * 4u + 1]);
    } else if (t == 3) {
      double cx = pts[nxt * 4u + 2];
      double cy = pts[nxt * 4u + 3];
      double p1x = pts[i * 4u + 0], p1y = pts[i * 4u + 1];
      double p2x = pts[nxt * 4u + 0], p2y = pts[nxt * 4u + 1];
      proj_segment_clamped(p1x, p1y, ax, ay, cx, cy, &pts[i * 4u + 0],
                           &pts[i * 4u + 1]);
      proj_segment_clamped(p2x, p2y, ax, ay, cx, cy, &pts[nxt * 4u + 0],
                           &pts[nxt * 4u + 1]);
    }
  }
}

static bool eval_shape_core(const hvgl_shape_t *sh, const double *local_axes,
                            size_t n_axes_avail, const double mat[6],
                            hvgl_eval_ws_t *ws, hvgl_outline_t *out) {
  if (sh->n_cnt == 0 || sh->n_pts == 0) return true;
  if (!ws_ensure_shape_pts(ws, sh->n_pts)) return false;
  double *pts = ws->shape_pts;
  size_t n4 = (size_t)sh->n_pts * 4u;
  for (size_t j = 0; j < n4; j++) {
    pts[j] = hvgl_f64(sh->base_pts_le64 + j * 8u);
  }
  uint16_t lim = sh->n_ax < n_axes_avail ? sh->n_ax : (uint16_t)n_axes_avail;
  for (uint16_t k = 0; k < lim; k++) {
    double v = local_axes[k];
    if (!isfinite(v) || v == 0.0) continue;
    double w = fabs(v);
    uint32_t ext_idx = (uint32_t)k * 2u + (v >= 0.0 ? 1u : 0u);
    const uint8_t *ep = sh->ext_deltas_le64 + (size_t)ext_idx * n4 * 8u;
    for (size_t j = 0; j < n4; j++) {
      pts[j] += w * hvgl_f64(ep + j * 8u);
    }
  }

  size_t pt_off = 0;
  for (uint16_t c = 0; c < sh->n_cnt; c++) {
    uint16_t cnt = hvgl_le16(sh->contour_counts_le16 + c * 2u);
    adjust_shape_contour(pts + pt_off * 4u, cnt, sh->blend_types + pt_off);
    if (!outline_append_contour(out, pts + pt_off * 4u, cnt, mat)) {
      return false;
    }
    pt_off += cnt;
  }
  return true;
}

bool hvgl_eval_shape_direct(const hvgl_shape_t *sh, const double *local_axes,
                            size_t num_axes, hvgl_eval_ws_t *ws,
                            hvgl_outline_t *out) {
  hvgl_outline_clear(out);
  return eval_shape_core(sh, local_axes, num_axes, NULL, ws, out);
}

void hvgl_apply_composite_step(const hvgl_composite_t *c, size_t mat_off,
                               size_t ax_off, double *axes, double *mats) {
  size_t desc_ax = ax_off + c->n_ax;

  /* Default descendant axes */
  for (uint16_t i = 0; i < c->n_def_ax; i++) {
    uint16_t tidx = hvgl_le16(c->def_ax_idx_le16 + (size_t)i * 2u);
    axes[desc_ax + tidx] += (double)hvgl_f32(c->def_ax_val_le32 + (size_t)i * 4u);
  }

  /* Extreme descendant axes */
  for (uint16_t k = 0; k < c->n_ax; k++) {
    double v = axes[ax_off + k];
    if (!isfinite(v) || v == 0.0) continue;
    double w = fabs(v);
    uint32_t e = (uint32_t)k * 2u + (v > 0.0 ? 1u : 0u);
    uint16_t r0 = hvgl_le16(c->row_offsets_le16 + (size_t)e * 2u);
    uint16_t r1 = hvgl_le16(c->row_offsets_le16 + (size_t)(e + 1u) * 2u);
    for (uint16_t j = r0; j < r1; j++) {
      uint16_t tidx = hvgl_le16(c->ext_ax_idx_le16 + (size_t)j * 2u);
      axes[desc_ax + tidx] += w * (double)hvgl_f32(c->ext_ax_val_le32 + (size_t)j * 4u);
    }
  }

  /* Subpart transforms */
  if (c->n_def_rot == 0 && c->n_ext_rot == 0) {
    for (uint16_t i = 0; i < c->n_def_tr; i++) {
      uint16_t k = hvgl_le16(c->def_tr_keys_le16 + (size_t)i * 2u);
      double *m = mats + (mat_off + 1u + k) * 6u;
      m[4] += (double)hvgl_f32(c->def_tr_le32 + (size_t)i * 8u);
      m[5] += (double)hvgl_f32(c->def_tr_le32 + (size_t)i * 8u + 4u);
    }
    for (uint16_t i = 0; i < c->n_ext_tr; i++) {
      uint16_t k = hvgl_le16(c->ext_tr_keys_le16 + (size_t)i * 4u);
      uint16_t e = hvgl_le16(c->ext_tr_keys_le16 + (size_t)i * 4u + 2u);
      double v = axes[ax_off + (e >> 1)];
      if (!isfinite(v)) continue;
      bool active = ((e & 1u) == 0) ? (v < 0.0) : (v > 0.0);
      if (!active) continue;
      double w = fabs(v);
      double *m = mats + (mat_off + 1u + k) * 6u;
      m[4] += w * (double)hvgl_f32(c->ext_tr_le32 + (size_t)i * 8u);
      m[5] += w * (double)hvgl_f32(c->ext_tr_le32 + (size_t)i * 8u + 4u);
    }
  } else {
    /* 4-way merge over (tree_subpart_idx, ext_idx) */
    uint16_t i_dr = 0, i_dt = 0, i_er = 0, i_et = 0;
    while (i_dr < c->n_def_rot || i_dt < c->n_def_tr ||
           i_er < c->n_ext_rot || i_et < c->n_ext_tr) {
      uint32_t k = UINT32_MAX;
      if (i_dr < c->n_def_rot) {
        uint16_t v = hvgl_le16(c->def_rot_keys_le16 + (size_t)i_dr * 2u);
        if (v < k) k = v;
      }
      if (i_dt < c->n_def_tr) {
        uint16_t v = hvgl_le16(c->def_tr_keys_le16 + (size_t)i_dt * 2u);
        if (v < k) k = v;
      }
      if (i_er < c->n_ext_rot) {
        uint16_t v = hvgl_le16(c->ext_rot_keys_le16 + (size_t)i_er * 4u);
        if (v < k) k = v;
      }
      if (i_et < c->n_ext_tr) {
        uint16_t v = hvgl_le16(c->ext_tr_keys_le16 + (size_t)i_et * 4u);
        if (v < k) k = v;
      }
      if (k >= c->n_all_sub - 1u) break;

      double dr = 0.0, dtx = 0.0, dty = 0.0;
      if (i_dr < c->n_def_rot &&
          hvgl_le16(c->def_rot_keys_le16 + (size_t)i_dr * 2u) == k) {
        dr = (double)hvgl_f32(c->def_rot_le32 + (size_t)i_dr * 4u);
        i_dr++;
      }
      if (i_dt < c->n_def_tr &&
          hvgl_le16(c->def_tr_keys_le16 + (size_t)i_dt * 2u) == k) {
        dtx = (double)hvgl_f32(c->def_tr_le32 + (size_t)i_dt * 8u);
        dty = (double)hvgl_f32(c->def_tr_le32 + (size_t)i_dt * 8u + 4u);
        i_dt++;
      }

      double M[6], tm[6];
      hvgl_mat_rot(M, dr);
      hvgl_mat_trans(tm, dtx, dty);
      hvgl_mat_mul(M, M, tm);

      while ((i_er < c->n_ext_rot &&
              hvgl_le16(c->ext_rot_keys_le16 + (size_t)i_er * 4u) == k) ||
             (i_et < c->n_ext_tr &&
              hvgl_le16(c->ext_tr_keys_le16 + (size_t)i_et * 4u) == k)) {
        uint32_t e = UINT32_MAX;
        if (i_er < c->n_ext_rot &&
            hvgl_le16(c->ext_rot_keys_le16 + (size_t)i_er * 4u) == k) {
          uint16_t ve = hvgl_le16(c->ext_rot_keys_le16 + (size_t)i_er * 4u + 2u);
          if (ve < e) e = ve;
        }
        if (i_et < c->n_ext_tr &&
            hvgl_le16(c->ext_tr_keys_le16 + (size_t)i_et * 4u) == k) {
          uint16_t ve = hvgl_le16(c->ext_tr_keys_le16 + (size_t)i_et * 4u + 2u);
          if (ve < e) e = ve;
        }
        double er = 0.0, etx = 0.0, ety = 0.0;
        if (i_er < c->n_ext_rot &&
            hvgl_le16(c->ext_rot_keys_le16 + (size_t)i_er * 4u) == k &&
            hvgl_le16(c->ext_rot_keys_le16 + (size_t)i_er * 4u + 2u) == e) {
          er = (double)hvgl_f32(c->ext_rot_le32 + (size_t)i_er * 4u);
          i_er++;
        }
        if (i_et < c->n_ext_tr &&
            hvgl_le16(c->ext_tr_keys_le16 + (size_t)i_et * 4u) == k &&
            hvgl_le16(c->ext_tr_keys_le16 + (size_t)i_et * 4u + 2u) == e) {
          etx = (double)hvgl_f32(c->ext_tr_le32 + (size_t)i_et * 8u);
          ety = (double)hvgl_f32(c->ext_tr_le32 + (size_t)i_et * 8u + 4u);
          i_et++;
        }
        double v = axes[ax_off + (e >> 1)];
        if (!isfinite(v)) continue;
        bool active = ((e & 1u) == 0) ? (v < 0.0) : (v > 0.0);
        if (!active) continue;
        double w = fabs(v);
        double Te[6];
        hvgl_compute_screw_step(w, er, etx, ety, Te);
        hvgl_mat_mul(M, Te, M); /* Left-multiply Te * M */
      }

      double *dst = mats + (mat_off + 1u + k) * 6u;
      hvgl_mat_mul(dst, dst, M);
    }
  }
}

static bool eval_rec(hvgl_font_t *font, uint32_t part_idx, size_t mat_off,
                     size_t ax_off, size_t max_mats, size_t max_axes,
                     uint32_t depth, size_t *visits, hvgl_eval_ws_t *ws,
                     hvgl_outline_t *out) {
  if (depth >= HVGL_MAX_DEPTH || *visits >= HVGL_MAX_VISITS) return false;
  (*visits)++;
  const hvgl_part_t *part = hvgl_get_part(font, part_idx);
  if (!part) return false;
  if (part->is_empty) return true;

  if (!part->is_composite) {
    const hvgl_shape_t *sh = &part->u.shape;
    if (mat_off >= max_mats || ax_off > max_axes || sh->n_ax > max_axes - ax_off) {
      return false;
    }
    return eval_shape_core(sh, ws->axes + ax_off, sh->n_ax,
                           ws->mats + mat_off * 6u, ws, out);
  }

  const hvgl_composite_t *c = &part->u.comp;
  if (mat_off > max_mats || c->n_all_sub > max_mats - mat_off ||
      ax_off > max_axes || c->n_all_ax > max_axes - ax_off) {
    return false;
  }
  size_t desc_ax = ax_off + c->n_ax;

  hvgl_apply_composite_step(c, mat_off, ax_off, ws->axes, ws->mats);

  /* Recurse direct subparts */
  const double *parent_m = ws->mats + mat_off * 6u;
  for (uint16_t s = 0; s < c->n_sub; s++) {
    uint32_t c_pidx = hvgl_le32(c->subparts_le + s * 8u);
    uint16_t tsub = hvgl_le16(c->subparts_le + s * 8u + 4u);
    uint16_t tax = hvgl_le16(c->subparts_le + s * 8u + 6u);
    size_t c_mat = mat_off + 1u + tsub;
    hvgl_mat_mul(ws->mats + c_mat * 6u, ws->mats + c_mat * 6u, parent_m);
    if (!eval_rec(font, c_pidx, c_mat, desc_ax + tax, max_mats, max_axes,
                  depth + 1u, visits, ws, out)) {
      return false;
    }
  }
  return true;
}

bool hvgl_eval_part(hvgl_font_t *font, uint32_t part_idx, const double *coords,
                    size_t num_coords, hvgl_eval_ws_t *ws, hvgl_outline_t *out) {
  hvgl_outline_clear(out);
  const hvgl_part_t *root = hvgl_get_part(font, part_idx);
  if (!root) return false;
  if (root->is_empty) return true;

  uint16_t n_all_sub = root->is_composite ? root->u.comp.n_all_sub : 1u;
  uint16_t n_all_ax = root->is_composite ? root->u.comp.n_all_ax : root->u.shape.n_ax;

  if (!ws_ensure_axes(ws, n_all_ax) || !ws_ensure_mats(ws, n_all_sub)) {
    return false;
  }
  if (n_all_ax > 0) memset(ws->axes, 0, n_all_ax * sizeof(double));
  if (coords && num_coords > 0) {
    uint16_t root_ax = root->is_composite ? root->u.comp.n_ax : root->u.shape.n_ax;
    size_t copy_n = num_coords < root_ax ? num_coords : root_ax;
    for (size_t i = 0; i < copy_n; i++) {
      ws->axes[i] = isfinite(coords[i]) ? coords[i] : 0.0;
    }
  }
  for (uint16_t i = 0; i < n_all_sub; i++) {
    hvgl_mat_identity(ws->mats + (size_t)i * 6u);
  }
  size_t visits = 0;
  return eval_rec(font, part_idx, 0, 0, n_all_sub, n_all_ax, 0, &visits, ws, out);
}
