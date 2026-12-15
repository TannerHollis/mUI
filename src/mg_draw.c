/* Shapes drawn into a canvas, built on the 2D operations */
#include "mg_internal.h"

static void fill_alpha(mg_canvas_t *c, mg_rect_t r, mg_color_t color)
{
    if (!mg_rect_intersect(&r, c->clip)) return;
    r.x = (int16_t)(r.x - c->ox);
    r.y = (int16_t)(r.y - c->oy);
    mg_2d_fill(&c->surf, r, color, 255);
}

void mg_draw_fill(mg_canvas_t *c, mg_rect_t r, mg_color_t color) { fill_alpha(c, r, color); }

void mg_draw_frame(mg_canvas_t *c, mg_rect_t r, mg_color_t color)
{
    if (r.w <= 0 || r.h <= 0) return;
    fill_alpha(c, mg_rect(r.x, r.y, r.w, 1), color);
    fill_alpha(c, mg_rect(r.x, r.y + r.h - 1, r.w, 1), color);
    fill_alpha(c, mg_rect(r.x, r.y, 1, r.h), color);
    fill_alpha(c, mg_rect(r.x + r.w - 1, r.y, 1, r.h), color);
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

/* Filled rounded rectangle; radius = min(w,h)/2 gives a circle or pill */
void mg_draw_round(mg_canvas_t *c, mg_rect_t r, int16_t radius, mg_color_t color)
{
    int rad = mg_clamp16(radius, 0, (r.w < r.h ? r.w : r.h) / 2);
    if (r.w <= 0 || r.h <= 0) return;
    for (int i = 0; i < rad; i++) {
        /* distance from the corner centre to this row, in half pixels */
        int dy = 2 * (rad - i) - 1;
        int dx = (int)isqrt32((uint32_t)(4 * rad * rad - dy * dy));
        int inset = rad - (dx + 1) / 2;
        fill_alpha(c, mg_rect(r.x + inset, r.y + i, r.w - 2 * inset, 1), color);
        fill_alpha(c, mg_rect(r.x + inset, r.y + r.h - 1 - i, r.w - 2 * inset, 1), color);
    }
    fill_alpha(c, mg_rect(r.x, r.y + rad, r.w, r.h - 2 * rad), color);
}

void mg_draw_line(mg_canvas_t *c, int16_t x0, int16_t y0, int16_t x1, int16_t y1, mg_color_t color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, x = x0, y = y0;
    for (;;) {
        fill_alpha(c, mg_rect(x, y, 1, 1), color);
        if (x == x1 && y == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

void mg_draw_arrow(mg_canvas_t *c, mg_rect_t r, int dir, mg_color_t color)
{
    int n = (r.w < r.h ? r.w : r.h) / 3;
    int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    for (int i = 0; i < n; i++) {
        int step = (dir == 0 || dir == 3) ? i - n / 2 : n / 2 - i;
        if (dir == 0 || dir == 2) fill_alpha(c, mg_rect(cx - i, cy + step, 2 * i + 1, 1), color);
        else fill_alpha(c, mg_rect(cx + step, cy - i, 1, 2 * i + 1), color);
    }
}
