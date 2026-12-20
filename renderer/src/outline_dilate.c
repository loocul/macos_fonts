/* SPDX-License-Identifier: MIT */
#include "outline_dilate.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_OUTLINE_POINTS 32000U
#define MAX_OUTLINE_CONTOURS 32000U
#define ROOT_EPS 1e-7
#define DIR_EPS 1e-9

typedef struct {
    double x;
    double y;
} dpt_t;

/* ---- Pass 1: exact signed area (Green's theorem) ---- */

typedef struct {
    double area;
    dpt_t start;
    dpt_t cur;
    bool open;
} area_state_t;

static void area_close_if_open(area_state_t *st) {
    if (!st->open) return;
    st->area += 0.5 * (st->start.x - st->cur.x) * (st->cur.y + st->start.y);
    st->cur = st->start;
    st->open = false;
}

static int area_move_to(const FT_Vector *to, void *user) {
    area_state_t *st = (area_state_t *)user;
    area_close_if_open(st);
    st->start.x = (double)to->x;
    st->start.y = (double)to->y;
    st->cur = st->start;
    st->open = true;
    return 0;
}

static int area_line_to(const FT_Vector *to, void *user) {
    area_state_t *st = (area_state_t *)user;
    double x1 = (double)to->x;
    double y1 = (double)to->y;
    st->area += 0.5 * (x1 - st->cur.x) * (st->cur.y + y1);
    st->cur.x = x1;
    st->cur.y = y1;
    st->open = true;
    return 0;
}

static int area_conic_to(const FT_Vector *control, const FT_Vector *to, void *user) {
    area_state_t *st = (area_state_t *)user;
    double x0 = st->cur.x, y0 = st->cur.y;
    double x1 = (double)control->x, y1 = (double)control->y;
    double x2 = (double)to->x, y2 = (double)to->y;
    st->area += ((x1 - x0) * (3.0 * y0 + 2.0 * y1 + y2) +
                 (x2 - x1) * (y0 + 2.0 * y1 + 3.0 * y2)) /
                6.0;
    st->cur.x = x2;
    st->cur.y = y2;
    st->open = true;
    return 0;
}

static int area_cubic_to(const FT_Vector *c1, const FT_Vector *c2,
                         const FT_Vector *to, void *user) {
    area_state_t *st = (area_state_t *)user;
    double x0 = st->cur.x, y0 = st->cur.y;
    double x1 = (double)c1->x, y1 = (double)c1->y;
    double x2 = (double)c2->x, y2 = (double)c2->y;
    double x3 = (double)to->x, y3 = (double)to->y;
    st->area += ((x1 - x0) * (10.0 * y0 + 6.0 * y1 + 3.0 * y2 + y3) +
                 (x2 - x1) * (4.0 * y0 + 6.0 * y1 + 6.0 * y2 + 4.0 * y3) +
                 (x3 - x2) * (y0 + 3.0 * y1 + 6.0 * y2 + 10.0 * y3)) /
                20.0;
    st->cur.x = x3;
    st->cur.y = y3;
    st->open = true;
    return 0;
}

/* ---- Pass 2: monotonic splitting & quadrant-shifted miter/bevel offset ---- */

typedef enum {
    SEG_LINE = 0,
    SEG_QUAD = 1,
    SEG_CUBIC = 2,
} seg_kind_t;

typedef struct {
    seg_kind_t kind;
    dpt_t p0;
    dpt_t c1;
    dpt_t c2;
    dpt_t p_end;
    dpt_t t0;
    dpt_t t1;
    dpt_t off0;
    dpt_t off1;
} mono_seg_t;

typedef struct {
    FT_Vector *pts;
    unsigned char *tags;
    macsmooth_ft_contour_t *contours;
    size_t n_pts;
    size_t pts_cap;
    size_t n_contours;
    size_t contours_cap;

    size_t contour_start_idx;
    dpt_t start;
    dpt_t cur;
    bool open;
    bool failed;

    mono_seg_t stack_segs[64];
    mono_seg_t *segs;
    size_t n_segs;
    size_t segs_cap;

    double dx;
    double dy;
    double dir_sign;
    double x_bias;
    double y_bias;
} dilate_emit_t;

