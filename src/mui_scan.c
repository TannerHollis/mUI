/* Drawing lines on request, for video output that keeps no framebuffer. */
#include "mui_internal.h"

#if MUI_CFG_SCAN

/* Each side sets its own flag, and then looks at the other one. A full memory
 * barrier in between means that they can't both miss each other. */
#ifndef MUI_CFG_SCAN_BARRIER
#if defined(__GNUC__) || defined(__clang__)
#define MUI_CFG_SCAN_BARRIER() __sync_synchronize()
#elif defined(_MSC_VER) && defined(_M_X64)
#include <intrin.h>
#define MUI_CFG_SCAN_BARRIER() __faststorefence()
#else
#error "Define MUI_CFG_SCAN_BARRIER() as a full memory barrier for your compiler"
#endif
#endif

static volatile bool g_app, g_video;    /* who has the objects */
static bool g_on, g_drawing;
static uint8_t *g_work;                 /* what drawing allocates from */
static uint32_t g_work_size, g_work_used;

bool mui_scan_init(const mui_scan_t *scan)
{
    mui_deinit();
    if (!scan || scan->width <= 0 || scan->height <= 0) return false;
    uintptr_t start = ((uintptr_t)scan->work + 7u) & ~(uintptr_t)7u;
    uint32_t skip = (uint32_t)(start - (uintptr_t)scan->work);
    g_work = (uint8_t *)start;
    g_work_size = scan->work && scan->work_size > skip ? scan->work_size - skip : 0;
    g_video = false;
    g_app = true;                       /* until the first mui_scan_unlock() */
    g_on = true;
    mui_display_scan(scan->width, scan->height);
    return true;
}

void mui_scan_deinit(void) { g_on = g_app = g_video = false; }
bool mui_scan_unguarded(void) { return g_on && !g_app; }

bool mui_scan_lock(void)
{
    if (g_app) return true;
    g_app = true;
    MUI_CFG_SCAN_BARRIER();
    if (g_video) {
        g_app = false;
        return false;
    }
    MUI_CFG_SCAN_BARRIER();
    return true;
}

void mui_scan_unlock(void)
{
    if (!g_app) return;
    mui_tree_layout();
    mui_display_forget_dirty();         /* every line is drawn anyway */
    MUI_CFG_SCAN_BARRIER();
    g_app = false;
}

bool mui_scan_begin(void)
{
    if (!g_on) return false;
    if (g_video) return true;
    g_video = true;
    MUI_CFG_SCAN_BARRIER();
    if (g_app) {
        g_video = false;
        return false;
    }
    MUI_CFG_SCAN_BARRIER();
#if MUI_CFG_IMG_RLE
    mui_rle_forget();                   /* the images may have changed */
#endif
    return true;
}

bool mui_scan_lines(int16_t y, int16_t count, void *pixels)
{
    int16_t w = mui_display_width(), h = mui_display_height();
    if (!g_video || !pixels || y < 0 || count <= 0 || y >= h || count > h - y) return false;
    mui_canvas_t c;
    c.surf.pixels = (uint8_t *)pixels;
    c.surf.stride = MUI_STRIDE(w);
    c.surf.w = w;
    c.surf.h = count;
    c.ox = 0;
    c.oy = y;
    c.clip = mui_rect(0, y, w, count);
    g_work_used = 0;
    g_drawing = true;
    mui_tree_draw(&c);
    mui_2d_sync();
    g_drawing = false;
    return true;
}

void mui_scan_end(void)
{
    MUI_CFG_SCAN_BARRIER();
    g_video = false;
}

/* While lines are drawn, memory comes from the work buffer, and never from the
 * allocator of the application, which may be busy in another context. */
bool mui_scan_drawing(void) { return g_drawing; }

void *mui_scan_alloc(size_t n)
{
    uint32_t size = ((uint32_t)n + 7u) & ~7u;
    if (n > g_work_size || size > g_work_size - g_work_used) return NULL;
    void *p = g_work + g_work_used;
    g_work_used += size;
    return p;
}

/* Drawing frees in the opposite order of its allocations. */
void mui_scan_free(void *p) { g_work_used = (uint32_t)((uint8_t *)p - g_work); }

#else
typedef int mui_unused_t;
#endif
