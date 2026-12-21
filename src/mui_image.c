/* SPDX-License-Identifier: Apache-2.0 */
/* Baked images and bitmap fonts. The formats are written by tools/mui_bake.c
 * and described in docs/ASSETS.md. */
#include "mui_internal.h"

#define ASSET_VERSION 1u
#define PREFIX 12u          /* 'M' kind version flags size32 crc32 */
#define IMG_HEADER 28u
#define FONT_FIXED 28u      /* the prefix and the fixed part of a font header */
#define FONT_RANGE 8u       /* first32 count16 base16 */
#define FONT_HDR_MAX (FONT_FIXED + FONT_RANGE * MUI_CFG_FONT_RANGES_MAX)
#define GLYPH_SIZE 12u      /* offset32 w h xoff yoff advance pad[3] */
#define KERN_SIZE 6u        /* left16 right16 adjust8 pad8 */

static bool prefix_ok(const uint8_t *h, char kind)
{
    return h[0] == 'M' && h[1] == (uint8_t)kind && h[2] == ASSET_VERSION;
}

/* ------------------------------------------------------------------ drawing */

/* How the rows of a source are put on the canvas */
typedef enum { K_NATIVE, K_MASK, K_ARGB, K_INDEXED, K_ALPHA } kind_t;

typedef struct {
    kind_t kind;
    uint8_t bpp;                /* bits per source pixel, or mask or index depth */
    int tindex;                 /* transparent index, or -1 */
    mui_color_t color;          /* masks */
    const uint8_t *pal;         /* indexed */
    uint32_t px_stride;         /* alpha: bytes of pixels in each row */
} job_t;

static void apply(mui_canvas_t *c, const job_t *j, mui_rect_t r, const uint8_t *data, uint32_t pitch, int16_t src_x)
{
    switch (j->kind) {
    case K_NATIVE: mui_2d_copy(&c->surf, r, data, pitch, src_x); break;
    case K_MASK: mui_2d_blend_mask(&c->surf, r, data, pitch, src_x, j->bpp, j->color); break;
#if MUI_CFG_IMG_ARGB
    case K_ARGB: mui_2d_blend_argb(&c->surf, r, data, pitch, src_x); break;
#endif
#if MUI_CFG_IMG_PALETTE
    case K_INDEXED: mui_2d_blit_indexed(&c->surf, r, data, pitch, src_x, j->bpp, j->pal, j->tindex); break;
#endif
#if MUI_CFG_IMG_ALPHA
    case K_ALPHA: mui_2d_blend_native_a(&c->surf, r, data, pitch, src_x, j->px_stride); break;
#endif
    default: break;
    }
}

/* Draws a w*h source whose rows are `stride` bytes apart at screen position
 * x,y. Only the visible part is read, one stream chunk at a time. */
static void blit(mui_canvas_t *c, int x, int y, int w, int h, const mui_asset_t *a, uint32_t offset,
                 uint32_t stride, const job_t *j)
{
    mui_rect_t vis = mui_rect(x, y, w, h);
    if (!mui_rect_intersect(&vis, c->clip)) return;

    int bpp = j->bpp;
    bool whole_rows = j->kind == K_ALPHA;       /* pixels and alpha can't be sliced */
    int piece = vis.w;
    if (!a->mem) {
        if (whole_rows) {
            if (stride > mui_stream_capacity()) return;
        } else {
            int fit = (int)((mui_stream_capacity() * 8u - 7u) / (uint32_t)bpp);
            if (piece > fit) piece = fit;
        }
    }
    if (piece <= 0) return;

    for (int px = vis.x; px < vis.x + vis.w; px += piece) {
        int pw = vis.x + vis.w - px < piece ? vis.x + vis.w - px : piece;
        uint32_t byte0 = 0, len = stride;
        int16_t src_x = (int16_t)(px - x);
        if (!whole_rows) {
            uint32_t first_bit = (uint32_t)(px - x) * (uint32_t)bpp;
            byte0 = first_bit / 8u;
            len = (first_bit + (uint32_t)pw * (uint32_t)bpp + 7u) / 8u - byte0;
            src_x = (int16_t)((first_bit % 8u) / (uint32_t)bpp);
        }

        mui_stream_t s;
        mui_stream_begin(&s, a, offset + (uint32_t)(vis.y - y) * stride + byte0, stride, len, vis.h);
        int dy = vis.y, rows;
        uint32_t pitch;
        const uint8_t *data;
        while ((data = mui_stream_next(&s, &rows, &pitch)) != NULL) {
            apply(c, j, mui_rect(px - c->ox, dy - c->oy, pw, rows), data, pitch, src_x);
            dy += rows;
        }
    }
}

#if MUI_IMG_WORK
/* Images draw with the driver's work buffer if it gave one, and free in the
 * opposite order. Without one they use the allocator, except while video lines
 * are drawn, when the application's allocator may be busy. */
static uint8_t *g_work;
static uint32_t g_work_size, g_work_used;

void mui_image_work(void *buf, uint32_t size)
{
    uint8_t *start = (uint8_t *)(((uintptr_t)buf + 7u) & ~(uintptr_t)7u);
    uint32_t skip = (uint32_t)(start - (uint8_t *)buf);
    g_work = start;
    g_work_size = buf && size > skip ? (size - skip) & ~7u : 0;   /* whole 8-byte blocks */
    g_work_used = 0;
}