static dpt_t pt_add(dpt_t a, dpt_t b) { return (dpt_t){a.x + b.x, a.y + b.y}; }
static dpt_t pt_sub(dpt_t a, dpt_t b) { return (dpt_t){a.x - b.x, a.y - b.y}; }
static dpt_t pt_scale(dpt_t a, double s) { return (dpt_t){a.x * s, a.y * s}; }
static double pt_cross(dpt_t a, dpt_t b) { return a.x * b.y - a.y * b.x; }
static double pt_dot(dpt_t a, dpt_t b) { return a.x * b.x + a.y * b.y; }

static bool normalize_dir(dpt_t v, dpt_t *unit_out) {
    double len = hypot(v.x, v.y);
    if (!isfinite(len) || len <= DIR_EPS) return false;
    unit_out->x = v.x / len;
    unit_out->y = v.y / len;
    return true;
}

static dpt_t outward_offset(const dilate_emit_t *em, dpt_t delta) {
    double sdx = (fabs(delta.x) < 1e-9) ? 0.0 : delta.x;
    double sdy = (fabs(delta.y) < 1e-9) ? 0.0 : delta.y;
    double sx = 0.0;
    if (sdy > 0.0) sx = em->dir_sign * em->dx;
    else if (sdy < 0.0) sx = -em->dir_sign * em->dx;
    double sy = 0.0;
    if (sdx > 0.0) sy = -em->dir_sign * em->dy;
    else if (sdx < 0.0) sy = em->dir_sign * em->dy;
    return (dpt_t){sx, sy};
}

static bool ensure_pts_cap(dilate_emit_t *em, size_t extra) {
    if (em->failed) return false;
    if (em->n_pts + extra > MAX_OUTLINE_POINTS) {
        em->failed = true;
        return false;
    }
    if (em->n_pts + extra <= em->pts_cap) return true;

    size_t new_cap = em->pts_cap ? em->pts_cap * 2 : 128;
    while (new_cap < em->n_pts + extra) new_cap *= 2;
    if (new_cap > MAX_OUTLINE_POINTS) new_cap = MAX_OUTLINE_POINTS;

    FT_Vector *np = (FT_Vector *)realloc(em->pts, new_cap * sizeof(FT_Vector));
    if (!np) {
        em->failed = true;
        return false;
    }
    em->pts = np;
    unsigned char *nt = (unsigned char *)realloc(em->tags, new_cap * sizeof(unsigned char));
    if (!nt) {
        em->failed = true;
        return false;
    }
    em->tags = nt;
    em->pts_cap = new_cap;
    return true;
}

static bool emit_point(dilate_emit_t *em, FT_Pos x, FT_Pos y, unsigned char tag) {
    if (!ensure_pts_cap(em, 1)) return false;
    em->pts[em->n_pts].x = x;
    em->pts[em->n_pts].y = y;
    em->tags[em->n_pts] = tag;
    em->n_pts++;
    return true;
}

static bool ensure_contours_cap(dilate_emit_t *em, size_t extra) {
    if (em->failed) return false;
    if (em->n_contours + extra > MAX_OUTLINE_CONTOURS) {
        em->failed = true;
        return false;
    }
    if (em->n_contours + extra <= em->contours_cap) return true;

    size_t new_cap = em->contours_cap ? em->contours_cap * 2 : 16;
    while (new_cap < em->n_contours + extra) new_cap *= 2;
    if (new_cap > MAX_OUTLINE_CONTOURS) new_cap = MAX_OUTLINE_CONTOURS;

    macsmooth_ft_contour_t *nc =
        (macsmooth_ft_contour_t *)realloc(em->contours, new_cap * sizeof(macsmooth_ft_contour_t));
    if (!nc) {
        em->failed = true;
        return false;
    }
    em->contours = nc;
    em->contours_cap = new_cap;
    return true;
}

