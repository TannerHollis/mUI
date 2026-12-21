/* SPDX-License-Identifier: Apache-2.0 */
/* Pixel formats, 2D primitives and accelerator hooks */
#include "mui_internal.h"

static mui_gfx_ops_t g_ops;
static bool g_busy;     /* a hook may still be writing */

#if MUI_CFG_OPACITY
static uint8_t g_alpha = 255;
uint8_t mui_set_draw_alpha(uint8_t alpha)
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

void mui_set_gfx_ops(const mui_gfx_ops_t *ops)
{
    mui_2d_sync();
    if (ops) g_ops = *ops;
    else memset(&g_ops, 0, sizeof g_ops);
}

void mui_2d_sync(void)
{
    if (g_busy && g_ops.wait) g_ops.wait(g_ops.ctx);
    g_busy = false;
}

/* ------------------------------------------------------------ pixel access */

#if MUI_CFG_FORMAT == MUI_FMT_MONO1 || MUI_CFG_FORMAT == MUI_FMT_GRAY4 || MUI_CFG_FORMAT == MUI_FMT_GRAY8
static uint8_t luma(mui_color_t c)
{
    return (uint8_t)((((c >> 16) & 255u) * 77u + ((c >> 8) & 255u) * 150u + (c & 255u) * 29u) >> 8);
}
#endif

