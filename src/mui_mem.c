/* SPDX-License-Identifier: Apache-2.0 */
/* Start-up, and where memory comes from. `mui_begin()` takes one structure. A
 * buffer in its `memory` is used for its purpose only, and what isn't there comes
 * from the program's `alloc`.
 *
 * The screen's buffer is a free list: blocks in address order, each with a header
 * word that holds its size and, in bit 0, whether it is in use. An allocation
 * takes the first free block that fits, and joins the free blocks after it on the
 * way, so freed memory merges again. Screen memory from `alloc` has the header
 * too, so that `mui_mem_peak()` counts in both cases. */
#include "mui_internal.h"

#define ALIGN (sizeof(void *) > 4u ? 8u : 4u)      /* a block's header, and the alignment of what it holds */
#define USED ((size_t)1u)

static struct {
    void *(*alloc)(size_t);
    void (*free)(void *);
    uint8_t *base, *end;                            /* the screen's buffer, or NULL */
    size_t used, peak;
} m;

static size_t *head(uint8_t *p) { return (size_t *)(void *)p; }

/* The first free block with `need` bytes, split if much is left over */
static uint8_t *block_take(size_t need)
{
    for (uint8_t *p = m.base; p < m.end; p += *head(p) & ~USED) {
        if (*head(p) & USED) continue;
        while (p + *head(p) < m.end && !(*head(p + *head(p)) & USED)) *head(p) += *head(p + *head(p));
        const size_t have = *head(p);
        if (have < need) continue;
        if (have - need >= 2u * ALIGN) {
            *head(p + need) = have - need;
            *head(p) = need;
        }
        return p;
    }
    return NULL;
}

static void *take(size_t n, uint8_t kind, void *ctx)
{
    (void)ctx;
    if (kind != MUI_MEM_SCREEN) return m.alloc ? m.alloc(n) : NULL;
    if (n > (size_t)-1 - 2u * ALIGN) return NULL;
    const size_t need = ALIGN + ((n + ALIGN - 1u) & ~(size_t)(ALIGN - 1u));
    uint8_t *p;
    if (m.base) p = block_take(need);
    else if ((p = m.alloc ? (uint8_t *)m.alloc(need) : NULL) != NULL) *head(p) = need;
    if (!p) return NULL;
    m.used += *head(p);
    if (m.used > m.peak) m.peak = m.used;
    *head(p) |= USED;
    return p + ALIGN;
}

static void give(void *ptr, uint8_t kind, void *ctx)
{
    uint8_t *p = (uint8_t *)ptr;
    (void)ctx;
    if (kind == MUI_MEM_SCREEN) {
        p -= ALIGN;
        if (!(*head(p) & USED)) return;
        *head(p) &= ~USED;
        m.used -= *head(p);
        if (m.base) return;
    }
    if (m.free) m.free(p);
}

size_t mui_mem_used(void) { return m.used; }
size_t mui_mem_peak(void) { return m.peak; }

/* The driver is copied from the start of the configuration, which has the same
 * members in the same places. */
#define DRIVER_BYTES offsetof(mui_display_t, bands)
#define SAME(member) (offsetof(mui_config_t, member) == offsetof(mui_display_t, member))
typedef char same_layout[SAME(width) && SAME(height) && SAME(band_lines) && SAME(double_buffer) && SAME(shared_bus) &&
                         SAME(flush) && SAME(idle) && SAME(abort) && SAME(ctx) && SAME(timeout_ms) && SAME(x_align) &&
                         SAME(y_align) && SAME(frame_start) && SAME(frame_done) && SAME(framebuffer) ? 1 : -1];

/* Starts the display. Returns the error to report, or -1 for one that is
 * already reported or that isn't about memory, or `STARTED`. */
#define STARTED (-2)
static int start(const mui_config_t *c)
{
    uint32_t size = c->memory.screen.size;
    memset(&m, 0, sizeof m);
    m.alloc = c->alloc;
    m.free = c->free;
    if (c->memory.screen.ptr) {
        m.base = (uint8_t *)mui_align(c->memory.screen.ptr, &size);
        if (!m.base) return MUI_ERR_NO_MEMORY;
        size &= ~7u;
        m.end = m.base + size;
        *head(m.base) = size;                       /* one free block */
    } else if (!m.alloc) return MUI_ERR_NO_HEAP;
    mui_set_allocator(take, give, NULL);

#if MUI_USE_SCAN
    if (c->video) {
        mui_scan_t s;
        s.width = c->width; s.height = c->height;
        s.work = c->memory.images.ptr; s.work_size = c->memory.images.size;
        if (!mui_scan_init(&s)) return -1;
    } else
#endif
    {
        mui_display_t d;
        if (c->width <= 0) return -1;
        memset(&d, 0, sizeof d);
        memcpy(&d, c, DRIVER_BYTES);
        d.work = c->memory.images.ptr; d.work_size = c->memory.images.size;
        if (c->memory.bands.ptr) {
            /* As many lines as fit, in one buffer or in two */
            uint32_t each = c->memory.bands.size, lines = 0;
            d.bands[0] = (uint8_t *)mui_align(c->memory.bands.ptr, &each);
            if (!d.bands[0]) return MUI_ERR_NO_MEMORY;
            if (d.double_buffer) each = each / 2u & ~7u;
            while ((int32_t)lines < d.height && (lines + 1u) * MUI_STRIDE(d.width) <= each) lines++;
            if (!lines || lines < d.y_align) return MUI_ERR_NO_MEMORY;
            d.band_lines = (uint16_t)lines;
            d.bands[1] = d.bands[0] + each;
        } else if (!m.alloc && !d.framebuffer) return MUI_ERR_NO_HEAP;
        if (!d.band_lines) d.band_lines = 16;
        if (!mui_init(&d)) return -1;
    }

    if (c->font) mui_style()->font = c->font;
    if (c->storage) {
        const mui_mem_t *s = &c->memory.storage;
        if (!s->ptr && !m.alloc) return MUI_ERR_NO_HEAP;
        if (!mui_storage_init(c->storage, s->ptr, s->ptr ? s->size : 512u)) return -1;
    }
#if MUI_USE_FONT_CACHE
    if (!mui_font_cache_init(c->memory.font_cache.ptr, c->memory.font_cache.size)) return MUI_ERR_NO_MEMORY;
#endif
    return STARTED;
}

bool mui_begin(const mui_config_t *config)
{
    mui_deinit();                                   /* with the memory of the last start */
    if (!config) return false;
    mui_set_error_handler(config->error, config->error_user);
    mui_set_clock(config->clock);
    const int error = start(config);
    if (error == STARTED) return true;
    mui_deinit();
    if (error >= 0) mui_report((mui_error_t)error);
    return false;
}