static bool push_seg(dilate_emit_t *em, const mono_seg_t *seg) {
    if (em->failed) return false;
    if (em->n_segs >= MAX_OUTLINE_POINTS) {
        em->failed = true;
        return false;
    }
    if (em->n_segs == em->segs_cap) {
        size_t new_cap = em->segs_cap * 2u;
        mono_seg_t *ns;
        if (em->segs == em->stack_segs) {
            ns = (mono_seg_t *)malloc(new_cap * sizeof(mono_seg_t));
            if (ns) memcpy(ns, em->stack_segs, em->n_segs * sizeof(mono_seg_t));
        } else {
            ns = (mono_seg_t *)realloc(em->segs, new_cap * sizeof(mono_seg_t));
        }
        if (!ns) {
            em->failed = true;
            return false;
        }
        em->segs = ns;
        em->segs_cap = new_cap;
    }
    em->segs[em->n_segs++] = *seg;
    return true;
}

static void add_line_seg(dilate_emit_t *em, dpt_t p0, dpt_t p1) {
    dpt_t t;
    if (!normalize_dir(pt_sub(p1, p0), &t)) return;
    dpt_t off = outward_offset(em, pt_sub(p1, p0));
    mono_seg_t seg;
    memset(&seg, 0, sizeof(seg));
    seg.kind = SEG_LINE;
    seg.p0 = p0;
    seg.p_end = p1;
    seg.t0 = t;
    seg.t1 = t;
    seg.off0 = off;
    seg.off1 = off;
    push_seg(em, &seg);
}

static void add_quad_seg(dilate_emit_t *em, dpt_t p0, dpt_t q1, dpt_t p2) {
    dpt_t chord = pt_sub(p2, p0);
    dpt_t fallback_t;
    if (!normalize_dir(chord, &fallback_t)) return;

    dpt_t t0, t1;
    if (!normalize_dir(pt_sub(q1, p0), &t0)) t0 = fallback_t;
    if (!normalize_dir(pt_sub(p2, q1), &t1)) t1 = fallback_t;
    dpt_t off = outward_offset(em, chord);

    mono_seg_t seg;
    memset(&seg, 0, sizeof(seg));
    seg.kind = SEG_QUAD;
    seg.p0 = p0;
    seg.c1 = q1;
    seg.p_end = p2;
    seg.t0 = t0;
    seg.t1 = t1;
    seg.off0 = off;
    seg.off1 = off;
    push_seg(em, &seg);
}

static void add_cubic_seg(dilate_emit_t *em, dpt_t p0, dpt_t c1, dpt_t c2, dpt_t p3) {
    dpt_t chord = pt_sub(p3, p0);
    dpt_t fallback_t;
    if (!normalize_dir(chord, &fallback_t)) return;

    dpt_t t0, t1;
    if (!normalize_dir(pt_sub(c1, p0), &t0) &&
        !normalize_dir(pt_sub(c2, p0), &t0)) {
        t0 = fallback_t;
    }
    if (!normalize_dir(pt_sub(p3, c2), &t1) &&
        !normalize_dir(pt_sub(p3, c1), &t1)) {
        t1 = fallback_t;
    }
    dpt_t off = outward_offset(em, chord);

    mono_seg_t seg;
    memset(&seg, 0, sizeof(seg));
    seg.kind = SEG_CUBIC;
    seg.p0 = p0;
    seg.c1 = c1;
    seg.c2 = c2;
    seg.p_end = p3;
    seg.t0 = t0;
    seg.t1 = t1;
    seg.off0 = off;
    seg.off1 = off;
    push_seg(em, &seg);
}

static FT_Pos round_coord_x(const dilate_emit_t *em, double x) {
    return (FT_Pos)llround(x + em->x_bias);
}

static FT_Pos round_coord_y(const dilate_emit_t *em, double y) {
    return (FT_Pos)llround(y + em->y_bias);
}

static void emit_on_point(dilate_emit_t *em, dpt_t pt) {
    FT_Pos x = round_coord_x(em, pt.x);
    FT_Pos y = round_coord_y(em, pt.y);
    if (em->n_pts == em->contour_start_idx) {
        emit_point(em, x, y, FT_CURVE_TAG_ON);
    } else {
        FT_Vector prev = em->pts[em->n_pts - 1];
        if (prev.x != x || prev.y != y) {
            emit_point(em, x, y, FT_CURVE_TAG_ON);
        }
    }
}

