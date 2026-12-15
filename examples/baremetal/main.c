/* A minimal port of mgui. Replace the three `port_` functions with your own. */
#include <mgui/mgui.h>

#define WIDTH 240
#define HEIGHT 240
#define BAND_LINES 8       /* The library allocates the band buffer. */

static uint8_t heap[8192];
static uint32_t heap_used;

/* With MG_CFG_STDLIB_ALLOC set to 0 you supply the allocator. This one never
 * frees, which is enough to show the idea. Use a real pool in your product. */
static void *port_alloc(size_t size, void *ctx)
{
    (void)ctx;
    size = (size + 3u) & ~3u;
    if (heap_used + size > sizeof heap) return 0;
    void *p = heap + heap_used;
    heap_used += (uint32_t)size;
    return p;
}
static void port_free(void *p, void *ctx) { (void)p; (void)ctx; }

/* Start a DMA transfer of one band. Call mg_display_flush_done() from its
 * completion interrupt. */
static void port_flush(void *ctx, const mg_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mg_display_flush_done();
}

static uint32_t port_ms(void) { return 0; /* read your tick counter */ }

int main(void)
{
    mg_display_t display = { 0 };
    mg_set_allocator(port_alloc, port_free, 0);
    mg_set_clock(port_ms);
    display.width = WIDTH;
    display.height = HEIGHT;
    display.band_lines = BAND_LINES;
    display.flush = port_flush;
    if (!mg_init(&display)) return 1;

    mg_label_create(mg_screen(), "Hello");
    for (;;) mg_refresh_step();
}
