/* Pixel formats, 2D primitives and accelerator hooks */
#include "mg_internal.h"

static mg_gfx_ops_t g_ops;
static bool g_busy;     /* a hook may still be writing */

#if MG_CFG_OPACITY
static uint8_t g_alpha = 255;
uint8_t mg_set_draw_alpha(uint8_t alpha)
{
    uint8_t old = g_alpha;
    g_alpha = alpha;
    return old;
}
#define SCALE(a) (g_alpha == 255 ? (uint32_t)(a) : ((uint32_t)(a) * g_alpha + 127u) / 255u)
#define TRANSLUCENT (g_alpha < 255)
#else
#define SCALE(a) ((uint32_t)(a))
#define TRANSLUCENT 0
#endif

void mg_set_gfx_ops(const mg_gfx_ops_t *ops)
{
    mg_2d_sync();
    if (ops) g_ops = *ops;
    else memset(&g_ops, 0, sizeof g_ops);
}

void mg_2d_sync(void)
{
    if (g_busy && g_ops.wait) g_ops.wait(g_ops.ctx);
    g_busy = false;
}

/* ------------------------------------------------------------ pixel access */

#if MG_CFG_FORMAT == MG_FMT_MONO1 || MG_CFG_FORMAT == MG_FMT_GRAY4 || MG_CFG_FORMAT == MG_FMT_GRAY8
static uint8_t luma(mg_color_t c)
{
    return (uint8_t)((((c >> 16) & 255u) * 77u + ((c >> 8) & 255u) * 150u + (c & 255u) * 29u) >> 8);
}
#endif

