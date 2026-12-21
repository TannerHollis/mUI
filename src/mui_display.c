/* SPDX-License-Identifier: Apache-2.0 */
/* Invalid areas and the banded refresh pipeline. */
#include "mui_internal.h"

/* ------------------------------------------------------------------ state */

static struct {
    /* The small members come first, where one Cortex-M0 instruction reaches them */
    uint8_t ndirty, nframe, area;
    int16_t line;                       /* next row within the current area */
    uint8_t next_buf;
    uint8_t x_mask, y_mask;             /* the window alignment in pixels, less one */
    bool owns_buffers;                  /* false in direct mode */
    bool frame_open;                    /* frame_done is still due */
#if MUI_USE_SCAN
    bool scan;                          /* the video code asks for lines */
#endif
    uint8_t *buf[2];
    uint32_t buf_size;
    mui_display_t drv;
    mui_rect_t dirty[MUI_MAX_DIRTY];    /* collected for the next frame */
    mui_rect_t frame[MUI_MAX_DIRTY];    /* being drawn */
} d;

static volatile bool g_flushing, g_flush_failed;
static uint32_t g_flush_start;

void mui_display_flush_done(void) { g_flushing = false; }

void mui_display_flush_failed(void)
{
    g_flush_failed = true;      /* set first, so the waiter sees it */
    g_flushing = false;
}

bool mui_display_busy(void) { return g_flushing; }
bool mui_display_shared_bus(void) { return d.drv.shared_bus; }
int16_t mui_display_width(void) { return d.drv.width; }
int16_t mui_display_height(void) { return d.drv.height; }

/* Waits for the current transfer. Gives up after the driver's timeout, and
 * reports a failed or timed out transfer to the error handler. */
void mui_display_wait(void)
{
    while (g_flushing) {
        if (mui_timed_out(g_flush_start, d.drv.timeout_ms)) {
            if (d.drv.abort) d.drv.abort(d.drv.ctx);
            g_flushing = false;
            mui_report(MUI_ERR_DISPLAY_TIMEOUT);
            break;
        }
        if (d.drv.idle) d.drv.idle(d.drv.ctx);
    }
    if (g_flush_failed) {
        g_flush_failed = false;
        mui_report(MUI_ERR_DISPLAY_FAILED);
    }
}

bool mui_init(const mui_display_t *display)
{
    mui_deinit();
    if (!display || display->width <= 0 || display->height <= 0) return false;
    if (!display->framebuffer && (!display->flush || !display->band_lines || display->band_lines < display->y_align)) return false;
    if (display->timeout_ms && !mui_has_clock()) return false;
    d.drv = *display;
    mui_image_work(display->work, display->work_size);
    if (display->x_align) d.x_mask = (uint8_t)(display->x_align - 1);
    if (display->y_align) d.y_mask = (uint8_t)(display->y_align - 1);
#if MUI_BPP < 8
    d.x_mask |= 8 / MUI_BPP - 1;        /* whole bytes */
#endif
    if (display->framebuffer) {
        d.buf[0] = d.buf[1] = display->framebuffer;
        d.buf_size = MUI_STRIDE(display->width) * (uint32_t)display->height;
    } else {
        d.buf_size = MUI_STRIDE(display->width) * display->band_lines;
        if (display->bands[0]) {
            d.buf[0] = display->bands[0];
            d.buf[1] = display->double_buffer ? display->bands[1] : d.buf[0];
        } else {
            d.owns_buffers = true;
            d.buf[0] = (uint8_t *)mui_malloc_as(MUI_MEM_DISPLAY, d.buf_size);
            d.buf[1] = display->double_buffer ? (uint8_t *)mui_malloc_as(MUI_MEM_DISPLAY, d.buf_size) : d.buf[0];
        }
    }
    if (!d.buf[0] || !d.buf[1] || !mui_screen()) {
        mui_deinit();
        return false;
    }
    mui_obj_set_size(mui_screen(), display->width, display->height);
    mui_invalidate_all();
    return true;
}

void mui_deinit(void)
{
#if MUI_USE_PAGES
    void (*const hook)(uint32_t, bool) = mui_rt_hook;
    mui_rt_hook = NULL;         /* the runtime sets it again when it starts again */
    if (hook) hook(0, true);
#endif
    mui_display_wait();
    mui_2d_sync();
    mui_image_work(NULL, 0);
#if MUI_USE_SCAN
    mui_scan_deinit();
    if (d.scan) mui_obj_delete(mui_screen());
#endif
    if (d.buf[0]) mui_obj_delete(mui_screen());
#if MUI_USE_ANIM
    mui_anim_reset();
#endif
    mui_storage_deinit();
    mui_font_cache_release();
    if (d.owns_buffers) {
        if (d.buf[1] != d.buf[0]) mui_free_as(MUI_MEM_DISPLAY, d.buf[1]);
        mui_free_as(MUI_MEM_DISPLAY, d.buf[0]);
    }
    memset(&d, 0, sizeof d);
}

#if MUI_USE_SCAN
void mui_display_scan(int16_t w, int16_t h)
{
    d.drv.width = w;
    d.drv.height = h;
    d.scan = true;
    mui_obj_set_size(mui_screen(), w, h);
}

