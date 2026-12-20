/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "backend_glyf.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void glyf_bbox_add_pt(glyf_bbox_stats_t *stats, int16_t x, int16_t y) {
  if (!stats) return;
  if (!stats->has_bbox) {
    stats->x_min = stats->x_max = x;
    stats->y_min = stats->y_max = y;
    stats->has_bbox = true;
  } else {
    if (x < stats->x_min) stats->x_min = x;
    if (x > stats->x_max) stats->x_max = x;
    if (y < stats->y_min) stats->y_min = y;
    if (y > stats->y_max) stats->y_max = y;
  }
}

void glyf_bbox_merge(glyf_bbox_stats_t *dst, const glyf_bbox_stats_t *src) {
  if (!dst || !src) return;
  if (src->max_points > dst->max_points) dst->max_points = src->max_points;
  if (src->max_contours > dst->max_contours) dst->max_contours = src->max_contours;
  if (src->has_bbox) {
    glyf_bbox_add_pt(dst, src->x_min, src->y_min);
    glyf_bbox_add_pt(dst, src->x_max, src->y_max);
  }
}

bool ot_encode_simple_glyf(ot_buf_t *glyf_buf, const hvgl_outline_t *ol,
                           glyf_bbox_stats_t *stats) {
  if (!ol || ol->num_contours == 0 || ol->num_pts == 0) {
    return true;
  }

  size_t n_pts = ol->num_pts * 2u;
  size_t n_cnt = ol->num_contours;
  if (n_pts > 65535u || n_cnt > 32767u) return false;

  int16_t *xs = (int16_t *)malloc(n_pts * sizeof(int16_t));
  int16_t *ys = (int16_t *)malloc(n_pts * sizeof(int16_t));
  uint8_t *flags = (uint8_t *)malloc(n_pts);
  if (!xs || !ys || !flags) {
    free(xs);
    free(ys);
    free(flags);
    return false;
  }

  int16_t xmin = INT16_MAX, ymin = INT16_MAX;
  int16_t xmax = INT16_MIN, ymax = INT16_MIN;

  for (size_t i = 0; i < ol->num_pts; i++) {
    int16_t ox = ot_round_i16(ol->pts[i].on_x);
    int16_t oy = ot_round_i16(ol->pts[i].on_y);
    int16_t cx = ot_round_i16(ol->pts[i].ctrl_x);
    int16_t cy = ot_round_i16(ol->pts[i].ctrl_y);
    xs[2u * i + 0] = ox;
    ys[2u * i + 0] = oy;
    xs[2u * i + 1] = cx;
    ys[2u * i + 1] = cy;

    if (ox < xmin) xmin = ox;
    if (ox > xmax) xmax = ox;
    if (cx < xmin) xmin = cx;
    if (cx > xmax) xmax = cx;
    if (oy < ymin) ymin = oy;
    if (oy > ymax) ymax = oy;
    if (cy < ymin) ymin = cy;
    if (cy > ymax) ymax = cy;
  }

  if (stats) {
    if ((uint16_t)n_pts > stats->max_points) stats->max_points = (uint16_t)n_pts;
    if ((uint16_t)n_cnt > stats->max_contours) stats->max_contours = (uint16_t)n_cnt;
    glyf_bbox_add_pt(stats, xmin, ymin);
    glyf_bbox_add_pt(stats, xmax, ymax);
  }

  ot_buf_t xbuf, ybuf;
  ot_buf_init(&xbuf);
  ot_buf_init(&ybuf);

  bool delta_ok = true;
  int32_t px = 0, py = 0;
  for (size_t i = 0; i < n_pts; i++) {
    uint8_t fl = ((i & 1u) == 0) ? 0x01u : 0x00u; /* ON_CURVE on even index */
    int32_t dx = (int32_t)xs[i] - px;
    int32_t dy = (int32_t)ys[i] - py;
    if (dx < -32768 || dx > 32767 || dy < -32768 || dy > 32767) {
      delta_ok = false;
      break;
    }
    px = xs[i];
    py = ys[i];

    if (dx == 0) {
      fl |= 0x10u; /* X_IS_SAME */
    } else if (dx >= -255 && dx <= 255) {
      fl |= 0x02u | (dx > 0 ? 0x10u : 0x00u);
      ot_buf_u8(&xbuf, (uint8_t)(dx > 0 ? dx : -dx));
    } else {
      ot_buf_i16(&xbuf, (int16_t)dx);
    }

    if (dy == 0) {
      fl |= 0x20u; /* Y_IS_SAME */
    } else if (dy >= -255 && dy <= 255) {
      fl |= 0x04u | (dy > 0 ? 0x20u : 0x00u);
      ot_buf_u8(&ybuf, (uint8_t)(dy > 0 ? dy : -dy));
    } else {
      ot_buf_i16(&ybuf, (int16_t)dy);
    }

    flags[i] = fl;
  }

  if (!delta_ok) {
    ot_buf_free(&xbuf);
    ot_buf_free(&ybuf);
    free(xs);
    free(ys);
    free(flags);
    return false;
  }

  /* Glyph header */
  ot_buf_i16(glyf_buf, (int16_t)n_cnt);
  ot_buf_i16(glyf_buf, xmin);
  ot_buf_i16(glyf_buf, ymin);
  ot_buf_i16(glyf_buf, xmax);
  ot_buf_i16(glyf_buf, ymax);

  for (size_t c = 0; c < n_cnt; c++) {
    uint16_t end_pt = (uint16_t)(((size_t)ol->contour_ends[c] + 1u) * 2u - 1u);
    ot_buf_u16(glyf_buf, end_pt);
  }
  ot_buf_u16(glyf_buf, 0); /* instructionLength = 0 */

  /* RLE flags */
  size_t fi = 0;
  while (fi < n_pts) {
    size_t run = 1;
    while (run < 256u && fi + run < n_pts && flags[fi + run] == flags[fi]) {
      run++;
    }
    if (run >= 3u) {
      ot_buf_u8(glyf_buf, (uint8_t)(flags[fi] | 0x08u));
      ot_buf_u8(glyf_buf, (uint8_t)(run - 1u));
      fi += run;
    } else {
      ot_buf_u8(glyf_buf, flags[fi]);
      fi++;
    }
  }

  ot_buf_bytes(glyf_buf, xbuf.data, xbuf.len);
  ot_buf_bytes(glyf_buf, ybuf.data, ybuf.len);
  ot_buf_align4(glyf_buf);

  bool ok = !glyf_buf->error && !xbuf.error && !ybuf.error;
  ot_buf_free(&xbuf);
  ot_buf_free(&ybuf);
  free(xs);
  free(ys);
  free(flags);
  return ok;
}

