/* SPDX-License-Identifier: Apache-2.0 */
/* Shapes drawn into a canvas, built on the 2D operations */
#include "mui_internal.h"

#if MUI_CFG_AA && MUI_CFG_FORMAT != MUI_FMT_MONO1
#define SOFT_EDGES 1
#else
#define SOFT_EDGES 0
#endif

static void fill_a(mui_canvas_t *c, mui_rect_t r, mui_color_t color, uint32_t alpha)
{
    if (!mui_rect_intersect(&r, c->clip)) return;
    r.x = (int16_t)(r.x - c->ox);
    r.y = (int16_t)(r.y - c->oy);
    mui_2d_fill(&c->surf, r, color, (uint8_t)alpha);
}

void mui_draw_fill(mui_canvas_t *c, mui_rect_t r, mui_color_t color) { fill_a(c, r, color, 255); }

#if SOFT_EDGES && (MUI_USE_ARC || MUI_USE_SPINNER)
void mui_draw_fill_alpha(mui_canvas_t *c, mui_rect_t r, mui_color_t color, uint8_t alpha) { fill_a(c, r, color, alpha); }
#endif

void mui_draw_frame(mui_canvas_t *c, mui_rect_t r, mui_color_t color)
{
    if (r.w <= 0 || r.h <= 0) return;
    fill_a(c, mui_rect(r.x, r.y, r.w, 1), color, 255);
    fill_a(c, mui_rect(r.x, r.y + r.h - 1, r.w, 1), color, 255);
    fill_a(c, mui_rect(r.x, r.y, 1, r.h), color, 255);
    fill_a(c, mui_rect(r.x + r.w - 1, r.y, 1, r.h), color, 255);
}

static uint32_t isqrt32(uint32_t v)
{
    uint32_t res = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= res + bit) { v -= res + bit; res = (res >> 1) + bit; }
        else res >>= 1;
        bit >>= 2;
    }
    return res;
}

/* ------------------------------------------------------------ rounded shapes */

/* A rounded rectangle of size w*h, described by its corners. All the shape
 * functions turn into rows of coverage values, 0 to 255 for each pixel. */
typedef struct { int w, h; int tl, tr, br, bl; } shape_t;

static int clamp_radius(int rad, int w, int h)
{
    int max = (w < h ? w : h) / 2;
    return rad < 0 ? 0 : rad > max ? max : rad;
}

static shape_t shape_make(int w, int h, mui_corners_t k)
{
    shape_t s;
    s.w = w; s.h = h;
    s.tl = clamp_radius(k.tl, w, h); s.tr = clamp_radius(k.tr, w, h);
    s.br = clamp_radius(k.br, w, h); s.bl = clamp_radius(k.bl, w, h);
    return s;
}

/* The coverage of one pixel in a corner of the given radius. (dx, dy) counts
 * pixels from the outermost corner pixel. Distances are in sixteenths. */
static uint32_t corner_cov(int rad, int dx, int dy)
{
    int ex = (2 * (rad - dx) - 1) * 8, ey = (2 * (rad - dy) - 1) * 8;
    int a = rad * 16 - (int)isqrt32((uint32_t)(ex * ex + ey * ey)) + 8;
    if (a <= 0) return 0;
    if (a >= 16) return 255;
#if SOFT_EDGES
    return (uint32_t)a * 255u / 16u;
#else
    return a >= 8 ? 255u : 0u;
#endif
}

static uint32_t cov(const shape_t *s, int x, int y)
{
    if (x < 0 || y < 0 || x >= s->w || y >= s->h) return 0;
    if (x < s->tl && y < s->tl) return corner_cov(s->tl, x, y);
    if (x >= s->w - s->tr && y < s->tr) return corner_cov(s->tr, s->w - 1 - x, y);
    if (x >= s->w - s->br && y >= s->h - s->br) return corner_cov(s->br, s->w - 1 - x, s->h - 1 - y);
    if (x < s->bl && y >= s->h - s->bl) return corner_cov(s->bl, x, s->h - 1 - y);
    return 255;
}