void mui_display_forget_dirty(void) { d.ndirty = 0; }
#endif

/* ------------------------------------------------------------- invalidate */

static mui_rect_t rect_union(mui_rect_t a, mui_rect_t b)
{
    int x0 = mui_min16(a.x, b.x), y0 = mui_min16(a.y, b.y);
    int x1 = mui_max16(a.x + a.w, b.x + b.w), y1 = mui_max16(a.y + a.h, b.y + b.h);
    return mui_rect(x0, y0, x1 - x0, y1 - y0);
}

void mui_invalidate(mui_rect_t r)
{
#if MUI_USE_SCAN
    if (mui_scan_unguarded()) mui_report(MUI_ERR_NOT_LOCKED);
#endif
    if (!mui_rect_intersect(&r, mui_rect(0, 0, d.drv.width, d.drv.height))) return;
    /* Grow the area to the display's window alignment. In 1-bit and 4-bit
     * builds this also keeps windows on byte boundaries. */
    {
        const int ax = d.x_mask, ay = d.y_mask;
        const int x0 = r.x & ~ax, y0 = r.y & ~ay;
        const int x1 = (r.x + r.w + ax) & ~ax, y1 = (r.y + r.h + ay) & ~ay;
        r.x = (int16_t)x0;
        r.y = (int16_t)y0;
        r.w = (int16_t)((x1 < d.drv.width ? x1 : d.drv.width) - x0);
        r.h = (int16_t)((y1 < d.drv.height ? y1 : d.drv.height) - y0);
    }
    for (int i = 0; ; ) {
        if (i < d.ndirty) {
            mui_rect_t overlap = r;
            if (!mui_rect_intersect(&overlap, d.dirty[i])) { i++; continue; }
        } else {
            if (d.ndirty < MUI_MAX_DIRTY) break;
            i--;                            /* the list is full: join the last one */
        }
        /* absorb it and start over, as the union may now touch others */
        r = rect_union(r, d.dirty[i]);
        d.dirty[i] = d.dirty[--d.ndirty];
        i = 0;
    }
    d.dirty[d.ndirty++] = r;
}

void mui_invalidate_all(void) { mui_invalidate(mui_rect(0, 0, d.drv.width, d.drv.height)); }

/* ---------------------------------------------------------------- refresh */

bool mui_refresh_step(void)
{
    if (!d.buf[0]) return false;

    /* a lost interrupt must not stall a loop that never blocks */
    if (g_flush_failed || (g_flushing && mui_timed_out(g_flush_start, d.drv.timeout_ms)))
        mui_display_wait();

    if (d.area >= d.nframe) {
        /* the last band has gone out: the frame is complete */
        if (d.frame_open && !g_flushing) {
            d.frame_open = false;
            if (d.drv.frame_done) d.drv.frame_done(d.drv.ctx);
        }
        /* start a new frame */
        mui_tree_layout();
        if (!d.ndirty) return g_flushing || d.frame_open;
        memcpy(d.frame, d.dirty, sizeof d.dirty);
        d.nframe = d.ndirty;
        d.ndirty = 0;
        d.area = 0;
        d.line = 0;
        d.frame_open = true;
#if MUI_USE_IMG_RLE && !MUI_USE_SCAN
        mui_rle_forget();               /* the images may have changed */
#endif
        if (d.drv.frame_start) d.drv.frame_start(d.drv.ctx);
    }

    if (d.drv.framebuffer) {
        /* direct mode: draw the whole area into the framebuffer */
        mui_rect_t a = d.frame[d.area++];
        mui_canvas_t c;
        c.surf.pixels = d.buf[0];
        c.surf.stride = MUI_STRIDE(d.drv.width);
        c.surf.w = d.drv.width;
        c.surf.h = d.drv.height;
        c.ox = c.oy = 0;
        c.clip = a;
        mui_tree_draw(&c);
        mui_2d_sync();
        return true;
    }

    /* With one buffer, the next band can't be drawn while this one is being sent. */
    if (g_flushing && (!d.drv.double_buffer || d.drv.shared_bus)) return true;

    mui_rect_t a = d.frame[d.area];
    uint32_t stride = MUI_STRIDE(a.w);
    int lines = (int)(d.buf_size / stride);
    if (lines > a.h - d.line) lines = a.h - d.line;
    /* every band but the last must keep the window alignment */
    if (lines < a.h - d.line && lines > d.y_mask) lines &= ~(int)d.y_mask;

    mui_canvas_t c;
    c.surf.pixels = d.buf[d.next_buf];
    c.surf.stride = stride;
    c.surf.w = a.w;
    c.surf.h = (int16_t)lines;
    c.ox = a.x;
    c.oy = (int16_t)(a.y + d.line);
    c.clip = mui_rect(c.ox, c.oy, a.w, lines);

    mui_tree_draw(&c);
    mui_2d_sync();

    mui_display_wait();     /* double buffering: previous band must be gone */
    g_flush_start = mui_now();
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

void mui_refresh(void)
{
    while (mui_refresh_step()) {
        /* sleep only when there is nothing left to draw ahead of the transfer */
        if (!d.drv.double_buffer || d.drv.shared_bus || d.area >= d.nframe)
            mui_display_wait();
    }
}