#define MAX_GLYF_AXES 8
#define MAX_GLYF_TUPLES 64

typedef struct {
  bool has_interm;
  int16_t shared_idx; /* >= 0 if canonical shared tuple without intermediate */
  int16_t start_q[MAX_GLYF_AXES];
  int16_t peak_q[MAX_GLYF_AXES];
  int16_t end_q[MAX_GLYF_AXES];
  int32_t *dx; /* len = n_tt_pts + 4 */
  int32_t *dy; /* len = n_tt_pts + 4 */
} gvar_tuple_t;

typedef struct {
  gvar_tuple_t items[MAX_GLYF_TUPLES];
  size_t count;
  size_t n_tt_pts;
  uint64_t dropped_tuples;
} gvar_tuple_list_t;

typedef struct {
  int16_t coords[MAX_GLYF_AXES];
} shared_peak_t;

static bool build_shared_peaks(size_t num_axes, shared_peak_t **peaks_out,
                               size_t *count_out) {
  /* Canonical 1D, 2D, 3D ternary peaks (-1, 0, +1) up to 4095 */
  size_t cap = 64;
  shared_peak_t *arr = (shared_peak_t *)calloc(cap, sizeof(*arr));
  if (!arr) return false;
  size_t cnt = 0;

  /* 1D peaks */
  for (size_t a = 0; a < num_axes; a++) {
    for (int s = -1; s <= 1; s += 2) {
      arr[cnt].coords[a] = (int16_t)(s * 16384);
      cnt++;
    }
  }
  /* 2D corners */
  for (size_t a = 0; a < num_axes; a++) {
    for (size_t b = a + 1; b < num_axes; b++) {
      for (int sa = -1; sa <= 1; sa += 2) {
        for (int sb = -1; sb <= 1; sb += 2) {
          if (cnt == cap) {
            cap *= 2u;
            shared_peak_t *narr = (shared_peak_t *)realloc(arr, cap * sizeof(*arr));
            if (!narr) { free(arr); return false; }
            arr = narr;
          }
          memset(&arr[cnt], 0, sizeof(arr[cnt]));
          arr[cnt].coords[a] = (int16_t)(sa * 16384);
          arr[cnt].coords[b] = (int16_t)(sb * 16384);
          cnt++;
        }
      }
    }
  }
  /* 3D corners when num_axes <= 4 */
  if (num_axes >= 3 && num_axes <= 4) {
    for (size_t a = 0; a < num_axes; a++) {
      for (size_t b = a + 1; b < num_axes; b++) {
        for (size_t c = b + 1; c < num_axes; c++) {
          for (int sa = -1; sa <= 1; sa += 2) {
            for (int sb = -1; sb <= 1; sb += 2) {
              for (int sc = -1; sc <= 1; sc += 2) {
                if (cnt == cap) {
                  cap *= 2u;
                  shared_peak_t *narr = (shared_peak_t *)realloc(arr, cap * sizeof(*arr));
                  if (!narr) { free(arr); return false; }
                  arr = narr;
                }
                memset(&arr[cnt], 0, sizeof(arr[cnt]));
                arr[cnt].coords[a] = (int16_t)(sa * 16384);
                arr[cnt].coords[b] = (int16_t)(sb * 16384);
                arr[cnt].coords[c] = (int16_t)(sc * 16384);
                cnt++;
              }
            }
          }
        }
      }
    }
  }
  *peaks_out = arr;
  *count_out = cnt;
  return true;
}

