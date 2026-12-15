/* Invalid areas and the banded refresh pipeline. */
#include "mg_internal.h"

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

static volatile bool g_flushing, g_flush_failed;
static uint32_t g_flush_start;

void mg_display_flush_done(void) { g_flushing = false; }

void mg_display_flush_failed(void)
{
    g_flush_failed = true;      /* set first, so the waiter sees it */
    g_flushing = false;
}

bool mg_display_busy(void) { return g_flushing; }
bool mg_display_shared_bus(void) { return d.drv.shared_bus; }
int16_t mg_display_width(void) { return d.drv.width; }
int16_t mg_display_height(void) { return d.drv.height; }

/* Waits for the current transfer. Gives up after the driver's timeout, and
 * reports a failed or timed out transfer to the error handler. */
void mg_display_wait(void)
{
    while (g_flushing) {
        if (mg_timed_out(g_flush_start, d.drv.timeout_ms)) {
            if (d.drv.abort) d.drv.abort(d.drv.ctx);
            g_flushing = false;
            mg_report(MG_ERR_DISPLAY_TIMEOUT);
            break;
        }
        if (d.drv.idle) d.drv.idle(d.drv.ctx);
    }
    if (g_flush_failed) {
        g_flush_failed = false;
        mg_report(MG_ERR_DISPLAY_FAILED);
    }
}

bool mg_init(const mg_display_t *display)
{
    mg_deinit();
    if (!display || !display->flush || display->width <= 0 || display->height <= 0 || !display->band_lines)
        return false;
    if (display->timeout_ms && !mg_has_clock()) return false;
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

    /* a lost interrupt must not stall a loop that never blocks */
    if (g_flush_failed || (g_flushing && mg_timed_out(g_flush_start, d.drv.timeout_ms)))
        mg_display_wait();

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
    g_flush_start = mg_now();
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