/* Every buffer that an image takes is written in full before it's read. */
static void *img_alloc(uint32_t n)
{
    uint8_t *p = NULL;
    if (!g_work_size) {
#if MUI_CFG_SCAN
        if (!mui_scan_drawing())
#endif
            return mui_malloc_as(MUI_MEM_IMAGE, n);
    } else if (n <= g_work_size - g_work_used) {
        p = g_work + g_work_used;
        g_work_used += (n + 7u) & ~7u;
    }
    if (!p) mui_report(MUI_ERR_NO_MEMORY);
    return p;
}

static void img_free(void *p)
{
    if (!g_work_size) mui_free_as(MUI_MEM_IMAGE, p);
    else if (p) g_work_used = (uint32_t)((uint8_t *)p - g_work);
}
#else
#define img_alloc(n) mui_malloc_as(MUI_MEM_IMAGE, (n))
#define img_free(p) mui_free_as(MUI_MEM_IMAGE, (p))
#endif

#if MUI_CFG_IMG_SCALE
/* Copies `count` pixels starting at pixel `first` of src into dst, with each pixel
 * repeated n times. Packed pixels (fewer than 8 bits) are most significant bit first. */
static void expand(uint8_t *dst, const uint8_t *src, int first, int count, int bpp, int n)
{
    if (bpp >= 8) {
        int bytes = bpp >> 3;
        const uint8_t *p = src + (size_t)first * (size_t)bytes;
        for (int i = 0; i < count; i++, p += bytes)
            for (int k = 0; k < n; k++, dst += bytes) memcpy(dst, p, (size_t)bytes);
        return;
    }
    uint32_t out = 0, mask = (1u << bpp) - 1u;
    memset(dst, 0, ((uint32_t)count * (uint32_t)n * (uint32_t)bpp + 7u) / 8u);
    for (int i = 0; i < count; i++) {
        uint32_t bit = (uint32_t)(first + i) * (uint32_t)bpp;
        uint32_t v = (src[bit >> 3] >> (8u - (uint32_t)bpp - (bit & 7u))) & mask;
        for (int k = 0; k < n; k++, out += (uint32_t)bpp) dst[out >> 3] |= (uint8_t)(v << (8u - (uint32_t)bpp - (out & 7u)));
    }
}

/* Bytes that one expanded row can need for a visible width */
static uint32_t scaled_row_bytes(const job_t *j, int vis_w, int n)
{
    uint32_t w = (uint32_t)(vis_w + 2 * n);
    return j->kind == K_ALPHA ? MUI_STRIDE(w) + w : (w * j->bpp + 7u) / 8u;
}

/* Draws the n rows that source row `sy` makes. `src` holds source pixel `first`
 * for source column `sx_a`; `count` pixels are needed. */
static void emit_scaled(mui_canvas_t *c, const job_t *j, uint8_t *buf, const uint8_t *src, int first, int count,
                        int n, int x, int y, int sy, int sx_a, mui_rect_t vis)
{
    job_t e = *j;
    int out_px = count * n;
    uint32_t pitch;
    if (j->kind == K_ALPHA) {
        uint32_t plane = MUI_STRIDE((uint32_t)out_px);
        expand(buf, src, first, count, j->bpp, n);
        expand(buf + plane, src + j->px_stride, first, count, 8, n);
        e.px_stride = plane;
        pitch = plane + (uint32_t)out_px;
    } else {
        expand(buf, src, first, count, j->bpp, n);
        pitch = ((uint32_t)out_px * j->bpp + 7u) / 8u;
    }
    int top = y + sy * n, from = top > vis.y ? top : vis.y, to = top + n < vis.y + vis.h ? top + n : vis.y + vis.h;
    for (int dy = from; dy < to; dy++)
        apply(c, &e, mui_rect(vis.x - c->ox, dy - c->oy, vis.w, 1), buf, pitch, (int16_t)(vis.x - x - sx_a * n));
}

/* Like blit(), but every pixel becomes an n by n block. A source row has to fit
 * in the stream buffer. */
static void blit_scaled(mui_canvas_t *c, int x, int y, int w, int h, const mui_asset_t *a, uint32_t offset,
                        uint32_t stride, const job_t *j, int n)
{
    mui_rect_t vis = mui_rect(x, y, w * n, h * n);
    if (!mui_rect_intersect(&vis, c->clip)) return;
    int sx_a = (vis.x - x) / n, sx_b = (vis.x + vis.w - 1 - x) / n, count = sx_b - sx_a + 1;
    int sy_a = (vis.y - y) / n, sy_b = (vis.y + vis.h - 1 - y) / n;
    bool whole = j->kind == K_ALPHA;
    uint32_t first_bit = (uint32_t)sx_a * j->bpp;
    uint32_t byte0 = whole ? 0u : first_bit / 8u;
    uint32_t len = whole ? stride : ((uint32_t)(sx_a + count) * j->bpp + 7u) / 8u - byte0;
    int first = whole ? sx_a : (int)((first_bit % 8u) / j->bpp);
    if (!a->mem && len > mui_stream_capacity()) return;
    uint8_t *buf = (uint8_t *)img_alloc(scaled_row_bytes(j, vis.w, n));
    if (!buf) return;
    for (int sy = sy_a; sy <= sy_b; sy++) {
        mui_stream_t s;
        int rows;
        uint32_t pitch;
        const uint8_t *data;
        mui_stream_begin(&s, a, offset + (uint32_t)sy * stride + byte0, stride, len, 1);
        while ((data = mui_stream_next(&s, &rows, &pitch)) != NULL)
            emit_scaled(c, j, buf, data, first, count, n, x, y, sy, sx_a, vis);
    }
    img_free(buf);
}
#endif