static int16_t find_shared_peak(const shared_peak_t *peaks, size_t count,
                                size_t num_axes, const int16_t *peak_q) {
  for (size_t i = 0; i < count; i++) {
    bool eq = true;
    for (size_t a = 0; a < num_axes; a++) {
      if (peaks[i].coords[a] != peak_q[a]) { eq = false; break; }
    }
    if (eq) return (int16_t)i;
  }
  return -1;
}

static double eval_gvar_scalar(const gvar_tuple_t *t, size_t num_axes,
                               const int16_t *coord_q) {
  double s = 1.0;
  for (size_t a = 0; a < num_axes; a++) {
    int p = t->peak_q[a];
    if (p == 0) continue;
    int v = coord_q[a];
    if (v == 0) return 0.0;
    if (v == p) continue;
    if (t->has_interm) {
      int st = t->start_q[a];
      int en = t->end_q[a];
      if (v <= st || v >= en) return 0.0;
      s *= (v < p) ? (double)(v - st) / (double)(p - st)
                   : (double)(en - v) / (double)(en - p);
    } else {
      int mn = p < 0 ? p : 0;
      int mx = p > 0 ? p : 0;
      if (v < mn || v > mx) return 0.0;
      s *= (double)v / (double)p;
    }
  }
  return s;
}

typedef struct {
  hvgl_font_t *font;
  hvgl_eval_ws_t ws;
  hvgl_outline_t ol;
  size_t num_axes;
  double gvar_tol;
  const shared_peak_t *shared_peaks;
  size_t num_shared_peaks;

  double *base_x;
  double *base_y;
  double *exact_x;
  double *exact_y;
  double *pred_x;
  double *pred_y;
  size_t cap_pts;
} fit_ctx_t;

static bool fit_ctx_ensure(fit_ctx_t *ctx, size_t n_tt_pts) {
  if (n_tt_pts <= ctx->cap_pts) return true;
  size_t nc = n_tt_pts * 2u;
  if (nc < 512) nc = 512;
  double *bx = (double *)realloc(ctx->base_x, nc * sizeof(double));
  if (bx) ctx->base_x = bx;
  double *by = (double *)realloc(ctx->base_y, nc * sizeof(double));
  if (by) ctx->base_y = by;
  double *ex = (double *)realloc(ctx->exact_x, nc * sizeof(double));
  if (ex) ctx->exact_x = ex;
  double *ey = (double *)realloc(ctx->exact_y, nc * sizeof(double));
  if (ey) ctx->exact_y = ey;
  double *px = (double *)realloc(ctx->pred_x, nc * sizeof(double));
  if (px) ctx->pred_x = px;
  double *py = (double *)realloc(ctx->pred_y, nc * sizeof(double));
  if (py) ctx->pred_y = py;
  if (!bx || !by || !ex || !ey || !px || !py) return false;
  ctx->cap_pts = nc;
  return true;
}

static bool eval_hvgl_xy(fit_ctx_t *ctx, uint32_t part_idx, const double *coords,
                         size_t expected_tt_pts, double *ox, double *oy) {
  if (!hvgl_eval_part(ctx->font, part_idx, coords, ctx->num_axes, &ctx->ws,
                      &ctx->ol)) {
    return false;
  }
  if (ctx->ol.num_pts * 2u != expected_tt_pts) return false;
  for (size_t i = 0; i < ctx->ol.num_pts; i++) {
    ox[2u * i + 0] = ctx->ol.pts[i].on_x;
    oy[2u * i + 0] = ctx->ol.pts[i].on_y;
    ox[2u * i + 1] = ctx->ol.pts[i].ctrl_x;
    oy[2u * i + 1] = ctx->ol.pts[i].ctrl_y;
  }
  return true;
}

static void eval_cur_prediction(const fit_ctx_t *ctx, const gvar_tuple_list_t *list,
                                const int16_t *coord_q, double *px, double *py) {
  size_t n = list->n_tt_pts;
  memcpy(px, ctx->base_x, n * sizeof(double));
  memcpy(py, ctx->base_y, n * sizeof(double));
  for (size_t t = 0; t < list->count; t++) {
    double s = eval_gvar_scalar(&list->items[t], ctx->num_axes, coord_q);
    if (s == 0.0) continue;
    const int32_t *dx = list->items[t].dx;
    const int32_t *dy = list->items[t].dy;
    for (size_t j = 0; j < n; j++) {
      px[j] += s * (double)dx[j];
      py[j] += s * (double)dy[j];
    }
  }
}