mui_color_t mui_color_mix(mui_color_t a, mui_color_t b, uint32_t t)
{
    uint32_t ch[3];
    for (int i = 0; i < 3; i++) {
        uint32_t s = (a >> (16 - 8 * i)) & 255u, d = (b >> (16 - 8 * i)) & 255u;
        ch[i] = (s * (255u - t) + d * t + 127u) / 255u;
    }
    return MUI_RGB(ch[0], ch[1], ch[2]);
}

static mui_color_t lerp_color(mui_color_t a, mui_color_t b, int pos, int span)
{
    if (span <= 0 || a == b) return a;
    return mui_color_mix(a, b, (uint32_t)pos * 255u / (uint32_t)span);
}

/* Draws a shape row by row. `bw` is 0 to fill it, or the width of a border
 * that follows its inside edge. The color runs from `top` to `bottom`. Solid
 * runs become one fill, so only the corners and edges cost much. */
static void draw_shape(mui_canvas_t *c, mui_rect_t r, mui_corners_t k, int bw, mui_color_t top,
                       mui_color_t bottom, uint32_t alpha)
{
    if (r.w <= 0 || r.h <= 0 || !alpha) return;
    shape_t out = shape_make(r.w, r.h, k), in;
    if (bw > 0) {
        mui_corners_t ik = { (uint8_t)(k.tl > bw ? k.tl - bw : 0), (uint8_t)(k.tr > bw ? k.tr - bw : 0),
                             (uint8_t)(k.br > bw ? k.br - bw : 0), (uint8_t)(k.bl > bw ? k.bl - bw : 0) };
        in = shape_make(r.w - 2 * bw, r.h - 2 * bw, ik);
    } else {
        in.w = in.h = in.tl = in.tr = in.br = in.bl = 0;
    }

    int y0 = c->clip.y > r.y ? c->clip.y - r.y : 0;
    int y1 = c->clip.y + c->clip.h - r.y < r.h ? c->clip.y + c->clip.h - r.y : r.h;
    for (int y = y0; y < y1; y++) {
        mui_color_t color = lerp_color(top, bottom, y, r.h - 1);
        int lz = y < out.tl ? out.tl : y >= out.h - out.bl ? out.bl : 0;
        int rz = y < out.tr ? out.tr : y >= out.h - out.br ? out.br : 0;
        bool edge_row = bw > 0 && y >= bw && y < r.h - bw;      /* only the side strips */
        int lend = edge_row && bw > lz ? bw : lz, rbeg = edge_row && bw > rz ? r.w - bw : r.w - rz;
        if (lend > rbeg) lend = rbeg = r.w;                    /* the border fills the row */
        int run = -1, x = 0;
        while (x < r.w) {
            uint32_t a;
            if (x >= lend && x < rbeg) {
                if (run >= 0) { fill_a(c, mui_rect(r.x + run, r.y + y, x - run, 1), color, alpha); run = -1; }
                if (!edge_row) fill_a(c, mui_rect(r.x + lend, r.y + y, rbeg - lend, 1), color, alpha);
                x = rbeg;
                continue;
            }
            a = cov(&out, x, y);
            if (bw > 0) {
                uint32_t inner = cov(&in, x - bw, y - bw);
                a = a > inner ? a - inner : 0;
            }
            if (a == 255) {
                if (run < 0) run = x;
            } else {
                if (run >= 0) { fill_a(c, mui_rect(r.x + run, r.y + y, x - run, 1), color, alpha); run = -1; }
                if (a) fill_a(c, mui_rect(r.x + x, r.y + y, 1, 1), color, (a * alpha + 127u) / 255u);
            }
            x++;
        }
        if (run >= 0) fill_a(c, mui_rect(r.x + run, r.y + y, x - run, 1), color, alpha);
    }
}

void mui_draw_corners(mui_canvas_t *c, mui_rect_t r, mui_corners_t radii, mui_color_t color)
{
    draw_shape(c, r, radii, 0, color, color, 255);
}

void mui_draw_round(mui_canvas_t *c, mui_rect_t r, int16_t radius, mui_color_t color)
{
    mui_corners_t k = MUI_CORNERS((uint8_t)(radius < 0 ? 0 : radius > 255 ? 255 : radius));
    draw_shape(c, r, k, 0, color, color, 255);
}