#if MUI_CFG_IMG_RLE
/* Reads run-length coded bytes from an asset, a few at a time */
typedef struct {
    const mui_asset_t *a;
    uint32_t pos, end;
    uint8_t buf[32], have, next;
    int literal, run;
    uint8_t value;
} rle_t;

static uint8_t rle_raw(rle_t *d)
{
    if (d->next == d->have) {
        uint32_t n = d->end - d->pos;
        if (n > sizeof d->buf) n = sizeof d->buf;
        if (!n) return 0;               /* damaged data: stop with zeros */
        mui_asset_read(d->a, d->pos, d->buf, n);
        d->pos += n;
        d->have = (uint8_t)n;
        d->next = 0;
    }
    return d->buf[d->next++];
}

/* Decodes n bytes into dst, or skips them if dst is NULL */
static void rle_read(rle_t *d, uint8_t *dst, uint32_t n)
{
    while (n) {
        if (!d->literal && !d->run) {
            uint8_t control = rle_raw(d);
            if (control < 128) d->literal = control + 1;
            else { d->run = control - 125; d->value = rle_raw(d); }
        }
        if (d->run) {                       /* a run: set it in one go */
            uint32_t k = (uint32_t)d->run < n ? (uint32_t)d->run : n;
            if (dst) { memset(dst, d->value, k); dst += k; }
            d->run -= (int)k;
            n -= k;
        } else {                            /* literals: copy what the buffer holds */
            if (d->next == d->have && d->pos < d->end) { (void)rle_raw(d); d->next--; }  /* refill */
            uint32_t k = (uint32_t)d->literal, in = (uint32_t)(d->have - d->next);
            if (k > n) k = n;
            if (k > in) k = in;
            if (!k) { if (dst) memset(dst, 0, n); return; }     /* damaged data */
            if (dst) { memcpy(dst, d->buf + d->next, k); dst += k; }
            d->next = (uint8_t)(d->next + k);
            d->literal -= (int)k;
            n -= k;
        }
    }
}

/* Scanout always keeps stops, and band drawing does with MUI_CFG_RLE_STOPS. In
 * a scanout build, only the scanout context uses them, so two contexts never share. */
#define RLE_STOPS (MUI_CFG_SCAN || MUI_CFG_RLE_STOPS)
#if MUI_CFG_SCAN
#define RLE_STOPS_NOW() mui_scan_drawing()
#else
#define RLE_STOPS_NOW() true
#endif

#if RLE_STOPS
/* Where the decoder stopped in the images that were drawn last. Without it, each
 * line or band would decode the image again from its top. */
typedef struct {
    rle_t d;                            /* its asset pointer isn't used */
    const uint8_t *mem;
    uint32_t addr, offset;
    int row;
    bool used;
} rle_stop_t;
static rle_stop_t g_rle[MUI_CFG_SCAN_RLE];
static uint8_t g_rle_next;

void mui_rle_forget(void) { memset(g_rle, 0, sizeof g_rle); }

/* Finds the last stop at or above a row, and continues there. The caller puts the
 * next stop in the same place, so an image that is on the screen twice has two. */
static rle_stop_t *rle_resume(rle_t *d, uint32_t offset, int row)
{
    const mui_asset_t *a = d->a;
    rle_stop_t *best = NULL;
    for (int i = 0; i < MUI_CFG_SCAN_RLE; i++) {
        rle_stop_t *s = &g_rle[i];
        if (s->used && s->mem == a->mem && s->addr == a->addr && s->offset == offset && s->row <= row
            && (!best || s->row > best->row)) best = s;
    }
    if (best) {
        *d = best->d;
        d->a = a;
        return best;
    }
    best = &g_rle[g_rle_next];
    g_rle_next = (uint8_t)((g_rle_next + 1) % MUI_CFG_SCAN_RLE);
    best->used = true;
    best->mem = a->mem;
    best->addr = a->addr;
    best->offset = offset;
    best->row = 0;
    return best;
}

static void rle_keep(rle_stop_t *s, const rle_t *d, int row)
{
    s->d = *d;
    s->row = row;
}
#endif

/* Draws a compressed image one row at a time. The decoded row needs a buffer. */
static void blit_rle(mui_canvas_t *c, int x, int y, int w, int h, const mui_asset_t *a, uint32_t offset,
                     uint32_t size, uint32_t row_bytes, const job_t *j, int n)
{
    mui_rect_t vis = mui_rect(x, y, w * n, h * n);
    if (!mui_rect_intersect(&vis, c->clip)) return;
    uint8_t *row = (uint8_t *)img_alloc(row_bytes);
    if (!row) return;
#if MUI_CFG_IMG_SCALE
    uint8_t *wide = n > 1 ? (uint8_t *)img_alloc(scaled_row_bytes(j, vis.w, n)) : NULL;
    if (n > 1 && !wide) { img_free(row); return; }
#endif

    rle_t d;
    memset(&d, 0, sizeof d);
    d.a = a;
    d.pos = offset;
    d.end = offset + size;
    int skip = (vis.y - y) / n;         /* rows above the clip */
#if RLE_STOPS
    rle_stop_t *stop = RLE_STOPS_NOW() ? rle_resume(&d, offset, skip) : NULL;
    if (stop) skip -= stop->row;
#endif
    rle_read(&d, NULL, (uint32_t)skip * row_bytes);
#if MUI_CFG_IMG_SCALE
    if (n > 1) {
        int sx_a = (vis.x - x) / n, count = (vis.x + vis.w - 1 - x) / n - sx_a + 1;
        for (int sy = (vis.y - y) / n; sy <= (vis.y + vis.h - 1 - y) / n; sy++) {
#if RLE_STOPS
            /* the next line can need this row again */
            if (stop && sy == (vis.y + vis.h - 1 - y) / n) rle_keep(stop, &d, sy);
#endif
            rle_read(&d, row, row_bytes);
            emit_scaled(c, j, wide, row, sx_a, count, n, x, y, sy, sx_a, vis);
        }
        img_free(wide);
    } else
#endif
    for (int dy = vis.y; dy < vis.y + vis.h; dy++) {
        rle_read(&d, row, row_bytes);
        apply(c, j, mui_rect(vis.x - c->ox, dy - c->oy, vis.w, 1), row, row_bytes, (int16_t)(vis.x - x));
    }
#if RLE_STOPS
    if (stop && n == 1) rle_keep(stop, &d, vis.y + vis.h - y);
#endif
    img_free(row);
}
#endif

