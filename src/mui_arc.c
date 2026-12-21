/* SPDX-License-Identifier: Apache-2.0 */
/* Rings and arcs, drawn one row at a time from integer geometry. Used by the
 * arc and spinner widgets. */
#include "mui_internal.h"

#if MUI_USE_ARC || MUI_USE_SPINNER

/* sin(0..90 degrees) in 1/4096 */
static const uint16_t sin_tab[91] = {
    0, 71, 143, 214, 286, 357, 428, 499, 570, 641, 711, 782, 852, 921, 991,
    1060, 1129, 1198, 1266, 1334, 1401, 1468, 1534, 1600, 1666, 1731, 1796, 1860, 1923, 1986,
    2048, 2110, 2171, 2231, 2290, 2349, 2408, 2465, 2522, 2578, 2633, 2687, 2741, 2793, 2845,
    2896, 2946, 2996, 3044, 3091, 3138, 3183, 3228, 3271, 3314, 3355, 3396, 3435, 3474, 3511,
    3547, 3582, 3617, 3650, 3681, 3712, 3742, 3770, 3798, 3824, 3849, 3873, 3896, 3917, 3937,
    3956, 3974, 3991, 4006, 4021, 4034, 4046, 4056, 4065, 4074, 4080, 4086, 4090, 4094, 4095,
    4096
};

int mui_sin4096(int deg)
{
    deg %= 360;
    if (deg < 0) deg += 360;
    if (deg <= 90) return sin_tab[deg];
    if (deg <= 180) return sin_tab[180 - deg];
    if (deg <= 270) return -sin_tab[deg - 180];
    return -sin_tab[360 - deg];
}

int mui_cos4096(int deg) { return mui_sin4096(deg + 90); }

static uint32_t isqrt(uint32_t v)
{
    uint32_t r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return r;
}

/* The degrees in 0..90 whose sine is closest to `ratio`/4096 */
static int asin_deg(int ratio)
{
    int lo = 0, hi = 90;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (sin_tab[mid] < ratio) lo = mid + 1;
        else hi = mid;
    }
    if (lo > 0 && ratio - sin_tab[lo - 1] < sin_tab[lo] - ratio) lo--;
    return lo;
}

int mui_angle_of(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, d;
    uint32_t r = isqrt((uint32_t)(dx * dx + dy * dy));
    if (!r) return 0;
    /* measure from the nearer axis, where the sine is steeper */
    d = ay <= ax ? asin_deg((int)((uint32_t)ay * 4096u / r)) : 90 - asin_deg((int)((uint32_t)ax * 4096u / r));
    if (dx >= 0) return dy >= 0 ? d : 360 - d;
    return dy >= 0 ? 180 - d : 180 + d;
}

#if MUI_CFG_AA && MUI_CFG_FORMAT != MUI_FMT_MONO1

static int cov16(int v) { return v < 0 ? 0 : v > 16 ? 16 : v; }

/* The smooth version works out a coverage for each pixel, in sixteenths, and
 * draws runs of equal coverage. A pixel needs a square root only when it is
 * within half a pixel of the inner or the outer circle. The sector's edges are
 * unit vectors in 1/4096, so a dot product is the distance to an edge. */
void mui_draw_arc(mui_canvas_t *c, mui_rect_t r, int16_t start, int16_t sweep, uint8_t width, mui_color_t color)
{
    int radius = (r.w < r.h ? r.w : r.h) / 2, inner = radius - width;
    int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    if (radius <= 0 || sweep <= 0) return;
    if (inner < 0) inner = 0;
    int sx = mui_cos4096(start), sy = mui_sin4096(start);
    int ex = mui_cos4096(start + sweep), ey = mui_sin4096(start + sweep);
    int from = -radius - 1, to = radius + 1;
    if (cy + from < c->clip.y) from = c->clip.y - cy;
    if (cy + to >= c->clip.y + c->clip.h) to = c->clip.y + c->clip.h - 1 - cy;
    for (int dy = from; dy <= to; dy++) {
        int rem = radius * radius + radius - dy * dy;           /* about (radius + 0.5) squared */
        if (rem < 0) continue;
        int hi = (int)isqrt((uint32_t)rem), lo = -hi, run = lo, run_a = 0;
        if (cx + lo < c->clip.x) lo = c->clip.x - cx;
        if (cx + hi >= c->clip.x + c->clip.w) hi = c->clip.x + c->clip.w - 1 - cx;
        for (int x = lo; x <= hi + 1; x++) {
            int a = 0, d2 = x * x + dy * dy;
            if (x <= hi && !(inner > 0 && d2 < inner * inner - inner)) {
                a = 16;
                if (d2 > radius * radius - radius || (inner > 0 && d2 < inner * inner + inner)) {
                    int d16 = (int)isqrt((uint32_t)d2 * 256u), in = d16 - inner * 16 + 8;
                    a = cov16(radius * 16 + 8 - d16);
                    if (inner > 0 && in < a) a = cov16(in);
                }
                if (a && sweep < 360) {
                    int c1 = cov16((sx * dy - sy * x) / 256 + 8), c2 = cov16((ey * x - ex * dy) / 256 + 8);
                    int s = (sweep <= 180) == (c1 < c2) ? c1 : c2;      /* both edges, or either one */
                    if (s < a) a = s;
                }
            }
            if (a == run_a) continue;
            if (run_a) mui_draw_fill_alpha(c, mui_rect(cx + run, cy + dy, x - run, 1), color, (uint8_t)(run_a * 255 / 16));
            run = x;
            run_a = a;
        }
    }
}

