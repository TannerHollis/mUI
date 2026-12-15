/* Memory, invalid areas and the banded refresh pipeline */
#include "mg_internal.h"

#if MG_CFG_STDLIB_ALLOC
#include <stdlib.h>
static void *std_alloc(size_t n, void *ctx) { (void)ctx; return malloc(n); }
static void std_free(void *p, void *ctx) { (void)ctx; free(p); }
static void *(*g_alloc)(size_t, void *) = std_alloc;
static void (*g_release)(void *, void *) = std_free;
#else
static void *(*g_alloc)(size_t, void *);
static void (*g_release)(void *, void *);
#endif
static void *g_alloc_ctx;

void mg_set_allocator(void *(*alloc)(size_t, void *), void (*release)(void *, void *), void *ctx)
{
    g_alloc = alloc;
    g_release = release;
    g_alloc_ctx = ctx;
}

void *mg_malloc(size_t n)
{
    void *p = g_alloc ? g_alloc(n, g_alloc_ctx) : NULL;
    if (p) memset(p, 0, n);
    return p;
}

void mg_free(void *p)
{
    if (p && g_release) g_release(p, g_alloc_ctx);
}

/* ------------------------------------------------------------------ state */

static struct {
    mg_display_t drv;
    uint8_t *buf[2];
    uint32_t buf_size;
    mg_rect_t dirty[MG_CFG_DIRTY_MAX];  /* collected for the next frame */
    mg_rect_t frame[MG_CFG_DIRTY_MAX];  /* being drawn */
    uint8_t ndirty, nframe, area;
    int16_t line;                       /* next row within the current area */
    uint8_t next_buf;
} d;

static volatile bool g_flushing;

void mg_display_flush_done(void) { g_flushing = false; }
bool mg_display_busy(void) { return g_flushing; }
bool mg_display_shared_bus(void) { return d.drv.shared_bus; }
int16_t mg_display_width(void) { return d.drv.width; }
int16_t mg_display_height(void) { return d.drv.height; }

void mg_display_wait(void)
{
    while (g_flushing)
        if (d.drv.idle) d.drv.idle(d.drv.ctx);
}

bool mg_init(const mg_display_t *display)
{
    mg_deinit();
    if (!display || !display->flush || display->width <= 0 || display->height <= 0 || !display->band_lines)
        return false;
    d.drv = *display;
    d.buf_size = MG_STRIDE(display->width) * display->band_lines;
    d.buf[0] = (uint8_t *)mg_malloc(d.buf_size);
    d.buf[1] = display->double_buffer ? (uint8_t *)mg_malloc(d.buf_size) : d.buf[0];
    if (!d.buf[0] || !d.buf[1] || !mg_screen()) {
        mg_deinit();
        return false;
    }
    mg_obj_set_size(mg_screen(), display->width, display->height);
    mg_invalidate_all();
    return true;
}

void mg_deinit(void)
{
    mg_display_wait();
    mg_2d_sync();
    if (d.buf[0]) mg_obj_delete(mg_screen());
    mg_storage_deinit();
    if (d.buf[1] != d.buf[0]) mg_free(d.buf[1]);
    mg_free(d.buf[0]);
    memset(&d, 0, sizeof d);
}

/* ------------------------------------------------------------- invalidate */

static mg_rect_t rect_union(mg_rect_t a, mg_rect_t b)
{
    int x0 = mg_min16(a.x, b.x), y0 = mg_min16(a.y, b.y);
    int x1 = mg_max16(a.x + a.w, b.x + b.w), y1 = mg_max16(a.y + a.h, b.y + b.h);
    return mg_rect(x0, y0, x1 - x0, y1 - y0);
}

void mg_invalidate(mg_rect_t r)
{
    if (!mg_rect_intersect(&r, mg_rect(0, 0, d.drv.width, d.drv.height))) return;
#if MG_BPP < 8
    /* display windows must start and end on a byte boundary */
    {
        int align = 8 / MG_BPP;
        int x0 = r.x - r.x % align;
        int x1 = (r.x + r.w + align - 1) / align * align;
        r.x = (int16_t)x0;
        r.w = (int16_t)((x1 < d.drv.width ? x1 : d.drv.width) - x0);
    }
#endif
    for (int i = 0; i < d.ndirty; i++) {
        mg_rect_t overlap = r;
        if (mg_rect_intersect(&overlap, d.dirty[i])) {
            /* absorb and re-insert, as the union may now touch others */
            r = rect_union(r, d.dirty[i]);
            d.dirty[i] = d.dirty[--d.ndirty];
            i = -1;
        }
    }
    if (d.ndirty == MG_CFG_DIRTY_MAX) r = rect_union(r, d.dirty[--d.ndirty]);
    d.dirty[d.ndirty++] = r;
}

void mg_invalidate_all(void) { mg_invalidate(mg_rect(0, 0, d.drv.width, d.drv.height)); }

/* ---------------------------------------------------------------- refresh */

bool mg_refresh_step(void)
{
    if (!d.buf[0]) return false;

    if (d.area >= d.nframe) {
        /* start a new frame */
        mg_tree_layout();
        if (!d.ndirty) return g_flushing;
        memcpy(d.frame, d.dirty, sizeof d.dirty);
        d.nframe = d.ndirty;
        d.ndirty = 0;
        d.area = 0;
        d.line = 0;
    }

    /* with one buffer we must not draw into it while it is being sent */
    if (g_flushing && (!d.drv.double_buffer || d.drv.shared_bus)) return true;

    mg_rect_t a = d.frame[d.area];
    uint32_t stride = MG_STRIDE(a.w);
    int lines = (int)(d.buf_size / stride);
    if (lines > a.h - d.line) lines = a.h - d.line;

    mg_canvas_t c;
    c.surf.pixels = d.buf[d.next_buf];
    c.surf.stride = stride;
    c.surf.w = a.w;
    c.surf.h = (int16_t)lines;
    c.ox = a.x;
    c.oy = (int16_t)(a.y + d.line);
    c.clip = mg_rect(c.ox, c.oy, a.w, lines);

    mg_tree_draw(&c);
    mg_2d_sync();

    mg_display_wait();      /* double buffering: previous band must be gone */
    g_flushing = true;
    d.drv.flush(d.drv.ctx, &c.clip, c.surf.pixels, stride * (uint32_t)lines);
    if (d.drv.double_buffer) d.next_buf ^= 1;

    d.line = (int16_t)(d.line + lines);
    if (d.line >= a.h) {
        d.line = 0;
        d.area++;
    }
    return true;
}

void mg_refresh(void)
{
    while (mg_refresh_step()) {
        /* sleep only when there is nothing left to draw ahead of the transfer */
        if (!d.drv.double_buffer || d.drv.shared_bus || d.area >= d.nframe)
            mg_display_wait();
    }
}