/* ------------------------------------------------------------------- images */

typedef struct {
    uint8_t type, flags, tindex;
    int16_t w, h;
    uint16_t pal_count;
    uint32_t data_off, payload;
} img_t;

#define IMG_RLE 1u
#define IMG_TRANSPARENT 2u

static bool image_parse(const mui_image_t *img, img_t *m)
{
    uint8_t h[IMG_HEADER];
    if (!img) return false;
    mui_asset_read(&img->asset, 0, h, IMG_HEADER);
    if (!prefix_ok(h, 'I')) return false;
    m->type = h[12];
    m->w = (int16_t)mui_rd16(h + 14);
    m->h = (int16_t)mui_rd16(h + 16);
    m->flags = h[18];
    m->pal_count = (uint16_t)(h[19] + 1u);
    m->tindex = h[20];
    m->payload = mui_rd32(h + 24);
    m->data_off = IMG_HEADER;

    bool native = m->type == MUI_IMG_NATIVE || m->type == MUI_IMG_NATIVE_A;
    if (native) {
        /* pixels must be in this build's format and byte order */
        if (h[13] != MUI_CFG_FORMAT) return false;
#if MUI_CFG_FORMAT == MUI_FMT_RGB565
        if ((h[3] & 1u) != (uint8_t)MUI_CFG_RGB565_SWAP) return false;
#else
        if (h[3] & 1u) return false;
#endif
    }
    if (m->flags & IMG_RLE) {
#if !MUI_CFG_IMG_RLE
        return false;
#endif
    }
    switch (m->type) {
    case MUI_IMG_NATIVE: case MUI_IMG_A1: case MUI_IMG_A2: case MUI_IMG_A4: case MUI_IMG_A8:
        return true;
#if MUI_CFG_IMG_ARGB
    case MUI_IMG_ARGB: return true;
#endif
#if MUI_CFG_IMG_ALPHA
    case MUI_IMG_NATIVE_A: return true;
#endif
#if MUI_CFG_IMG_PALETTE
    case MUI_IMG_P1: case MUI_IMG_P2: case MUI_IMG_P4: case MUI_IMG_P8:
        m->data_off += (uint32_t)m->pal_count * 4u;
        return true;
#endif
    default: return false;
    }
}

bool mui_image_size(const mui_image_t *img, int16_t *w, int16_t *h)
{
    img_t m;
    if (!image_parse(img, &m)) return false;
    if (w) *w = m.w;
    if (h) *h = m.h;
    return true;
}

static void draw_image(mui_canvas_t *c, int x, int y, const mui_image_t *img, mui_color_t tint, int n)
{
    img_t m;
    job_t j;
    uint32_t row;
    (void)n;                            /* unused without RLE and scaling */
    if (!image_parse(img, &m)) return;
    memset(&j, 0, sizeof j);
    j.tindex = (m.flags & IMG_TRANSPARENT) ? m.tindex : -1;
    j.color = tint;

    switch (m.type) {
    case MUI_IMG_NATIVE: j.kind = K_NATIVE; j.bpp = MUI_BPP; row = MUI_STRIDE(m.w); break;
    case MUI_IMG_ARGB: j.kind = K_ARGB; j.bpp = 32; row = (uint32_t)m.w * 4u; break;
    case MUI_IMG_NATIVE_A:
        j.kind = K_ALPHA; j.bpp = MUI_BPP; j.px_stride = MUI_STRIDE(m.w);
        row = j.px_stride + (uint32_t)m.w;
        break;
    case MUI_IMG_P1: case MUI_IMG_P2: case MUI_IMG_P4: case MUI_IMG_P8:
        j.kind = K_INDEXED; j.bpp = (uint8_t)(m.type & 15u); row = ((uint32_t)m.w * j.bpp + 7u) / 8u;
        break;
    default: j.kind = K_MASK; j.bpp = m.type; row = ((uint32_t)m.w * j.bpp + 7u) / 8u; break;
    }

    /* a palette in external storage is copied to RAM for the draw */
    uint8_t *pal_copy = NULL;
    if (j.kind == K_INDEXED) {
        if (img->asset.mem) {
            j.pal = img->asset.mem + IMG_HEADER;
        } else {
            pal_copy = (uint8_t *)img_alloc((uint32_t)m.pal_count * 4u);
            if (!pal_copy) return;
            mui_asset_read(&img->asset, IMG_HEADER, pal_copy, (uint32_t)m.pal_count * 4u);
            j.pal = pal_copy;
        }
    }
#if MUI_CFG_IMG_RLE
    if (m.flags & IMG_RLE)
        blit_rle(c, x, y, m.w, m.h, &img->asset, m.data_off, m.payload, row, &j, n);
    else
#endif
#if MUI_CFG_IMG_SCALE
        if (n > 1) blit_scaled(c, x, y, m.w, m.h, &img->asset, m.data_off, row, &j, n);
        else
#endif
        blit(c, x, y, m.w, m.h, &img->asset, m.data_off, row, &j);
    img_free(pal_copy);
}