#else

static int floor_div(int a, int b)      /* b > 0 */
{
    int q = a / b;
    return (a % b < 0) ? q - 1 : q;
}

/* Keeps the part of [lo, hi] where A*dx + B*dy >= 0 for this dy. Returns false
 * if nothing is left. */
static bool half(int *lo, int *hi, int a, int b, int dy)
{
    int t = b * dy;
    if (a == 0) return t >= 0;
    if (a > 0) {
        int v = -floor_div(t, a);               /* dx >= ceil(-t / a) */
        if (v > *lo) *lo = v;
    } else {
        int v = floor_div(t, -a);               /* dx <= floor(t / -a) */
        if (v < *hi) *hi = v;
    }
    return *lo <= *hi;
}

/* The part of a span inside the sector that runs clockwise from vector s to e,
 * for a sector of at most 180 degrees */
static bool in_sector(int *lo, int *hi, int sx, int sy, int ex, int ey, int dy)
{
    return half(lo, hi, -sy, sx, dy) && half(lo, hi, ey, -ex, dy);
}

static void span(mui_canvas_t *c, int cx, int y, int lo, int hi, mui_color_t color)
{
    if (lo <= hi) mui_draw_fill(c, mui_rect(cx + lo, y, hi - lo + 1, 1), color);
}

/* Draws a span of the ring, limited to the sector */
static void ring_span(mui_canvas_t *c, int cx, int y, int dy, int lo, int hi, int sweep, int sx, int sy, int ex, int ey,
                      mui_color_t color)
{
    if (lo > hi) return;
    if (sweep >= 360) { span(c, cx, y, lo, hi, color); return; }
    if (sweep <= 180) {
        if (in_sector(&lo, &hi, sx, sy, ex, ey, dy)) span(c, cx, y, lo, hi, color);
        return;
    }
    /* more than half: everything except the empty sector from e back to s */
    int clo = lo, chi = hi;
    if (!in_sector(&clo, &chi, ex, ey, sx, sy, dy)) { span(c, cx, y, lo, hi, color); return; }
    span(c, cx, y, lo, clo - 1, color);
    span(c, cx, y, chi + 1, hi, color);
}

void mui_draw_arc(mui_canvas_t *c, mui_rect_t r, int16_t start, int16_t sweep, uint8_t width, mui_color_t color)
{
    int radius = (r.w < r.h ? r.w : r.h) / 2, inner = radius - width;
    int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    if (radius <= 0 || sweep <= 0) return;
    if (sweep > 360) sweep = 360;
    if (inner < 0) inner = 0;
    int sx = mui_cos4096(start), sy = mui_sin4096(start);
    int ex = mui_cos4096(start + sweep), ey = mui_sin4096(start + sweep);
    int from = -radius, to = radius;
    if (cy + from < c->clip.y) from = c->clip.y - cy;
    if (cy + to >= c->clip.y + c->clip.h) to = c->clip.y + c->clip.h - 1 - cy;
    for (int dy = from; dy <= to; dy++) {
        int xo = (int)isqrt((uint32_t)(radius * radius - dy * dy));
        int hole = inner * inner - dy * dy;
        int xi = hole > 0 ? (int)isqrt((uint32_t)(hole - 1)) : -1;
        if (xi < 0) {
            ring_span(c, cx, cy + dy, dy, -xo, xo, sweep, sx, sy, ex, ey, color);
        } else {
            ring_span(c, cx, cy + dy, dy, -xo, -xi - 1, sweep, sx, sy, ex, ey, color);
            ring_span(c, cx, cy + dy, dy, xi + 1, xo, sweep, sx, sy, ex, ey, color);
        }
    }
}
#endif                                  /* smooth or hard edges */

#else
typedef int mui_unused_t;
#endif