/* Solve (v + off_in) + u * t_in = (v + off_out) + w * t_out for join point M. */
static bool resolve_corner_join(const dilate_emit_t *em, dpt_t v,
                                dpt_t t_in, dpt_t off_in,
                                dpt_t t_out, dpt_t off_out,
                                dpt_t *end_in_out, dpt_t *start_next_out) {
    double cross = pt_cross(t_in, t_out);
    double dot = pt_dot(t_in, t_out);

    if (fabs(cross) < 1e-4 && dot > 0.0) {
        dpt_t m = pt_add(v, pt_scale(pt_add(off_in, off_out), 0.5));
        *end_in_out = m;
        *start_next_out = m;
        return true;
    }

    bool is_convex = (em->dir_sign * cross) > 0.0;
    bool parallel_bad = (fabs(cross) < 1e-4) || (dot <= -0.999);

    if (!parallel_bad) {
        dpt_t diff = pt_sub(off_out, off_in);
        double u = pt_cross(diff, t_out) / cross;
        dpt_t m = pt_add(pt_add(v, off_in), pt_scale(t_in, u));
        dpt_t disp = pt_sub(m, v);

        if (is_convex) {
            /* Gentle or orthogonal convex corners keep exact box miter; sharp ones bevel. */
            if (isfinite(m.x) && isfinite(m.y) &&
                fabs(disp.x) <= em->dx * 1.15 + 1e-6 &&
                fabs(disp.y) <= em->dy * 1.15 + 1e-6) {
                *end_in_out = m;
                *start_next_out = m;
                return true;
            }
        } else {
            /* Concave / inner counter corners stay single-vertex to prevent self-intersection. */
            if (isfinite(m.x) && isfinite(m.y)) {
                double dist = hypot(disp.x, disp.y);
                double limit = 2.0 * hypot(em->dx, em->dy) + 1e-6;
                if (dist > limit && dist > DIR_EPS) {
                    m = pt_add(v, pt_scale(disp, limit / dist));
                }
                *end_in_out = m;
                *start_next_out = m;
                return true;
            }
        }
    }

    if (!is_convex) {
        dpt_t m = pt_add(v, pt_scale(pt_add(off_in, off_out), 0.5));
        *end_in_out = m;
        *start_next_out = m;
        return true;
    }

    *end_in_out = pt_add(v, off_in);
    *start_next_out = pt_add(v, off_out);
    return true;
}

static dpt_t shifted_quad_ctrl(const dilate_emit_t *em, const mono_seg_t *seg,
                               dpt_t s_start, dpt_t s_end) {
    double cross = pt_cross(seg->t0, seg->t1);
    if (fabs(cross) > 1e-3) {
        dpt_t diff = pt_sub(s_end, s_start);
        double u = pt_cross(diff, seg->t1) / cross;
        double w = pt_cross(diff, seg->t0) / cross;
        if (u > 0.0 && w < 0.0 && isfinite(u)) {
            dpt_t q = pt_add(s_start, pt_scale(seg->t0, u));
            double d = hypot(q.x - seg->c1.x, q.y - seg->c1.y);
            if (isfinite(d) && d <= 2.5 * hypot(em->dx, em->dy) + 1e-6) {
                return q;
            }
        }
    }
    dpt_t shift = pt_scale(pt_add(pt_sub(s_start, seg->p0), pt_sub(s_end, seg->p_end)), 0.5);
    return pt_add(seg->c1, shift);
}