void mui_draw_image(mui_canvas_t *c, int16_t x, int16_t y, const mui_image_t *img, mui_color_t tint)
{
    draw_image(c, x, y, img, tint, 1);
}

#if MUI_CFG_IMG_SCALE
void mui_draw_image_scaled(mui_canvas_t *c, int16_t x, int16_t y, const mui_image_t *img, mui_color_t tint, uint8_t scale)
{
    draw_image(c, x, y, img, tint, scale ? scale : 1);
}
#endif

#if MUI_CFG_IMG_NINE
/* Draws part of an image at x,y, inside `bound` */
static void draw_part(mui_canvas_t *c, int x, int y, const mui_image_t *img, mui_rect_t src, mui_color_t tint, mui_rect_t bound)
{
    mui_rect_t saved = c->clip, clip = mui_rect(x, y, src.w, src.h);
    if (src.w <= 0 || src.h <= 0 || !mui_rect_intersect(&clip, bound) || !mui_rect_intersect(&clip, saved)) return;
    c->clip = clip;
    draw_image(c, x - src.x, y - src.y, img, tint, 1);
    c->clip = saved;
}

void mui_draw_image_part(mui_canvas_t *c, int16_t x, int16_t y, const mui_image_t *img, mui_rect_t src, mui_color_t tint)
{
    draw_part(c, x, y, img, src, tint, mui_rect(x, y, src.w, src.h));
}

/* Repeats a part of an image across an area */
static void tile(mui_canvas_t *c, mui_rect_t area, const mui_image_t *img, mui_rect_t src, mui_color_t tint)
{
    mui_rect_t seen = area;
    if (src.w <= 0 || src.h <= 0 || !mui_rect_intersect(&seen, c->clip)) return;
    /* start at the first tile that the clip can show, so a band skips the others */
    for (int ty = area.y + (seen.y - area.y) / src.h * src.h; ty < seen.y + seen.h; ty += src.h)
        for (int tx = area.x + (seen.x - area.x) / src.w * src.w; tx < seen.x + seen.w; tx += src.w)
            draw_part(c, tx, ty, img, src, tint, seen);
}

void mui_draw_image_tiled(mui_canvas_t *c, mui_rect_t area, const mui_image_t *img, mui_color_t tint)
{
    int16_t w, h;
    if (mui_image_size(img, &w, &h)) tile(c, area, img, mui_rect(0, 0, w, h), tint);
}

void mui_draw_image_nine(mui_canvas_t *c, mui_rect_t r, const mui_image_t *img, mui_insets_t in, mui_color_t tint)
{
    int16_t w, h;
    if (!mui_image_size(img, &w, &h)) return;
    int l = in.left, t = in.top, rt = in.right, b = in.bottom;
    int cw = w - l - rt, ch = h - t - b;
    if (cw < 0 || ch < 0) return;
    int mw = r.w - l - rt, mh = r.h - t - b;       /* the middle of the destination */
    int xr = r.x + r.w - rt, yb = r.y + r.h - b;
    mui_rect_t whole = mui_rect(r.x, r.y, r.w, r.h);
    draw_part(c, r.x, r.y, img, mui_rect(0, 0, l, t), tint, whole);
    draw_part(c, xr, r.y, img, mui_rect(w - rt, 0, rt, t), tint, whole);
    draw_part(c, r.x, yb, img, mui_rect(0, h - b, l, b), tint, whole);
    draw_part(c, xr, yb, img, mui_rect(w - rt, h - b, rt, b), tint, whole);
    if (mw > 0) {
        tile(c, mui_rect(r.x + l, r.y, mw, t), img, mui_rect(l, 0, cw, t), tint);
        tile(c, mui_rect(r.x + l, yb, mw, b), img, mui_rect(l, h - b, cw, b), tint);
    }
    if (mh > 0) {
        tile(c, mui_rect(r.x, r.y + t, l, mh), img, mui_rect(0, t, l, ch), tint);
        tile(c, mui_rect(xr, r.y + t, rt, mh), img, mui_rect(w - rt, t, rt, ch), tint);
    }
    if (mw > 0 && mh > 0) tile(c, mui_rect(r.x + l, r.y + t, mw, mh), img, mui_rect(l, t, cw, ch), tint);
}
#endif

/* --------------------------------------------------------------------- fonts */

typedef struct {
    uint8_t bpp, flags, nranges;
    int16_t height;
    uint16_t total, kerns;
    uint32_t kern_off, table_off;
    struct { uint32_t first; uint16_t count, base; } range[MUI_CFG_FONT_RANGES_MAX];
} font_info_t;

#if MUI_CFG_FONT_CACHE
/* The cache holds font headers in a small table, and glyphs in a pool. Each
 * glyph record is its descriptor followed by its bitmap. When the pool is full,
 * the cache clears it, which keeps the code small and needs no bookkeeping. */
typedef struct {
    uint32_t addr, cp;
    uint16_t total;             /* record size in bytes, a multiple of 4 */
    uint8_t g[GLYPH_SIZE];
} glyph_rec_t;

#define REC_SIZE ((uint32_t)((sizeof(glyph_rec_t) + 3u) & ~3u))