static inline void px_write(uint8_t *row, int x, mui_color_t c)
{
#if MUI_CFG_FORMAT == MUI_FMT_MONO1
    uint8_t mask = (uint8_t)(0x80u >> (x & 7));
    if (luma(c) >= 128) row[x >> 3] |= mask;
    else row[x >> 3] &= (uint8_t)~mask;
#elif MUI_CFG_FORMAT == MUI_FMT_GRAY4
    uint8_t v = (uint8_t)(luma(c) >> 4);
    if (x & 1) row[x >> 1] = (uint8_t)((row[x >> 1] & 0xF0u) | v);
    else row[x >> 1] = (uint8_t)((row[x >> 1] & 0x0Fu) | (v << 4));
#elif MUI_CFG_FORMAT == MUI_FMT_GRAY8
    row[x] = luma(c);
#elif MUI_CFG_FORMAT == MUI_FMT_RGB565
    uint16_t v = (uint16_t)(((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu));
    row[x * 2 + MUI_CFG_RGB565_SWAP] = (uint8_t)v;
    row[x * 2 + 1 - MUI_CFG_RGB565_SWAP] = (uint8_t)(v >> 8);
#elif MUI_CFG_FORMAT == MUI_FMT_RGB888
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

static inline mui_color_t px_read(const uint8_t *row, int x)
{
#if MUI_CFG_FORMAT == MUI_FMT_MONO1
    return (row[x >> 3] & (0x80u >> (x & 7))) ? 0xFFFFFFu : 0u;
#elif MUI_CFG_FORMAT == MUI_FMT_GRAY4
    uint32_t v = (x & 1) ? (row[x >> 1] & 0x0Fu) : (uint32_t)(row[x >> 1] >> 4);
    return v * 0x111111u;
#elif MUI_CFG_FORMAT == MUI_FMT_GRAY8
    return row[x] * 0x010101u;
#elif MUI_CFG_FORMAT == MUI_FMT_RGB565
    uint32_t v = (uint32_t)row[x * 2 + MUI_CFG_RGB565_SWAP] | ((uint32_t)row[x * 2 + 1 - MUI_CFG_RGB565_SWAP] << 8);
    uint32_t r = v >> 11, g = (v >> 5) & 63u, b = v & 31u;
    return MUI_RGB((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
#elif MUI_CFG_FORMAT == MUI_FMT_RGB888
    return MUI_RGB(row[x * 3], row[x * 3 + 1], row[x * 3 + 2]);
#else
    return MUI_RGB(row[x * 4 + 2], row[x * 4 + 1], row[x * 4]);
#endif
}

static inline uint32_t mix8(uint32_t s, uint32_t d, uint32_t a)
{
    uint32_t t = s * a + d * (255u - a) + 128u;
    return (t + (t >> 8)) >> 8;
}

static inline void px_blend(uint8_t *row, int x, mui_color_t c, uint32_t a)
{
    if (a == 0) return;
#if MUI_CFG_FORMAT == MUI_FMT_RGB565
    /* Mixes in 5-6-5 form, red and blue in one multiply: a pixel needs no
     * conversion to 8-bit channels and back. */
    if (a < 255) {
        uint8_t *p = row + x * 2;
        uint32_t b = (uint32_t)p[MUI_CFG_RGB565_SWAP] | ((uint32_t)p[1 - MUI_CFG_RGB565_SWAP] << 8);
        uint32_t f = ((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu);
        uint32_t a5 = (a + 4u) >> 3;
        f = (f | f << 16) & 0x07E0F81Fu;
        b = (b | b << 16) & 0x07E0F81Fu;
        b = ((f * a5 + b * (32u - a5)) >> 5) & 0x07E0F81Fu;
        b |= b >> 16;
        p[MUI_CFG_RGB565_SWAP] = (uint8_t)b;
        p[1 - MUI_CFG_RGB565_SWAP] = (uint8_t)(b >> 8);
        return;
    }
#endif
    if (a < 255) {
        mui_color_t d = px_read(row, x);
        c = MUI_RGB(mix8((c >> 16) & 255u, (d >> 16) & 255u, a),
                    mix8((c >> 8) & 255u, (d >> 8) & 255u, a),
                    mix8(c & 255u, d & 255u, a));
    }
    px_write(row, x, c);
}

/* ------------------------------------------------------------- operations */

/* Returns true if the rectangle is big enough for the accelerator. Small
 * operations cost more to start in hardware than to run on the CPU. */
static bool hook_worth(const mui_rect_t *r)
{
    return (uint32_t)r->w * (uint32_t)r->h >= g_ops.min_pixels;
}

/* Clip r to the surface; sx/sy receive how far the origin moved */
static bool clip_to(const mui_surface_t *dst, mui_rect_t *r, int *sx, int *sy)
{
    int16_t x = r->x, y = r->y;
    if (!dst || !dst->pixels || !mui_rect_intersect(r, mui_rect(0, 0, dst->w, dst->h))) return false;
    if (sx) *sx = r->x - x;
    if (sy) *sy = r->y - y;
    return true;
}

#if MUI_BPP == 8 || MUI_BPP == 16 || MUI_BPP == 32
#define FAST_ROW 1
#if defined(__GNUC__) || defined(__clang__)
typedef uint32_t __attribute__((may_alias)) word_t;
typedef uint16_t __attribute__((may_alias)) half_t;
#else
typedef uint32_t word_t;
typedef uint16_t half_t;
#endif

/* Fills one row with whole words. That beats a copy of the row above, which a
 * line at a time doesn't have, and which small C libraries do byte by byte. */
static void fill_row(uint8_t *row, int x, int w, mui_color_t color)
{
    const int step = MUI_BPP / 8;
    uint8_t one[4];
    uint32_t v;
    while (w > 0 && ((uintptr_t)(row + x * step) & 3u)) { px_write(row, x++, color); w--; }
    for (int i = 0; i < 4 / step; i++) px_write(one, i, color);
    memcpy(&v, one, sizeof v);
    word_t *p = (word_t *)(void *)(row + x * step);
    int words = w * step / 4;
    x += words * 4 / step;
    w -= words * 4 / step;
    for (; words >= 8; words -= 8, p += 8) {
        p[0] = v; p[1] = v; p[2] = v; p[3] = v;
        p[4] = v; p[5] = v; p[6] = v; p[7] = v;
    }
    while (words-- > 0) *p++ = v;
    while (w-- > 0) px_write(row, x++, color);
}
#endif

void mui_2d_fill(const mui_surface_t *dst, mui_rect_t r, mui_color_t color, uint8_t alpha)
{
    alpha = (uint8_t)SCALE(alpha);
    if (!alpha || !clip_to(dst, &r, 0, 0)) return;
    if (g_ops.fill && hook_worth(&r) && g_ops.fill(g_ops.ctx, dst, &r, color, alpha)) { g_busy = true; return; }
    mui_2d_sync();
    uint8_t *row = dst->pixels + (uint32_t)r.y * dst->stride;
    for (int y = 0; y < r.h; y++, row += dst->stride) {
        if (alpha == 255) {
#ifdef FAST_ROW
            if ((uintptr_t)row % (MUI_BPP / 8) == 0) { fill_row(row, r.x, r.w, color); continue; }
#endif
            /* draw one pixel pattern, then copy rows for byte-wide formats */
#if MUI_BPP >= 8
            if (y > 0) {
                uint32_t off = (uint32_t)r.x * (MUI_BPP / 8);
                memcpy(row + off, row - dst->stride + off, (uint32_t)r.w * (MUI_BPP / 8));
                continue;
            }
#endif
            for (int x = r.x; x < r.x + r.w; x++) px_write(row, x, color);
        } else {
            for (int x = r.x; x < r.x + r.w; x++) px_blend(row, x, color, alpha);
        }
    }
}

#if MUI_BPP >= 8
/* Copies one row. Small C libraries move byte by byte, so rows that don't
 * overlap and share an alignment go a word or a half-word at a time. */
static void copy_row(uint8_t *d, const uint8_t *s, uint32_t n)
{
    uintptr_t gap = (uintptr_t)d > (uintptr_t)s ? (uintptr_t)d - (uintptr_t)s : (uintptr_t)s - (uintptr_t)d;
#ifdef FAST_ROW
    if (gap >= n && n >= 16 && !(((uintptr_t)d ^ (uintptr_t)s) & 3u)) {
        while ((uintptr_t)d & 3u) { *d++ = *s++; n--; }
        word_t *dw = (word_t *)(void *)d;
        const word_t *sw = (const word_t *)(const void *)s;
        for (; n >= 16; n -= 16, dw += 4, sw += 4) { dw[0] = sw[0]; dw[1] = sw[1]; dw[2] = sw[2]; dw[3] = sw[3]; }
        for (; n >= 4; n -= 4) *dw++ = *sw++;
        d = (uint8_t *)dw;
        s = (const uint8_t *)sw;
        while (n--) *d++ = *s++;
        return;
    }
#if MUI_BPP == 16
    if (gap >= n && !(((uintptr_t)d | (uintptr_t)s) & 1u)) {
        half_t *dh = (half_t *)(void *)d;
        const half_t *sh = (const half_t *)(const void *)s;
        for (n /= 2; n; n--) *dh++ = *sh++;
        return;
    }
#endif
#endif
    (void)gap;
    memmove(d, s, n);
}
#endif

void mui_2d_copy(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t src_stride, int16_t src_x)
{
    int sx, sy;
    if (!src || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * src_stride;
    src_x = (int16_t)(src_x + sx);
    if (g_ops.copy && !TRANSLUCENT && hook_worth(&r) && g_ops.copy(g_ops.ctx, dst, &r, src, src_stride, src_x)) { g_busy = true; return; }
    mui_2d_sync();
#if MUI_CFG_OPACITY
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
#if MUI_BPP >= 8
        copy_row(t + (uint32_t)r.x * (MUI_BPP / 8), s + (uint32_t)src_x * (MUI_BPP / 8),
                 (uint32_t)r.w * (MUI_BPP / 8));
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

void mui_2d_blend_mask(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t src_stride,
                       int16_t src_x, uint8_t mask_bpp, mui_color_t color)
{
    int sx, sy;
    if (!src || !mask_bpp || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * src_stride;
    src_x = (int16_t)(src_x + sx);
    if (g_ops.blend_mask && !TRANSLUCENT && hook_worth(&r) && g_ops.blend_mask(g_ops.ctx, dst, &r, src, src_stride, src_x, mask_bpp, color)) {
        g_busy = true;
        return;
    }
    mui_2d_sync();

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

void mui_2d_blit_indexed(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t stride,
                         int16_t src_x, uint8_t index_bpp, const uint8_t *pal, int transparent)
{
    int sx, sy;
    if (!src || !pal || !index_bpp || index_bpp > 8 || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * stride;
    src_x = (int16_t)(src_x + sx);
    mui_2d_sync();

    uint32_t max = (1u << index_bpp) - 1u;
    for (int y = 0; y < r.h; y++) {
        const uint8_t *s = src + (uint32_t)y * stride;
        uint8_t *d = dst->pixels + (uint32_t)(r.y + y) * dst->stride;
        for (int x = 0; x < r.w; x++) {
            uint32_t bit = (uint32_t)(src_x + x) * index_bpp;
            uint32_t index = (s[bit >> 3] >> (8u - index_bpp - (bit & 7u))) & max;
            if ((int)index != transparent) px_blend(d, r.x + x, mui_rd32(pal + index * 4u) & 0xFFFFFFu, SCALE(255));
        }
    }
}

void mui_2d_blend_native_a(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t stride,
                           int16_t src_x, uint32_t px_stride)
{
    int sx, sy;
    if (!src || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * stride;
    src_x = (int16_t)(src_x + sx);
    mui_2d_sync();

    for (int y = 0; y < r.h; y++) {
        const uint8_t *s = src + (uint32_t)y * stride, *alpha = s + px_stride;
        uint8_t *d = dst->pixels + (uint32_t)(r.y + y) * dst->stride;
        for (int x = 0; x < r.w; x++)
            px_blend(d, r.x + x, px_read(s, src_x + x), SCALE(alpha[src_x + x]));
    }
}

void mui_2d_blend_argb(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t src_stride, int16_t src_x)
{
    int sx, sy;
    if (!src || !clip_to(dst, &r, &sx, &sy)) return;
    src += (uint32_t)sy * src_stride;
    src_x = (int16_t)(src_x + sx);
    if (g_ops.blend_argb && !TRANSLUCENT && hook_worth(&r) && g_ops.blend_argb(g_ops.ctx, dst, &r, src, src_stride, src_x)) {
        g_busy = true;
        return;
    }
    mui_2d_sync();

    for (int y = 0; y < r.h; y++) {
        const uint8_t *s = src + (uint32_t)y * src_stride + (uint32_t)src_x * 4u;
        uint8_t *d = dst->pixels + (uint32_t)(r.y + y) * dst->stride;
        for (int x = 0; x < r.w; x++, s += 4)
            px_blend(d, r.x + x, MUI_RGB(s[2], s[1], s[0]), SCALE(s[3]));
    }
}