static void flush_contour(dilate_emit_t *em) {
    size_t m = em->n_segs;
    em->n_segs = 0;
    if (m == 0 || em->failed) return;

    dpt_t stack_starts[64], stack_ends[64];
    dpt_t *starts = stack_starts;
    dpt_t *ends = stack_ends;
    if (m > 64) {
        starts = (dpt_t *)malloc(m * sizeof(dpt_t));
        ends = (dpt_t *)malloc(m * sizeof(dpt_t));
        if (!starts || !ends) {
            free(starts);
            free(ends);
            em->failed = true;
            return;
        }
    }

    for (size_t i = 0; i < m; i++) {
        size_t prev = (i + m - 1) % m;
        resolve_corner_join(em, em->segs[i].p0,
                            em->segs[prev].t1, em->segs[prev].off1,
                            em->segs[i].t0, em->segs[i].off0,
                            &ends[prev], &starts[i]);
    }

    em->contour_start_idx = em->n_pts;
    for (size_t i = 0; i < m && !em->failed; i++) {
        const mono_seg_t *seg = &em->segs[i];
        dpt_t s0 = starts[i];
        dpt_t s1 = ends[i];
        emit_on_point(em, s0);
        if (em->failed) break;

        if (seg->kind == SEG_LINE) {
            emit_on_point(em, s1);
        } else if (seg->kind == SEG_QUAD) {
            dpt_t q1 = shifted_quad_ctrl(em, seg, s0, s1);
            emit_point(em, round_coord_x(em, q1.x), round_coord_y(em, q1.y), FT_CURVE_TAG_CONIC);
            if (!em->failed) {
                emit_point(em, round_coord_x(em, s1.x), round_coord_y(em, s1.y), FT_CURVE_TAG_ON);
            }
        } else {
            dpt_t c1 = pt_add(seg->c1, pt_sub(s0, seg->p0));
            dpt_t c2 = pt_add(seg->c2, pt_sub(s1, seg->p_end));
            emit_point(em, round_coord_x(em, c1.x), round_coord_y(em, c1.y), FT_CURVE_TAG_CUBIC);
            if (!em->failed) {
                emit_point(em, round_coord_x(em, c2.x), round_coord_y(em, c2.y), FT_CURVE_TAG_CUBIC);
            }
            if (!em->failed) {
                emit_point(em, round_coord_x(em, s1.x), round_coord_y(em, s1.y), FT_CURVE_TAG_ON);
            }
        }
    }

    if (m > 64) {
        free(starts);
        free(ends);
    }

    size_t count = em->n_pts - em->contour_start_idx;
    if (count >= 3) {
        FT_Vector first = em->pts[em->contour_start_idx];
        FT_Vector last = em->pts[em->n_pts - 1];
        if (first.x == last.x && first.y == last.y &&
            em->tags[em->n_pts - 2] == FT_CURVE_TAG_ON) {
            em->n_pts--;
            count--;
        }
    }

    if (count < 2 || em->failed) {
        em->n_pts = em->contour_start_idx;
        return;
    }

    if (ensure_contours_cap(em, 1)) {
        em->contours[em->n_contours++] = (macsmooth_ft_contour_t)(em->n_pts - 1);
        em->contour_start_idx = em->n_pts;
    }
}

static size_t sort_dedup_roots(double *roots, size_t n) {
    for (size_t i = 1; i < n; i++) {
        double key = roots[i];
        size_t j = i;
        while (j > 0 && roots[j - 1] > key) {
            roots[j] = roots[j - 1];
            j--;
        }
        roots[j] = key;
    }
    size_t out = 0;
    for (size_t i = 0; i < n; i++) {
        if (roots[i] > ROOT_EPS && roots[i] < 1.0 - ROOT_EPS) {
            if (out == 0 || roots[i] - roots[out - 1] > ROOT_EPS) {
                roots[out++] = roots[i];
            }
        }
    }
    return out;
}