static struct { uint32_t addr; uint8_t h[FONT_HDR_MAX]; bool used; } g_hdr[MUI_CFG_FONT_CACHE_FONTS];
static uint8_t g_hdr_next;
static uint8_t *g_pool;
static uint32_t g_pool_size, g_pool_used;

void mui_font_cache_flush(void)
{
    memset(g_hdr, 0, sizeof g_hdr);
    g_pool_used = 0;
}

void mui_font_cache_release(void)
{
    mui_font_cache_flush();
    g_pool = NULL;
    g_pool_size = 0;
}

bool mui_font_cache_init(void *buffer, uint32_t size)
{
    mui_font_cache_release();
    uintptr_t start = ((uintptr_t)buffer + 3u) & ~(uintptr_t)3u;
    if (!buffer) return true;
    if (size < (uint32_t)(start - (uintptr_t)buffer)) return false;
    size -= (uint32_t)(start - (uintptr_t)buffer);
    if (size < REC_SIZE + 4u) return false;
    g_pool = (uint8_t *)start;
    g_pool_size = size & ~3u;
    return true;
}

static const glyph_rec_t *cache_find(uint32_t addr, uint32_t cp)
{
    for (uint32_t o = 0; o < g_pool_used;) {
        const glyph_rec_t *r = (const glyph_rec_t *)(g_pool + o);
        if (r->addr == addr && r->cp == cp) return r;
        o += r->total;
    }
    return NULL;
}

/* Reads a glyph's descriptor and, if it fits, its bitmap into the pool. */
static const glyph_rec_t *cache_add(const mui_font_t *f, const font_info_t *i, uint32_t cp, uint32_t index)
{
    uint8_t g[GLYPH_SIZE];
    mui_asset_read(&f->asset, i->table_off + index * GLYPH_SIZE, g, GLYPH_SIZE);
    uint32_t len = (uint32_t)g[5] * (((uint32_t)g[4] * i->bpp + 7u) / 8u);
    uint32_t total = REC_SIZE + ((len + 3u) & ~3u);
    if (total > g_pool_size || total > 0xFFFFu) {
        len = 0;                        /* too big: keep the descriptor only */
        total = REC_SIZE;
    }
    if (g_pool_used + total > g_pool_size) g_pool_used = 0;
    glyph_rec_t *r = (glyph_rec_t *)(g_pool + g_pool_used);
    r->addr = f->asset.addr;
    r->cp = cp;
    r->total = (uint16_t)total;
    memcpy(r->g, g, GLYPH_SIZE);
    if (len) mui_asset_read(&f->asset, mui_rd32(g), (uint8_t *)r + REC_SIZE, len);
    g_pool_used += total;
    return r;
}
#else
void mui_font_cache_release(void) {}
#endif

static void font_header(const mui_font_t *f, uint8_t *h)
{
#if MUI_CFG_FONT_CACHE
    if (!f->asset.mem && g_pool) {
        for (int n = 0; n < MUI_CFG_FONT_CACHE_FONTS; n++)
            if (g_hdr[n].used && g_hdr[n].addr == f->asset.addr) {
                memcpy(h, g_hdr[n].h, FONT_HDR_MAX);
                return;
            }
        mui_asset_read(&f->asset, 0, h, FONT_HDR_MAX);
        if (prefix_ok(h, 'F')) {
            g_hdr[g_hdr_next].addr = f->asset.addr;
            memcpy(g_hdr[g_hdr_next].h, h, FONT_HDR_MAX);
            g_hdr[g_hdr_next].used = true;
            g_hdr_next = (uint8_t)((g_hdr_next + 1) % MUI_CFG_FONT_CACHE_FONTS);
        }
        return;
    }
#endif
    mui_asset_read(&f->asset, 0, h, FONT_HDR_MAX);
}

static bool font_info(const mui_font_t *f, font_info_t *i)
{
    uint8_t h[FONT_HDR_MAX];
    if (!f) return false;
    font_header(f, h);
    if (!prefix_ok(h, 'F')) return false;
    i->bpp = h[12];
    i->flags = h[13];
    i->height = (int16_t)mui_rd16(h + 14);
    i->nranges = h[18] < MUI_CFG_FONT_RANGES_MAX ? h[18] : MUI_CFG_FONT_RANGES_MAX;
    i->total = mui_rd16(h + 20);
    i->kerns = mui_rd16(h + 22);
    i->kern_off = mui_rd32(h + 24);
    i->table_off = FONT_FIXED + FONT_RANGE * h[18];
    for (int r = 0; r < i->nranges; r++) {
        const uint8_t *p = h + FONT_FIXED + FONT_RANGE * (unsigned)r;
        i->range[r].first = mui_rd32(p);
        i->range[r].count = mui_rd16(p + 4);
        i->range[r].base = mui_rd16(p + 6);
    }
    return true;
}

static uint32_t utf8_next(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s;
    uint32_t cp = *p++;
    int extra = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
    if (extra) cp &= 0x3Fu >> extra;
    while (extra-- && (*p & 0xC0u) == 0x80u) cp = (cp << 6) | (*p++ & 0x3Fu);
    *s = (const char *)p;
    return cp;
}

#define NO_GLYPH 0xFFFFFFFFu

static uint32_t glyph_index(const font_info_t *i, uint32_t cp)
{
    for (int r = 0; r < i->nranges; r++)
        if (cp >= i->range[r].first && cp - i->range[r].first < i->range[r].count)
            return (uint32_t)i->range[r].base + (cp - i->range[r].first);
    return NO_GLYPH;
}