#if MUI_CFG_BORDER
void mui_draw_border(mui_canvas_t *c, mui_rect_t r, mui_corners_t radii, uint8_t width, mui_color_t color)
{
    if (!width) return;
    draw_shape(c, r, radii, width, color, color, 255);
}
#endif

#if MUI_CFG_GRADIENT
void mui_draw_gradient(mui_canvas_t *c, mui_rect_t r, mui_corners_t radii, mui_color_t top, mui_color_t bottom)
{
    draw_shape(c, r, radii, 0, top, bottom, 255);
}
#endif

#if MUI_CFG_SHADOW
/* The alpha of a shadow at distance d outside its body, in 1/16 pixels. It
 * fades with the square of the distance, to 0 at `span`. `inv` is 2^24 / span. */
static uint32_t shade(int d, int span, uint32_t inv, uint32_t alpha)
{
    if (d <= 0) return alpha;
    if (d >= span) return 0;
    uint32_t f = ((uint32_t)(span - d) * inv) >> 16;   /* 0 to 256 */
    return (f * f * alpha) >> 16;
}

/* Blends a run of per-pixel alpha values, 8 bits each, in one call */
static void blend_run(mui_canvas_t *c, int x, int y, int n, const uint8_t *alphas, mui_color_t color)
{
    mui_rect_t r = mui_rect(x, y, n, 1);
    if (n <= 0 || !mui_rect_intersect(&r, c->clip)) return;
    int16_t sx = (int16_t)(r.x - x);
    r.x = (int16_t)(r.x - c->ox);
    r.y = (int16_t)(r.y - c->oy);
    mui_2d_blend_mask(&c->surf, r, alphas, (uint32_t)n, sx, 8, color);
}

/* Draws the shadow in one pass, a row at a time: one distance for each pixel
 * near a corner or an edge, and one fill for the middle of the row. `cover` is
 * an opaque box that is drawn on top later, whose inside needs no shadow. */
static void draw_shadow(mui_canvas_t *c, mui_rect_t r, uint8_t radius, uint8_t blur, int8_t dx, int8_t dy,
                        mui_color_t color, uint8_t alpha, const mui_rect_t *cover, int cover_rad)
{
    if (!alpha || r.w <= 0 || r.h <= 0) return;
    mui_rect_t body = mui_rect(r.x + dx, r.y + dy, r.w, r.h);
    mui_rect_t vis = mui_rect(body.x - blur, body.y - blur, body.w + 2 * blur, body.h + 2 * blur);
    if (!mui_rect_intersect(&vis, c->clip)) return;
    const int rad = clamp_radius(radius, body.w, body.h), r16 = rad * 16, span = (blur + 1) * 16;
    const uint32_t inv = (1u << 24) / (uint32_t)span;
    const int ix0 = (body.x + rad) * 16, ix1 = (body.x + body.w - rad) * 16;
    const int iy0 = (body.y + rad) * 16, iy1 = (body.y + body.h - rad) * 16;
    const int mx0 = body.x + rad, mx1 = body.x + body.w - rad, end = vis.x + vis.w;
    uint8_t run[32];
    for (int y = vis.y; y < vis.y + vis.h; y++) {
        const int py = y * 16 + 8, qy = py < iy0 ? iy0 - py : py > iy1 ? py - iy1 : 0;
        int cx0 = 0, cx1 = 0;                   /* the covered part of this row */
        if (cover && y >= cover->y && y < cover->y + cover->h) {
            int in = y >= cover->y + cover_rad && y < cover->y + cover->h - cover_rad ? 0 : cover_rad;
            cx0 = cover->x + in;
            cx1 = cover->x + cover->w - in;
        }
        int n = 0, at = 0;                      /* the pixels in `run`, from x = at */
        for (int x = vis.x; x < end;) {
            if (x >= mx0 && x < mx1) {          /* the middle: one alpha for the run */
                blend_run(c, at, y, n, run, color);
                n = 0;
                int stop = mx1 < end ? mx1 : end;
                uint32_t a = shade(qy - r16, span, inv, alpha);
                if (a) {
                    if (cx1 > cx0 && cx0 < stop && cx1 > x) {
                        if (cx0 > x) fill_a(c, mui_rect(x, y, cx0 - x, 1), color, a);
                        if (cx1 < stop) fill_a(c, mui_rect(cx1, y, stop - cx1, 1), color, a);
                    } else {
                        fill_a(c, mui_rect(x, y, stop - x, 1), color, a);
                    }
                }
                x = stop;
                continue;
            }
            uint32_t a = 0;
            if (x < cx0 || x >= cx1) {
                const int px = x * 16 + 8, qx = px < ix0 ? ix0 - px : px > ix1 ? px - ix1 : 0;
                int d = !qy ? qx : !qx ? qy : (int)isqrt32((uint32_t)(qx * qx + qy * qy));
                a = shade(d - r16, span, inv, alpha);
            }
            if (!n) at = x;
            run[n++] = (uint8_t)a;
            if (n == (int)sizeof run) { blend_run(c, at, y, n, run, color); n = 0; }
            x++;
        }
        blend_run(c, at, y, n, run, color);
    }
}