static dpt_t lerp_pt(dpt_t a, dpt_t b, double t) {
    return (dpt_t){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

static void split_quad(dpt_t p0, dpt_t p1, dpt_t p2, double t,
                       dpt_t *l1, dpt_t *mid, dpt_t *r1) {
    dpt_t q0 = lerp_pt(p0, p1, t);
    dpt_t q1 = lerp_pt(p1, p2, t);
    *l1 = q0;
    *r1 = q1;
    *mid = lerp_pt(q0, q1, t);
}

static void split_cubic(dpt_t p0, dpt_t p1, dpt_t p2, dpt_t p3, double t,
                        dpt_t *l1, dpt_t *l2, dpt_t *mid, dpt_t *r1, dpt_t *r2) {
    dpt_t q0 = lerp_pt(p0, p1, t);
    dpt_t q1 = lerp_pt(p1, p2, t);
    dpt_t q2 = lerp_pt(p2, p3, t);
    dpt_t r0 = lerp_pt(q0, q1, t);
    dpt_t s1 = lerp_pt(q1, q2, t);
    *l1 = q0;
    *l2 = r0;
    *r1 = s1;
    *r2 = q2;
    *mid = lerp_pt(r0, s1, t);
}

static void collect_cubic_roots_1d(double p0, double p1, double p2, double p3,
                                   double *roots, size_t *n) {
    /* Solve a*t^2 + 2*b*t + c = 0 for B'(t)/3 = 0. */
    double a = p3 - p0 + 3.0 * (p1 - p2);
    double b = p2 + p0 - 2.0 * p1;
    double c = p1 - p0;

    if (fabs(a) < 1e-12) {
        if (fabs(b) >= 1e-12) {
            roots[(*n)++] = -c / (2.0 * b);
        }
        return;
    }

    double disc = b * b - a * c;
    if (disc < 0.0) return;

    double s = sqrt(disc);
    double q = -(b + copysign(s, b));
    if (fabs(q) >= 1e-18) {
        roots[(*n)++] = q / a;
        roots[(*n)++] = c / q;
    } else {
        roots[(*n)++] = (-b + s) / a;
        roots[(*n)++] = (-b - s) / a;
    }
}

static void close_contour(dilate_emit_t *em) {
    if (!em->open) return;
    add_line_seg(em, em->cur, em->start);
    em->cur = em->start;
    em->open = false;
    flush_contour(em);
}

static int emit_move_to(const FT_Vector *to, void *user) {
    dilate_emit_t *em = (dilate_emit_t *)user;
    close_contour(em);
    if (em->failed) return -1;
    em->start.x = (double)to->x;
    em->start.y = (double)to->y;
    em->cur = em->start;
    em->open = true;
    return 0;
}

static int emit_line_to(const FT_Vector *to, void *user) {
    dilate_emit_t *em = (dilate_emit_t *)user;
    dpt_t next = {(double)to->x, (double)to->y};
    add_line_seg(em, em->cur, next);
    em->cur = next;
    em->open = true;
    return em->failed ? -1 : 0;
}

static int emit_conic_to(const FT_Vector *control, const FT_Vector *to, void *user) {
    dilate_emit_t *em = (dilate_emit_t *)user;
    dpt_t p0 = em->cur;
    dpt_t p1 = {(double)control->x, (double)control->y};
    dpt_t p2 = {(double)to->x, (double)to->y};

    double roots[2];
    size_t nr = 0;
    double dx_den = p0.x - 2.0 * p1.x + p2.x;
    if (fabs(dx_den) >= 1e-12) roots[nr++] = (p0.x - p1.x) / dx_den;
    double dy_den = p0.y - 2.0 * p1.y + p2.y;
    if (fabs(dy_den) >= 1e-12) roots[nr++] = (p0.y - p1.y) / dy_den;
    nr = sort_dedup_roots(roots, nr);

    double prev_t = 0.0;
    for (size_t i = 0; i < nr && !em->failed; i++) {
        double u = (roots[i] - prev_t) / (1.0 - prev_t);
        if (u > ROOT_EPS && u < 1.0 - ROOT_EPS) {
            dpt_t l1, mid, r1;
            split_quad(p0, p1, p2, u, &l1, &mid, &r1);
            add_quad_seg(em, p0, l1, mid);
            p0 = mid;
            p1 = r1;
            prev_t = roots[i];
        }
    }
    if (!em->failed) add_quad_seg(em, p0, p1, p2);

    em->cur = p2;
    em->open = true;
    return em->failed ? -1 : 0;
}

static int emit_cubic_to(const FT_Vector *c1_in, const FT_Vector *c2_in,
                         const FT_Vector *to, void *user) {
    dilate_emit_t *em = (dilate_emit_t *)user;
    dpt_t p0 = em->cur;
    dpt_t p1 = {(double)c1_in->x, (double)c1_in->y};
    dpt_t p2 = {(double)c2_in->x, (double)c2_in->y};
    dpt_t p3 = {(double)to->x, (double)to->y};

    double roots[4];
    size_t nr = 0;
    collect_cubic_roots_1d(p0.x, p1.x, p2.x, p3.x, roots, &nr);
    collect_cubic_roots_1d(p0.y, p1.y, p2.y, p3.y, roots, &nr);
    nr = sort_dedup_roots(roots, nr);

    double prev_t = 0.0;
    for (size_t i = 0; i < nr && !em->failed; i++) {
        double u = (roots[i] - prev_t) / (1.0 - prev_t);
        if (u > ROOT_EPS && u < 1.0 - ROOT_EPS) {
            dpt_t l1, l2, mid, r1, r2;
            split_cubic(p0, p1, p2, p3, u, &l1, &l2, &mid, &r1, &r2);
            add_cubic_seg(em, p0, l1, l2, mid);
            p0 = mid;
            p1 = r1;
            p2 = r2;
            prev_t = roots[i];
        }
    }
    if (!em->failed) add_cubic_seg(em, p0, p1, p2, p3);

    em->cur = p3;
    em->open = true;
    return em->failed ? -1 : 0;
}

bool macsmooth_outline_dilate_cg(FT_Outline *outline,
                                 macsmooth_outline_buf_t *buf,
                                 double dx_px, double dy_px,
                                 bool center_x,
                                 const macsmooth_outline_syms_t *syms) {
    if (!outline || !buf || !syms || !syms->FT_Outline_Decompose) return false;
    if (outline->n_points <= 0 || outline->n_contours <= 0) return false;

    static const FT_Outline_Funcs k_area_funcs = {
        .move_to = area_move_to,
        .line_to = area_line_to,
        .conic_to = area_conic_to,
        .cubic_to = area_cubic_to,
        .shift = 0,
        .delta = 0,
    };

    area_state_t area_st;
    memset(&area_st, 0, sizeof(area_st));
    if (syms->FT_Outline_Decompose(outline, &k_area_funcs, &area_st) != 0) {
        return false;
    }
    area_close_if_open(&area_st);
    if (!isfinite(area_st.area) || fabs(area_st.area) < 1e-6) {
        return false;
    }

    static const FT_Outline_Funcs k_emit_funcs = {
        .move_to = emit_move_to,
        .line_to = emit_line_to,
        .conic_to = emit_conic_to,
        .cubic_to = emit_cubic_to,
        .shift = 0,
        .delta = 0,
    };

    double dx = dx_px * 64.0;
    double dy = dy_px * 64.0;

    dilate_emit_t em;
    memset(&em, 0, sizeof(em));
    em.pts = buf->points;
    em.tags = buf->tags;
    em.contours = buf->contours;
    em.pts_cap = buf->points_cap;
    em.contours_cap = buf->contours_cap;
    em.segs = em.stack_segs;
    em.segs_cap = sizeof(em.stack_segs) / sizeof(em.stack_segs[0]);
    em.dx = dx;
    em.dy = dy;
    em.dir_sign = (area_st.area > 0.0) ? -1.0 : 1.0;
    em.x_bias = center_x ? 0.0 : dx;
    em.y_bias = dy;

    FT_Error err = syms->FT_Outline_Decompose(outline, &k_emit_funcs, &em);
    close_contour(&em);
    if (em.segs != em.stack_segs) free(em.segs);

    /* Always keep latest realloc pointers in buf so we never leak on failure. */
    buf->points = em.pts;
    buf->tags = em.tags;
    buf->contours = em.contours;
    buf->points_cap = em.pts_cap;
    buf->contours_cap = em.contours_cap;

    if (err != 0 || em.failed || em.n_contours == 0 || em.n_pts < 2) {
        return false;
    }

    outline->n_points = (macsmooth_ft_contour_t)em.n_pts;
    outline->n_contours = (macsmooth_ft_contour_t)em.n_contours;
    outline->points = buf->points;
    outline->tags = buf->tags;
    outline->contours = buf->contours;
    outline->flags &= ~FT_OUTLINE_OWNER;
    return true;
}