static bool add_residual_tuple(fit_ctx_t *ctx, gvar_tuple_list_t *list,
                               bool has_interm, const int16_t *start_q,
                               const int16_t *peak_q, const int16_t *end_q,
                               bool force_if_nonzero, double *max_err_out) {
  size_t n = list->n_tt_pts;
  eval_cur_prediction(ctx, list, peak_q, ctx->pred_x, ctx->pred_y);

  double max_err = 0.0;
  bool any_nonzero_int = false;
  for (size_t j = 0; j < n; j++) {
    double ex = ctx->exact_x[j] - ctx->pred_x[j];
    double ey = ctx->exact_y[j] - ctx->pred_y[j];
    double ax = fabs(ex), ay = fabs(ey);
    if (ax > max_err) max_err = ax;
    if (ay > max_err) max_err = ay;
    if (llround(ex) != 0 || llround(ey) != 0) any_nonzero_int = true;
  }
  if (max_err_out) *max_err_out = max_err;
  if (!any_nonzero_int) return true;
  if (!force_if_nonzero && max_err <= ctx->gvar_tol) return true;
  if (list->count >= MAX_GLYF_TUPLES) {
    list->dropped_tuples++;
    return true;
  }

  gvar_tuple_t *t = &list->items[list->count];
  memset(t, 0, sizeof(*t));
  t->has_interm = has_interm;
  memcpy(t->peak_q, peak_q, ctx->num_axes * sizeof(int16_t));
  if (has_interm) {
    memcpy(t->start_q, start_q, ctx->num_axes * sizeof(int16_t));
    memcpy(t->end_q, end_q, ctx->num_axes * sizeof(int16_t));
    t->shared_idx = -1;
  } else {
    t->shared_idx = find_shared_peak(ctx->shared_peaks, ctx->num_shared_peaks,
                                     ctx->num_axes, peak_q);
  }
  int32_t *dx = (int32_t *)calloc(n + 4u, sizeof(int32_t));
  int32_t *dy = (int32_t *)calloc(n + 4u, sizeof(int32_t));
  if (!dx || !dy) {
    free(dx);
    free(dy);
    return false;
  }
  for (size_t j = 0; j < n; j++) {
    dx[j] = ot_round_i16(ctx->exact_x[j] - ctx->pred_x[j]);
    dy[j] = ot_round_i16(ctx->exact_y[j] - ctx->pred_y[j]);
  }
  t->dx = dx;
  t->dy = dy;
  list->count++;
  return true;
}

static bool refine_1d_rec(fit_ctx_t *ctx, uint32_t part_idx,
                          gvar_tuple_list_t *list, size_t axis, double lo,
                          double hi, int depth) {
  if (depth >= 4) return true;
  double mid = 0.5 * (lo + hi);
  double coords[MAX_GLYF_AXES];
  int16_t start_q[MAX_GLYF_AXES], peak_q[MAX_GLYF_AXES], end_q[MAX_GLYF_AXES];
  memset(coords, 0, sizeof(coords));
  memset(start_q, 0, sizeof(start_q));
  memset(peak_q, 0, sizeof(peak_q));
  memset(end_q, 0, sizeof(end_q));
  coords[axis] = mid;
  start_q[axis] = ot_f2dot14(lo);
  peak_q[axis] = ot_f2dot14(mid);
  end_q[axis] = ot_f2dot14(hi);

  if (!eval_hvgl_xy(ctx, part_idx, coords, list->n_tt_pts, ctx->exact_x,
                    ctx->exact_y)) {
    return false;
  }
  size_t before = list->count;
  uint64_t dropped_before = list->dropped_tuples;
  if (!add_residual_tuple(ctx, list, true, start_q, peak_q, end_q, false,
                          NULL)) {
    return false;
  }
  if (list->count > before) {
    if (!refine_1d_rec(ctx, part_idx, list, axis, lo, mid, depth + 1)) return false;
    if (!refine_1d_rec(ctx, part_idx, list, axis, mid, hi, depth + 1)) return false;
  } else if (list->dropped_tuples > dropped_before) {
    return true;
  }
  return true;
}

