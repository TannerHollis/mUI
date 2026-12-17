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
void mui_draw_shadow(mui_canvas_t *c, mui_rect_t r, uint8_t radius, uint8_t blur, int8_t dx, int8_t dy,
                     mui_color_t color, uint8_t alpha)
{
    mui_rect_t body = mui_rect(r.x + dx, r.y + dy, r.w, r.h);
    mui_corners_t k = MUI_CORNERS(radius);
    draw_shape(c, body, k, 0, color, color, alpha);
    /* one-pixel rings that fade out with distance from the body */
    for (int i = 1; i <= blur; i++) {
        uint32_t fade = (uint32_t)(blur + 1 - i);
        uint32_t a = (uint32_t)alpha * fade * fade / ((uint32_t)(blur + 1) * (uint32_t)(blur + 1));
        mui_corners_t rk = MUI_CORNERS((uint8_t)(radius + i > 255 ? 255 : radius + i));
        draw_shape(c, mui_rect(body.x - i, body.y - i, body.w + 2 * i, body.h + 2 * i), rk, 1,
                   color, color, a);
    }
}
#endif

void mui_draw_box(mui_canvas_t *c, mui_rect_t r, const mui_style_t *s, mui_color_t fill)
{
    uint8_t rad = s->radius, m = s->corners ? s->corners : 15;
    mui_corners_t k = { (uint8_t)(m & MUI_CORNER_TL ? rad : 0), (uint8_t)(m & MUI_CORNER_TR ? rad : 0),
                        (uint8_t)(m & MUI_CORNER_BR ? rad : 0), (uint8_t)(m & MUI_CORNER_BL ? rad : 0) };
#if MUI_CFG_SHADOW
    if (s->shadow)
        mui_draw_shadow(c, r, rad, s->shadow, s->shadow_dx, s->shadow_dy, s->shadow_color, s->shadow_alpha);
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