/* Reads a glyph descriptor. A code point that the font lacks is drawn as '?'.
 * If the glyph's bitmap is in the cache, *bits points to it, and otherwise
 * *bits is NULL and the caller streams it. *index is the glyph's number. */
static bool glyph_read(const mui_font_t *f, const font_info_t *i, uint32_t cp, uint8_t *g,
                       const uint8_t **bits, uint32_t *index)
{
    uint32_t n = glyph_index(i, cp);
    if (n == NO_GLYPH) {
        cp = '?';
        n = glyph_index(i, cp);
    }
    if (n == NO_GLYPH || n >= i->total) return false;
    *bits = NULL;
    *index = n;
#if MUI_CFG_FONT_CACHE
    if (!f->asset.mem && g_pool) {
        const glyph_rec_t *r = cache_find(f->asset.addr, cp);
        if (!r) r = cache_add(f, i, cp, n);
        memcpy(g, r->g, GLYPH_SIZE);
        if (r->total > REC_SIZE) *bits = (const uint8_t *)r + REC_SIZE;
        return true;
    }
#endif
    mui_asset_read(&f->asset, i->table_off + n * GLYPH_SIZE, g, GLYPH_SIZE);
    return true;
}

/* Returns the kerning between two glyphs in pixels: the pairs are sorted, so
 * this is a binary search. */
static int kerning(const mui_font_t *f, const font_info_t *i, uint32_t left, uint32_t right)
{
#if MUI_CFG_FONT_KERNING
    if (!(i->flags & 1u) || !i->kerns || left == NO_GLYPH) return 0;
    uint32_t key = (left << 16) | right, lo = 0, hi = i->kerns;
    while (lo < hi) {
        uint8_t e[KERN_SIZE];
        uint32_t mid = (lo + hi) / 2u;
        mui_asset_read(&f->asset, i->kern_off + mid * KERN_SIZE, e, KERN_SIZE);
        uint32_t k = ((uint32_t)mui_rd16(e) << 16) | mui_rd16(e + 2);
        if (k == key) return (int8_t)e[4];
        if (k < key) lo = mid + 1u;
        else hi = mid;
    }
#else
    (void)f; (void)i; (void)left; (void)right;
#endif
    return 0;
}

int16_t mui_font_height(const mui_font_t *font)
{
    font_info_t i;
    return font_info(font, &i) ? i.height : 0;
}

/* ------------------------------------------------------------------ spacing */

#if MUI_CFG_TEXT_SPACING
static mui_text_spacing_t g_spacing;
#define LETTER ((int)g_spacing.letter)
#define LINE_GAP ((int)g_spacing.line)

mui_text_spacing_t mui_set_text_spacing(mui_text_spacing_t spacing)
{
    mui_text_spacing_t old = g_spacing;
    g_spacing = spacing;
    return old;
}
#else
#define LETTER 0
#define LINE_GAP 0
#endif

/* The distance between the tops of two lines */
static int line_pitch(const font_info_t *i) { return i->height + LINE_GAP; }

/* Measures a string, or the part of it before `end`. */
static int16_t width_to(const mui_font_t *font, const char *text, const char *end)
{
    font_info_t i;
    uint8_t g[GLYPH_SIZE];
    const uint8_t *bits;
    uint32_t idx, prev = NO_GLYPH;
    int w = 0;
    if (!text || !font_info(font, &i)) return 0;
    while (end ? text < end : *text)
        if (glyph_read(font, &i, utf8_next(&text), g, &bits, &idx)) {
            w += g[8] + kerning(font, &i, prev, idx) + LETTER;
            prev = idx;
        }
    return (int16_t)w;
}

int16_t mui_text_width(const mui_font_t *font, const char *text) { return width_to(font, text, NULL); }

int16_t mui_text_width_n(const mui_font_t *font, const char *text, size_t bytes)
{
    size_t n = text ? strlen(text) : 0;
    return width_to(font, text, text ? text + (bytes < n ? bytes : n) : NULL);
}

/* Draws a string, or the part of it before `end`. */
static int16_t draw_to(mui_canvas_t *c, int16_t x, int16_t y, const mui_font_t *font,
                       const char *text, const char *end, mui_color_t color)
{
    font_info_t i;
    uint8_t g[GLYPH_SIZE];
    const uint8_t *bits;
    uint32_t idx, prev = NO_GLYPH;
    int pen = x;
    if (!text || !font_info(font, &i)) return 0;
    /* skip the whole line when it is outside the current band */
    if (y >= c->clip.y + c->clip.h || y + i.height <= c->clip.y) return width_to(font, text, end);
    job_t j;
    memset(&j, 0, sizeof j);
    j.kind = K_MASK;
    j.bpp = i.bpp;
    j.color = color;
    j.tindex = -1;
    while ((end ? text < end : *text) && pen < c->clip.x + c->clip.w) {
        if (!glyph_read(font, &i, utf8_next(&text), g, &bits, &idx)) continue;
        pen += kerning(font, &i, prev, idx);
        prev = idx;
        int w = g[4], h = g[5];
        if (w && h) {
            mui_asset_t cached = MUI_ASSET_MEM(bits);
            blit(c, pen + (int8_t)g[6], y + (int8_t)g[7], w, h, bits ? &cached : &font->asset,
                 bits ? 0u : mui_rd32(g), ((uint32_t)w * i.bpp + 7u) / 8u, &j);
        }
        pen += g[8] + LETTER;
    }
    return (int16_t)(pen - x);
}

int16_t mui_draw_text(mui_canvas_t *c, int16_t x, int16_t y, const mui_font_t *font,
                      const char *text, mui_color_t color)
{
    return draw_to(c, x, y, font, text, NULL, color);
}