static void serialize_glyph_gvar(ot_buf_t *gvar_data, const gvar_tuple_list_t *list,
                                 size_t num_axes) {
  if (list->count == 0) return;

  size_t n_pts_with_phantom = list->n_tt_pts + 4u;
  size_t n_tup = list->count;

  ot_buf_t ser;
  ot_buf_init(&ser);
  ot_buf_u8(&ser, 0); /* Shared point numbers = 0 (all points including phantom) */

  size_t *tup_sizes = (size_t *)malloc(n_tup * sizeof(size_t));
  if (!tup_sizes) {
    ot_buf_free(&ser);
    gvar_data->error = true;
    return;
  }
  for (size_t t = 0; t < n_tup; t++) {
    size_t p0 = ser.len;
    ot_write_packed_deltas(&ser, list->items[t].dx, n_pts_with_phantom, false);
    ot_write_packed_deltas(&ser, list->items[t].dy, n_pts_with_phantom, false);
    tup_sizes[t] = ser.len - p0;
    if (ser.error || tup_sizes[t] > 65535u) {
      free(tup_sizes);
      ot_buf_free(&ser);
      gvar_data->error = true;
      return;
    }
  }

  size_t hdr_start = gvar_data->len;
  ot_buf_u16(gvar_data, (uint16_t)(n_tup | 0x8000u)); /* SHARED_POINT_NUMBERS */
  ot_buf_u16(gvar_data, 0); /* dataOffset placeholder */

  for (size_t t = 0; t < n_tup; t++) {
    const gvar_tuple_t *gt = &list->items[t];
    ot_buf_u16(gvar_data, (uint16_t)tup_sizes[t]);
    uint16_t tidx = 0;
    if (!gt->has_interm && gt->shared_idx >= 0) {
      tidx = (uint16_t)gt->shared_idx;
    } else {
      tidx = 0x8000u | (gt->has_interm ? 0x4000u : 0x0000u);
    }
    ot_buf_u16(gvar_data, tidx);
    if (tidx & 0x8000u) {
      for (size_t a = 0; a < num_axes; a++) ot_buf_i16(gvar_data, gt->peak_q[a]);
    }
    if (tidx & 0x4000u) {
      for (size_t a = 0; a < num_axes; a++) ot_buf_i16(gvar_data, gt->start_q[a]);
      for (size_t a = 0; a < num_axes; a++) ot_buf_i16(gvar_data, gt->end_q[a]);
    }
  }
  size_t data_off_sz = gvar_data->len - hdr_start;
  if (data_off_sz > 65535u) {
    free(tup_sizes);
    ot_buf_free(&ser);
    gvar_data->error = true;
    return;
  }
  ot_buf_patch_u16(gvar_data, hdr_start + 2u, (uint16_t)data_off_sz);

  ot_buf_bytes(gvar_data, ser.data, ser.len);
  ot_buf_align4(gvar_data);

  free(tup_sizes);
  ot_buf_free(&ser);
}