static inline void px_write(uint8_t *row, int x, mg_color_t c)
{
#if MG_CFG_FORMAT == MG_FMT_MONO1
    uint8_t mask = (uint8_t)(0x80u >> (x & 7));
    if (luma(c) >= 128) row[x >> 3] |= mask;
    else row[x >> 3] &= (uint8_t)~mask;
#elif MG_CFG_FORMAT == MG_FMT_GRAY4
    uint8_t v = (uint8_t)(luma(c) >> 4);
    if (x & 1) row[x >> 1] = (uint8_t)((row[x >> 1] & 0xF0u) | v);
    else row[x >> 1] = (uint8_t)((row[x >> 1] & 0x0Fu) | (v << 4));
#elif MG_CFG_FORMAT == MG_FMT_GRAY8
    row[x] = luma(c);
#elif MG_CFG_FORMAT == MG_FMT_RGB565
    uint16_t v = (uint16_t)(((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu));
    row[x * 2 + MG_CFG_RGB565_SWAP] = (uint8_t)v;
    row[x * 2 + 1 - MG_CFG_RGB565_SWAP] = (uint8_t)(v >> 8);
#elif MG_CFG_FORMAT == MG_FMT_RGB888
    row[x * 3] = (uint8_t)(c >> 16);
    row[x * 3 + 1] = (uint8_t)(c >> 8);
    row[x * 3 + 2] = (uint8_t)c;
#else
    row[x * 4] = (uint8_t)c;
    row[x * 4 + 1] = (uint8_t)(c >> 8);
    row[x * 4 + 2] = (uint8_t)(c >> 16);
    row[x * 4 + 3] = 0xFF;
#endif
}

static inline mg_color_t px_read(const uint8_t *row, int x)
{
#if MG_CFG_FORMAT == MG_FMT_MONO1
    return (row[x >> 3] & (0x80u >> (x & 7))) ? 0xFFFFFFu : 0u;
#elif MG_CFG_FORMAT == MG_FMT_GRAY4
    uint32_t v = (x & 1) ? (row[x >> 1] & 0x0Fu) : (uint32_t)(row[x >> 1] >> 4);
    return v * 0x111111u;
#elif MG_CFG_FORMAT == MG_FMT_GRAY8
    return row[x] * 0x010101u;
#elif MG_CFG_FORMAT == MG_FMT_RGB565
    uint32_t v = (uint32_t)row[x * 2 + MG_CFG_RGB565_SWAP] | ((uint32_t)row[x * 2 + 1 - MG_CFG_RGB565_SWAP] << 8);
    uint32_t r = v >> 11, g = (v >> 5) & 63u, b = v & 31u;
    return MG_RGB((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
#elif MG_CFG_FORMAT == MG_FMT_RGB888
    return MG_RGB(row[x * 3], row[x * 3 + 1], row[x * 3 + 2]);
#else
    return MG_RGB(row[x * 4 + 2], row[x * 4 + 1], row[x * 4]);
#endif
}

static inline uint32_t mix8(uint32_t s, uint32_t d, uint32_t a)
{
    uint32_t t = s * a + d * (255u - a) + 128u;
    return (t + (t >> 8)) >> 8;
}

static inline void px_blend(uint8_t *row, int x, mg_color_t c, uint32_t a)
{
    if (a == 0) return;
    if (a < 255) {
        mg_color_t d = px_read(row, x);
        c = MG_RGB(mix8((c >> 16) & 255u, (d >> 16) & 255u, a),
                   mix8((c >> 8) & 255u, (d >> 8) & 255u, a),
                   mix8(c & 255u, d & 255u, a));
    }
    px_write(row, x, c);
}

/* ------------------------------------------------------------- operations */

/* Returns true if the rectangle is big enough for the accelerator. Small
 * operations cost more to start in hardware than to run on the CPU. */
static bool hook_worth(const mg_rect_t *r)
{
    return (uint32_t)r->w * (uint32_t)r->h >= g_ops.min_pixels;
}

/* Clip r to the surface; sx/sy receive how far the origin moved */
static bool clip_to(const mg_surface_t *dst, mg_rect_t *r, int *sx, int *sy)
{
    int16_t x = r->x, y = r->y;
    if (!dst || !dst->pixels || !mg_rect_intersect(r, mg_rect(0, 0, dst->w, dst->h))) return false;
    if (sx) *sx = r->x - x;
    if (sy) *sy = r->y - y;
    return true;
}

void mg_2d_fill(const mg_surface_t *dst, mg_rect_t r, mg_color_t color, uint8_t alpha)
{
    alpha = (uint8_t)SCALE(alpha);
    if (!alpha || !clip_to(dst, &r, 0, 0)) return;
    if (g_ops.fill && hook_worth(&r) && g_ops.fill(g_ops.ctx, dst, &r, color, alpha)) { g_busy = true; return; }
    mg_2d_sync();
    uint8_t *row = dst->pixels + (uint32_t)r.y * dst->stride;
    for (int y = 0; y < r.h; y++, row += dst->stride) {
        if (alpha == 255) {
            /* draw one pixel pattern, then copy rows for byte-wide formats */
#if MG_BPP >= 8
            if (y > 0) {
                uint32_t off = (uint32_t)r.x * (MG_BPP / 8);
                memcpy(row + off, row - dst->stride + off, (uint32_t)r.w * (MG_BPP / 8));
                continue;
            }
#endif
            for (int x = r.x; x < r.x + r.w; x++) px_write(row, x, color);
        } else {
            for (int x = r.x; x < r.x + r.w; x++) px_blend(row, x, color, alpha);
        }
    }
}

void mg_2d_copy(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t src_stride, int16_t src_x)
{
    int sx, sy;
    if (!src || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * src_stride;
    src_x = (int16_t)(src_x + sx);
    if (g_ops.copy && !TRANSLUCENT && hook_worth(&r) && g_ops.copy(g_ops.ctx, dst, &r, src, src_stride, src_x)) { g_busy = true; return; }
    mg_2d_sync();
#if MG_CFG_OPACITY
    if (TRANSLUCENT) {
        for (int y = 0; y < r.h; y++) {
            const uint8_t *s = src + (uint32_t)y * src_stride;
            uint8_t *t = dst->pixels + (uint32_t)(r.y + y) * dst->stride;
            for (int x = 0; x < r.w; x++) px_blend(t, r.x + x, px_read(s, src_x + x), SCALE(255));
        }
        return;
    }
#endif

    uint8_t *d = dst->pixels + (uint32_t)r.y * dst->stride;
    bool backwards = (uintptr_t)d > (uintptr_t)src;     /* overlap safety */
    for (int i = 0; i < r.h; i++) {
        int y = backwards ? r.h - 1 - i : i;
        const uint8_t *s = src + (uint32_t)y * src_stride;
        uint8_t *t = d + (uint32_t)y * dst->stride;
#if MG_BPP >= 8
        memmove(t + (uint32_t)r.x * (MG_BPP / 8), s + (uint32_t)src_x * (MG_BPP / 8),
                (uint32_t)r.w * (MG_BPP / 8));
#else
        /* Rows only overlap when source and destination are the same row of
         * one buffer. Copy right to left when the pixels move right. */
        bool rtl = (const uint8_t *)t == s && r.x > src_x;
        for (int j = 0; j < r.w; j++) {
            int x = rtl ? r.w - 1 - j : j;
            px_write(t, r.x + x, px_read(s, src_x + x));
        }
#endif
    }
}

void mg_2d_blend_mask(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t src_stride,
                      int16_t src_x, uint8_t mask_bpp, mg_color_t color)
{
    int sx, sy;
    if (!src || !mask_bpp || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * src_stride;
    src_x = (int16_t)(src_x + sx);
    if (g_ops.blend_mask && !TRANSLUCENT && hook_worth(&r) && g_ops.blend_mask(g_ops.ctx, dst, &r, src, src_stride, src_x, mask_bpp, color)) {
        g_busy = true;
        return;
    }
    mg_2d_sync();

    uint32_t max = (1u << mask_bpp) - 1u;
    uint32_t scale = 255u / max;
    for (int y = 0; y < r.h; y++) {
        const uint8_t *s = src + (uint32_t)y * src_stride;
        uint8_t *d = dst->pixels + (uint32_t)(r.y + y) * dst->stride;
        for (int x = 0; x < r.w; x++) {
            uint32_t bit = (uint32_t)(src_x + x) * mask_bpp;
            uint32_t v = (s[bit >> 3] >> (8u - mask_bpp - (bit & 7u))) & max;
            px_blend(d, r.x + x, color, SCALE(v * scale));
        }
    }
}

void mg_2d_blit_indexed(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t stride,
                        int16_t src_x, uint8_t index_bpp, const uint8_t *pal, int transparent)
{
    int sx, sy;
    if (!src || !pal || !index_bpp || index_bpp > 8 || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * stride;
    src_x = (int16_t)(src_x + sx);
    mg_2d_sync();

    uint32_t max = (1u << index_bpp) - 1u;
    for (int y = 0; y < r.h; y++) {
        const uint8_t *s = src + (uint32_t)y * stride;
        uint8_t *d = dst->pixels + (uint32_t)(r.y + y) * dst->stride;
        for (int x = 0; x < r.w; x++) {
            uint32_t bit = (uint32_t)(src_x + x) * index_bpp;
            uint32_t index = (s[bit >> 3] >> (8u - index_bpp - (bit & 7u))) & max;
            if ((int)index != transparent) px_blend(d, r.x + x, mg_rd32(pal + index * 4u) & 0xFFFFFFu, SCALE(255));
        }
    }
}

void mg_2d_blend_native_a(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t stride,
                          int16_t src_x, uint32_t px_stride)
{
    int sx, sy;
    if (!src || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * stride;
    src_x = (int16_t)(src_x + sx);
    mg_2d_sync();

    for (int y = 0; y < r.h; y++) {
        const uint8_t *s = src + (uint32_t)y * stride, *alpha = s + px_stride;
        uint8_t *d = dst->pixels + (uint32_t)(r.y + y) * dst->stride;
        for (int x = 0; x < r.w; x++)
            px_blend(d, r.x + x, px_read(s, src_x + x), SCALE(alpha[src_x + x]));
    }
}

void mg_2d_blend_argb(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t src_stride, int16_t src_x)
{
    int sx, sy;
    if (!src || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * src_stride;
    src_x = (int16_t)(src_x + sx);
    if (g_ops.blend_argb && !TRANSLUCENT && hook_worth(&r) && g_ops.blend_argb(g_ops.ctx, dst, &r, src, src_stride, src_x)) {
        g_busy = true;
        return;
    }
    mg_2d_sync();

    for (int y = 0; y < r.h; y++) {
        const uint8_t *s = src + (uint32_t)y * src_stride + (uint32_t)src_x * 4u;
        uint8_t *d = dst->pixels + (uint32_t)(r.y + y) * dst->stride;
        for (int x = 0; x < r.w; x++, s += 4)
            px_blend(d, r.x + x, MG_RGB(s[2], s[1], s[0]), SCALE(s[3]));
    }
}