/* ---------------------------------------------------------------- text boxes */

static int align_x(mui_text_align_t align, int box_w, int line_w)
{
    int spare = box_w - line_w;
    return align == MUI_TEXT_CENTER ? spare / 2 : align == MUI_TEXT_RIGHT ? spare : 0;
}

/* Finds the end of the line that starts at `s`. It breaks at a newline, or at
 * the last space that fits, or in the middle of a word that is too long. The
 * next line starts at `*pnext`, after the spaces that the break skips. */
static int line_break(const mui_font_t *font, const font_info_t *info, const char *s, int box_w,
                      const char **pend, const char **pnext)
{
    uint8_t g[GLYPH_SIZE];
    const uint8_t *bits;
    const char *p = s, *end, *next, *brk_end = NULL, *brk_next = NULL;
    int w = 0, w_brk = 0;
    uint32_t idx, prev = NO_GLYPH;
    for (;;) {
        if (!*p) { end = next = p; break; }
        const char *q = p;
        uint32_t cp = utf8_next(&q);
        if (cp == '\n') { end = p; next = q; break; }
        int a = 0;
        if (glyph_read(font, info, cp, g, &bits, &idx)) {
            a = g[8] + kerning(font, info, prev, idx) + LETTER;
            prev = idx;
        }
        if (w + a > box_w && p > s) {
            if (brk_end) { end = brk_end; next = brk_next; w = w_brk; }
            else { end = next = p; }
            break;
        }
        if (cp == ' ') { brk_end = p; brk_next = q; w_brk = w; }
        w += a;
        p = q;
    }
    if (*end != '\n')
        while (*next == ' ') next++;
    *pend = end;
    *pnext = next;
    return w;
}

int16_t mui_text_line(const mui_font_t *font, const char *text, int16_t width, const char **end, const char **next)
{
    font_info_t info;
    const char *e, *n;
    if (!text || !font_info(font, &info)) {
        /* one line with all of the text, so that a loop over the lines ends */
        if (text) text += strlen(text);
        if (end) *end = text;
        if (next) *next = text;
        return 0;
    }
    int w = line_break(font, &info, text, width, &e, &n);
    if (end) *end = e;
    if (next) *next = n;
    return (int16_t)w;
}

int16_t mui_font_line_pitch(const mui_font_t *font)
{
    font_info_t info;
    return font_info(font, &info) ? (int16_t)line_pitch(&info) : 0;
}

/* Breaks text into lines and draws them if c isn't NULL. Returns the number of
 * lines. */
static int wrap_lines(mui_canvas_t *c, mui_rect_t box, const mui_font_t *font, const char *text,
                      mui_color_t color, mui_text_align_t align)
{
    font_info_t info;
    int lines = 0;
    if (!text || !font_info(font, &info)) return 0;
    for (const char *s = text; *s;) {
        const char *end, *next;
        int w = line_break(font, &info, s, box.w, &end, &next);
        if (c)
            draw_to(c, (int16_t)(box.x + align_x(align, box.w, w)), (int16_t)(box.y + lines * line_pitch(&info)),
                    font, s, end, color);
        lines++;
        s = next;
    }
    return lines;
}

int16_t mui_text_box_height(const mui_font_t *font, const char *text, int16_t width)
{
    if (!font) font = mui_style()->font;
    int n = wrap_lines(NULL, mui_rect(0, 0, width, 0), font, text, 0, MUI_TEXT_LEFT);
    return (int16_t)(n ? n * mui_font_line_pitch(font) - LINE_GAP : 0);
}

int16_t mui_draw_text_box(mui_canvas_t *c, mui_rect_t box, const mui_font_t *font, const char *text,
                          mui_color_t color, mui_text_align_t align, mui_wrap_t wrap)
{
    mui_rect_t saved = c->clip, clip = box;
    int height;
    if (!font) font = mui_style()->font;
    height = mui_font_height(font);
    if (!text || !mui_rect_intersect(&clip, saved)) return 0;
    c->clip = clip;

    if (wrap == MUI_WRAP_WORDS) {
        int n = wrap_lines(c, box, font, text, color, align);
        height = n ? n * mui_font_line_pitch(font) - LINE_GAP : 0;
    } else {
        int y = box.y + (box.h - height) / 2, w = mui_text_width(font, text);
        if (wrap == MUI_WRAP_ELLIPSIS && w > box.w) {
            /* keep the longest start of the text that leaves room for "..." */
            const char *p = text, *keep = text;
            int dots = mui_text_width(font, "..."), pen = 0;
            while (*p) {
                const char *q = p;
                utf8_next(&q);
                int next_w = width_to(font, text, q);
                if (next_w + dots > box.w) break;
                pen = next_w;
                keep = p = q;
            }
            draw_to(c, box.x, (int16_t)y, font, text, keep, color);
            draw_to(c, (int16_t)(box.x + pen), (int16_t)y, font, "...", NULL, color);
        } else {
            draw_to(c, (int16_t)(box.x + align_x(align, box.w, w)), (int16_t)y, font, text, NULL, color);
        }
    }
    c->clip = saved;
    return (int16_t)height;
}

int16_t mui_draw_text_n(mui_canvas_t *c, int16_t x, int16_t y, const mui_font_t *font,
                        const char *text, size_t bytes, mui_color_t color)
{
    size_t n = text ? strlen(text) : 0;
    return draw_to(c, x, y, font, text, text ? text + (bytes < n ? bytes : n) : NULL, color);
}
