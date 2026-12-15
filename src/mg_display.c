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
    uint8_t x_align, y_align;           /* in pixels, powers of two */
    bool owns_buffers;                  /* false in direct mode */
    bool frame_open;                    /* frame_done is still due */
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
    if (!display || display->width <= 0 || display->height <= 0) return false;
    if (!display->framebuffer && (!display->flush || !display->band_lines)) return false;
    if (display->timeout_ms && !mg_has_clock()) return false;
    d.drv = *display;
    d.x_align = display->x_align ? display->x_align : 1;
    d.y_align = display->y_align ? display->y_align : 1;
#if MG_BPP < 8
    if (d.x_align < 8 / MG_BPP) d.x_align = 8 / MG_BPP;      /* whole bytes */
#endif
    if (display->framebuffer) {
        d.buf[0] = d.buf[1] = display->framebuffer;
        d.buf_size = MG_STRIDE(display->width) * (uint32_t)display->height;
    } else {
        if (display->band_lines < d.y_align) { memset(&d, 0, sizeof d); return false; }
        d.owns_buffers = true;
        d.buf_size = MG_STRIDE(display->width) * display->band_lines;
        d.buf[0] = (uint8_t *)mg_malloc(d.buf_size);
        d.buf[1] = display->double_buffer ? (uint8_t *)mg_malloc(d.buf_size) : d.buf[0];
    }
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
#if MG_CFG_ANIM
    mg_anim_reset();
#endif
    mg_storage_deinit();
    mg_font_cache_release();
    if (d.owns_buffers) {
        if (d.buf[1] != d.buf[0]) mg_free(d.buf[1]);
        mg_free(d.buf[0]);
    }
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
    /* Grow the area to the display's window alignment. In 1-bit and 4-bit
     * builds this also keeps windows on byte boundaries. */
    {
        int ax = d.x_align ? d.x_align : 1, ay = d.y_align ? d.y_align : 1;
        int x0 = r.x - r.x % ax, y0 = r.y - r.y % ay;
        int x1 = (r.x + r.w + ax - 1) / ax * ax, y1 = (r.y + r.h + ay - 1) / ay * ay;
        r.x = (int16_t)x0;
        r.y = (int16_t)y0;
        r.w = (int16_t)((x1 < d.drv.width ? x1 : d.drv.width) - x0);
        r.h = (int16_t)((y1 < d.drv.height ? y1 : d.drv.height) - y0);
    }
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
        /* the last band has gone out: the frame is complete */
        if (d.frame_open && !g_flushing) {
            d.frame_open = false;
            if (d.drv.frame_done) d.drv.frame_done(d.drv.ctx);
        }
        /* start a new frame */
        mg_tree_layout();
        if (!d.ndirty) return g_flushing || d.frame_open;
        memcpy(d.frame, d.dirty, sizeof d.dirty);
        d.nframe = d.ndirty;
        d.ndirty = 0;
        d.area = 0;
        d.line = 0;
        d.frame_open = true;
        if (d.drv.frame_start) d.drv.frame_start(d.drv.ctx);
    }

    if (d.drv.framebuffer) {
        /* direct mode: draw the whole area into the framebuffer */
        mg_rect_t a = d.frame[d.area++];
        mg_canvas_t c;
        c.surf.pixels = d.buf[0];
        c.surf.stride = MG_STRIDE(d.drv.width);
        c.surf.w = d.drv.width;
        c.surf.h = d.drv.height;
        c.ox = c.oy = 0;
        c.clip = a;
        mg_tree_draw(&c);
        mg_2d_sync();
        return true;
    }

    /* With one buffer, the next band can't be drawn while this one is being sent. */
    if (g_flushing && (!d.drv.double_buffer || d.drv.shared_bus)) return true;

    mg_rect_t a = d.frame[d.area];
    uint32_t stride = MG_STRIDE(a.w);
    int lines = (int)(d.buf_size / stride);
    if (lines > a.h - d.line) lines = a.h - d.line;
    /* every band but the last must keep the window alignment */
    if (lines < a.h - d.line && lines > d.y_align) lines -= lines % d.y_align;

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