bool compile_hvgl_to_glyf(sfnt_collection_t *col, hvgl_font_t *font,
                          const glyf_compile_opts_t *opts,
                          glyf_compile_stats_t *out_stats) {
  glyf_compile_stats_t st;
  memset(&st, 0, sizeof(st));
  if (!col || col->num_fonts == 0 || !font) {
    snprintf(st.error_msg, sizeof(st.error_msg), "invalid input arguments");
    if (out_stats) *out_stats = st;
    return false;
  }
  if (font->glyph_count == 0 || font->glyph_count > 65535u) {
    snprintf(st.error_msg, sizeof(st.error_msg),
             "hvgl glyphCount=%u out of supported range [1..65535]", font->glyph_count);
    if (out_stats) *out_stats = st;
    return false;
  }
  size_t num_axes = 0;
  if (!sfnt_validate_ttc_hvgl_consistency(col, (uint16_t)font->glyph_count, &num_axes,
                                          st.error_msg, sizeof(st.error_msg))) {
    if (out_stats) *out_stats = st;
    return false;
  }
  if (!hvgl_validate_dag(font)) {
    snprintf(st.error_msg, sizeof(st.error_msg), "hvgl DAG validation failed");
    if (out_stats) *out_stats = st;
    return false;
  }
  if (num_axes > MAX_GLYF_AXES) {
    snprintf(st.error_msg, sizeof(st.error_msg),
             "fvar axisCount=%zu exceeds MAX_GLYF_AXES=%u",
             num_axes, (unsigned)MAX_GLYF_AXES);
    if (out_stats) *out_stats = st;
    return false;
  }

  uint32_t total_glyphs = font->glyph_count;
  if (opts && opts->glyph_limit > 0 && opts->glyph_limit < total_glyphs) {
    total_glyphs = opts->glyph_limit;
  }
  double tol = (opts && opts->gvar_tol > 0.0) ? opts->gvar_tol : 1.0;

  shared_peak_t *shared_peaks = NULL;
  size_t num_shared_peaks = 0;
  if (num_axes > 0 && !build_shared_peaks(num_axes, &shared_peaks, &num_shared_peaks)) {
    snprintf(st.error_msg, sizeof(st.error_msg), "out of memory building shared peaks");
    if (out_stats) *out_stats = st;
    return false;
  }

  fit_ctx_t ctx;
  memset(&ctx, 0, sizeof(ctx));
  ctx.font = font;
  hvgl_ws_init(&ctx.ws);
  hvgl_outline_init(&ctx.ol);
  ctx.num_axes = num_axes;
  ctx.gvar_tol = tol;
  ctx.shared_peaks = shared_peaks;
  ctx.num_shared_peaks = num_shared_peaks;

  ot_buf_t glyf_buf, loca_buf, gvar_data;
  ot_buf_init(&glyf_buf);
  ot_buf_init(&loca_buf);
  ot_buf_init(&gvar_data);

  uint32_t *gvar_offs = NULL;
  if (num_axes > 0) {
    gvar_offs = (uint32_t *)calloc((size_t)font->glyph_count + 1u, sizeof(uint32_t));
    if (!gvar_offs) {
      free(shared_peaks);
      hvgl_ws_free(&ctx.ws);
      hvgl_outline_free(&ctx.ol);
      snprintf(st.error_msg, sizeof(st.error_msg), "out of memory allocating gvar offsets");
      if (out_stats) *out_stats = st;
      return false;
    }
  }

  glyf_bbox_stats_t bbox;
  memset(&bbox, 0, sizeof(bbox));
  st.compiled_glyphs = total_glyphs;

  double zero_coords[MAX_GLYF_AXES] = {0};
  bool ok = true;

  for (uint32_t g = 0; g < font->glyph_count; g++) {
    ot_buf_u32(&loca_buf, (uint32_t)glyf_buf.len);
    if (num_axes > 0) gvar_offs[g] = (uint32_t)gvar_data.len;
    if (g >= total_glyphs) continue;

    uint32_t pidx = hvgl_glyph_to_part(font, g);
    if (pidx == UINT32_MAX) continue;
    const hvgl_part_t *root_part = hvgl_get_part(font, pidx);
    if (!root_part) {
      snprintf(st.error_msg, sizeof(st.error_msg), "gid %u references invalid part %u", g, pidx);
      ok = false;
      break;
    }
    if (!root_part->is_empty) {
      uint16_t root_n_ax = root_part->is_composite ? root_part->u.comp.n_ax
                                                   : root_part->u.shape.n_ax;
      if (root_n_ax > num_axes) {
        snprintf(st.error_msg, sizeof(st.error_msg),
                 "gid %u (part %u) n_ax=%u exceeds fvar axisCount=%zu",
                 g, pidx, (unsigned)root_n_ax, num_axes);
        ok = false;
        break;
      }
    }
    if (!hvgl_eval_part(font, pidx, zero_coords, num_axes, &ctx.ws, &ctx.ol)) {
      snprintf(st.error_msg, sizeof(st.error_msg), "failed evaluating gid %u (part %u)", g, pidx);
      ok = false;
      break;
    }

    if (ctx.ol.num_contours == 0 || ctx.ol.num_pts == 0) continue;
    st.non_empty_glyphs++;
    if (!ot_encode_simple_glyf(&glyf_buf, &ctx.ol, &bbox)) {
      snprintf(st.error_msg, sizeof(st.error_msg),
               "failed encoding simple glyf for gid %u (pts=%zu, contours=%zu)",
               g, ctx.ol.num_pts * 2u, ctx.ol.num_contours);
      ok = false;
      break;
    }

    if (num_axes == 0) continue;

    size_t n_tt = ctx.ol.num_pts * 2u;
    if (!fit_ctx_ensure(&ctx, n_tt)) {
      snprintf(st.error_msg, sizeof(st.error_msg), "out of memory fitting gid %u", g);
      ok = false;
      break;
    }
    for (size_t i = 0; i < ctx.ol.num_pts; i++) {
      ctx.base_x[2u * i + 0] = (double)ot_round_i16(ctx.ol.pts[i].on_x);
      ctx.base_y[2u * i + 0] = (double)ot_round_i16(ctx.ol.pts[i].on_y);
      ctx.base_x[2u * i + 1] = (double)ot_round_i16(ctx.ol.pts[i].ctrl_x);
      ctx.base_y[2u * i + 1] = (double)ot_round_i16(ctx.ol.pts[i].ctrl_y);
    }

    gvar_tuple_list_t list;
    memset(&list, 0, sizeof(list));
    list.n_tt_pts = n_tt;

    /* 1. 1D Axial Extremes */
    for (size_t a = 0; a < num_axes && ok; a++) {
      for (int s = -1; s <= 1 && ok; s += 2) {
        double c[MAX_GLYF_AXES] = {0};
        int16_t pq[MAX_GLYF_AXES] = {0};
        c[a] = (double)s;
        pq[a] = (int16_t)(s * 16384);
        if (!eval_hvgl_xy(&ctx, pidx, c, n_tt, ctx.exact_x, ctx.exact_y)) {
          snprintf(st.error_msg, sizeof(st.error_msg), "eval failed on gid %u 1D extreme", g);
          ok = false;
          break;
        }
        if (!add_residual_tuple(&ctx, &list, false, NULL, pq, NULL, true, NULL)) {
          snprintf(st.error_msg, sizeof(st.error_msg), "OOM adding gvar tuple for gid %u", g);
          ok = false;
          break;
        }
      }
    }

    /* 2. 1D Adaptive Midpoint Refinement */
    for (size_t a = 0; a < num_axes && ok; a++) {
      if (!refine_1d_rec(&ctx, pidx, &list, a, -1.0, 0.0, 0) ||
          !refine_1d_rec(&ctx, pidx, &list, a, 0.0, 1.0, 0)) {
        snprintf(st.error_msg, sizeof(st.error_msg), "failed 1D refinement on gid %u axis %zu", g, a);
        ok = false;
        break;
      }
    }

    /* 3. 2D Axial Corners */
    for (size_t a = 0; a < num_axes && ok; a++) {
      for (size_t b = a + 1; b < num_axes && ok; b++) {
        for (int sa = -1; sa <= 1 && ok; sa += 2) {
          for (int sb = -1; sb <= 1 && ok; sb += 2) {
            double c[MAX_GLYF_AXES] = {0};
            int16_t pq[MAX_GLYF_AXES] = {0};
            c[a] = (double)sa; c[b] = (double)sb;
            pq[a] = (int16_t)(sa * 16384);
            pq[b] = (int16_t)(sb * 16384);
            if (!eval_hvgl_xy(&ctx, pidx, c, n_tt, ctx.exact_x, ctx.exact_y)) {
              snprintf(st.error_msg, sizeof(st.error_msg), "eval failed on gid %u 2D corner", g);
              ok = false;
              break;
            }
            if (!add_residual_tuple(&ctx, &list, false, NULL, pq, NULL, false,
                                    NULL)) {
              snprintf(st.error_msg, sizeof(st.error_msg), "OOM adding 2D tuple for gid %u", g);
              ok = false;
              break;
            }
          }
        }
      }
    }

    /* 4. 3D Corners (matches build_shared_peaks for 3..4 axes) */
    if (ok && num_axes >= 3 && num_axes <= 4) {
      for (size_t a = 0; a < num_axes && ok; a++) {
        for (size_t b = a + 1; b < num_axes && ok; b++) {
          for (size_t d = b + 1; d < num_axes && ok; d++) {
            for (int sa = -1; sa <= 1 && ok; sa += 2) {
              for (int sb = -1; sb <= 1 && ok; sb += 2) {
                for (int sd = -1; sd <= 1 && ok; sd += 2) {
                  double c[MAX_GLYF_AXES] = {0};
                  int16_t pq[MAX_GLYF_AXES] = {0};
                  c[a] = (double)sa; c[b] = (double)sb; c[d] = (double)sd;
                  pq[a] = (int16_t)(sa * 16384);
                  pq[b] = (int16_t)(sb * 16384);
                  pq[d] = (int16_t)(sd * 16384);
                  if (!eval_hvgl_xy(&ctx, pidx, c, n_tt, ctx.exact_x, ctx.exact_y)) {
                    snprintf(st.error_msg, sizeof(st.error_msg), "eval failed on gid %u 3D corner", g);
                    ok = false;
                    break;
                  }
                  if (!add_residual_tuple(&ctx, &list, false, NULL, pq, NULL, false,
                                          NULL)) {
                    snprintf(st.error_msg, sizeof(st.error_msg), "OOM adding 3D tuple for gid %u", g);
                    ok = false;
                    break;
                  }
                }
              }
            }
          }
        }
      }
    }

    if (ok) {
      st.total_gvar_tuples += list.count;
      if (list.dropped_tuples > 0) {
        st.truncated_glyphs++;
        st.dropped_tuples += list.dropped_tuples;
      }
      serialize_glyph_gvar(&gvar_data, &list, num_axes);
      if (gvar_data.error) {
        snprintf(st.error_msg, sizeof(st.error_msg), "failed serializing gvar for gid %u", g);
        ok = false;
      }
    }
    for (size_t t = 0; t < list.count; t++) {
      free(list.items[t].dx);
      free(list.items[t].dy);
    }
    if (!ok) break;
  }

  ot_buf_u32(&loca_buf, (uint32_t)glyf_buf.len);
  if (num_axes > 0) gvar_offs[font->glyph_count] = (uint32_t)gvar_data.len;
  if (ok && (glyf_buf.error || loca_buf.error || gvar_data.error)) {
    snprintf(st.error_msg, sizeof(st.error_msg), "output buffer overflow or OOM");
    ok = false;
  }

  if (ok && glyf_buf.len == 0) {
    /* Ensure non-zero glyf table */
    ot_buf_u32(&glyf_buf, 0);
  }

  /* Assemble gvar table */
  ot_buf_t gvar_tbl;
  ot_buf_init(&gvar_tbl);
  if (ok && num_axes > 0) {
    uint32_t ng = font->glyph_count;
    uint32_t shared_off = 20u + (ng + 1u) * 4u;
    uint32_t data_arr_off = shared_off + (uint32_t)(num_shared_peaks * num_axes * 2u);
    ot_buf_u16(&gvar_tbl, 1);
    ot_buf_u16(&gvar_tbl, 0);
    ot_buf_u16(&gvar_tbl, (uint16_t)num_axes);
    ot_buf_u16(&gvar_tbl, (uint16_t)num_shared_peaks);
    ot_buf_u32(&gvar_tbl, shared_off);
    ot_buf_u16(&gvar_tbl, (uint16_t)ng);
    ot_buf_u16(&gvar_tbl, 1); /* flags = 32-bit offsets */
    ot_buf_u32(&gvar_tbl, data_arr_off);
    for (uint32_t g = 0; g <= ng; g++) ot_buf_u32(&gvar_tbl, gvar_offs[g]);
    for (size_t i = 0; i < num_shared_peaks; i++) {
      for (size_t a = 0; a < num_axes; a++) {
        ot_buf_i16(&gvar_tbl, shared_peaks[i].coords[a]);
      }
    }
    ot_buf_bytes(&gvar_tbl, gvar_data.data, gvar_data.len);
    if (gvar_tbl.error) ok = false;
  }

  if (ok) {
    st.glyf_size = glyf_buf.len;
    st.loca_size = loca_buf.len;
    st.gvar_size = gvar_tbl.len;

    size_t glyf_len = 0, loca_len = 0, gvar_len = 0;
    uint8_t *glyf_p = ot_buf_detach(&glyf_buf, &glyf_len);
    uint8_t *loca_p = ot_buf_detach(&loca_buf, &loca_len);
    uint8_t *gvar_p = (num_axes > 0) ? ot_buf_detach(&gvar_tbl, &gvar_len) : NULL;

    if (!glyf_p || !loca_p || (num_axes > 0 && !gvar_p)) {
      ok = false;
    } else {
      if (sfnt_set_table_shared(col, SFNT_TAG('g', 'l', 'y', 'f'), glyf_p, glyf_len)) {
        glyf_p = NULL;
      } else {
        ok = false;
      }
      if (ok && sfnt_set_table_shared(col, SFNT_TAG('l', 'o', 'c', 'a'), loca_p, loca_len)) {
        loca_p = NULL;
      } else {
        ok = false;
      }
      if (ok && num_axes > 0) {
        if (sfnt_set_table_shared(col, SFNT_TAG('g', 'v', 'a', 'r'), gvar_p, gvar_len)) {
          gvar_p = NULL;
        } else {
          ok = false;
        }
      }
    }
    free(glyf_p);
    free(loca_p);
    free(gvar_p);

    if (ok) {
      sfnt_drop_table(col, SFNT_TAG('h', 'v', 'g', 'l'));
      sfnt_drop_table(col, SFNT_TAG('h', 'v', 'p', 'm'));
      if (!sfnt_patch_head_and_maxp(col, (uint16_t)font->glyph_count,
                                    bbox.max_points,
                                    bbox.max_contours,
                                    bbox.has_bbox ? bbox.x_min : 0,
                                    bbox.has_bbox ? bbox.y_min : 0,
                                    bbox.has_bbox ? bbox.x_max : 0,
                                    bbox.has_bbox ? bbox.y_max : 0,
                                    NULL, 0, false)) {
        snprintf(st.error_msg, sizeof(st.error_msg), "failed patching head/maxp tables");
        ok = false;
      } else if (!sfnt_ensure_win_cmap(col)) {
        snprintf(st.error_msg, sizeof(st.error_msg), "failed patching cmap table");
        ok = false;
      }
    }
  }

  free(gvar_offs);
  free(shared_peaks);
  free(ctx.base_x);
  free(ctx.base_y);
  free(ctx.exact_x);
  free(ctx.exact_y);
  free(ctx.pred_x);
  free(ctx.pred_y);
  ot_buf_free(&glyf_buf);
  ot_buf_free(&loca_buf);
  ot_buf_free(&gvar_data);
  ot_buf_free(&gvar_tbl);
  hvgl_ws_free(&ctx.ws);
  hvgl_outline_free(&ctx.ol);
  if (out_stats) *out_stats = st;
  return ok;
}