void mui_draw_shadow(mui_canvas_t *c, mui_rect_t r, uint8_t radius, uint8_t blur, int8_t dx, int8_t dy,
                     mui_color_t color, uint8_t alpha)
{
    draw_shadow(c, r, radius, blur, dx, dy, color, alpha, NULL, 0);
}
#endif

void mui_draw_box(mui_canvas_t *c, mui_rect_t r, const mui_style_t *s, mui_color_t fill)
{
    uint8_t rad = s->radius, m = s->corners ? s->corners : 15;
    mui_corners_t k = { (uint8_t)(m & MUI_CORNER_TL ? rad : 0), (uint8_t)(m & MUI_CORNER_TR ? rad : 0),
                        (uint8_t)(m & MUI_CORNER_BR ? rad : 0), (uint8_t)(m & MUI_CORNER_BL ? rad : 0) };
#if MUI_CFG_SHADOW
    if (s->shadow) {
        /* the box is drawn over the shadow, so an opaque box hides its inside */
        bool opaque = true;
#if MUI_CFG_OPACITY
        uint8_t now = mui_set_draw_alpha(255);
        mui_set_draw_alpha(now);
        opaque = now == 255;
#endif
        int kr = k.tl > k.tr ? k.tl : k.tr;
        if (k.br > kr) kr = k.br;
        if (k.bl > kr) kr = k.bl;
        draw_shadow(c, r, rad, s->shadow, s->shadow_dx, s->shadow_dy, s->shadow_color, s->shadow_alpha,
                    opaque ? &r : NULL, clamp_radius(kr, r.w, r.h));
    }
#endif
#if MUI_CFG_GRADIENT
    if (s->gradient) draw_shape(c, r, k, 0, fill, s->gradient_to, 255);
    else
#endif
        draw_shape(c, r, k, 0, fill, fill, 255);
#if MUI_CFG_BORDER
    if (s->border) draw_shape(c, r, k, s->border, s->border_color, s->border_color, 255);
#endif
}

void mui_draw_line(mui_canvas_t *c, int16_t x0, int16_t y0, int16_t x1, int16_t y1, mui_color_t color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, x = x0, y = y0;
    for (;;) {
        fill_a(c, mui_rect(x, y, 1, 1), color, 255);
        if (x == x1 && y == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

void mui_draw_arrow(mui_canvas_t *c, mui_rect_t r, int dir, mui_color_t color)
{
    int n = (r.w < r.h ? r.w : r.h) / 3;
    int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    for (int i = 0; i < n; i++) {
        int step = (dir == 0 || dir == 3) ? i - n / 2 : n / 2 - i;
        if (dir == 0 || dir == 2) fill_a(c, mui_rect(cx - i, cy + step, 2 * i + 1, 1), color, 255);
        else fill_a(c, mui_rect(cx + step, cy - i, 1, 2 * i + 1), color, 255);
    }
}
