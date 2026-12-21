/* SPDX-License-Identifier: Apache-2.0 */
/* The firmware of the size checks: a scripted screen from a bundle. Its size is the
 * cost of the library, the runtime, and the script engine on a Cortex-M0+, with the
 * features that the build leaves in. */
#include <mui/mui_rt.h>

#include "app.h"

#ifndef MUI_ARM_HEAP
#define MUI_ARM_HEAP 0          /* 1 gives the library an allocator, and 0 gives it buffers */
#endif

/* The memory for the library. The checks report `g_mui_*` apart from the RAM. */
#if MUI_ARM_HEAP
/* As an RTOS gives it: here the smallest, which takes from the end of a block and
 * frees only the last block */
static uint32_t g_mui_heap[2048];
static size_t g_heap_top;
static void *my_alloc(size_t n)
{
    n = (n + 3u) & ~(size_t)3u;
    if (n > sizeof g_mui_heap - g_heap_top) return NULL;
    g_heap_top += n;
    return (uint8_t *)g_mui_heap + g_heap_top - n;
}
static void my_free(void *p)
{
    if (p) g_heap_top = (size_t)((uint8_t *)p - (uint8_t *)g_mui_heap);
}
#else
static uint32_t g_mui_screen[512], g_mui_bands[MUI_BAND_BYTES(128, 8) / 4], g_mui_images[160];
#if MUI_USE_SCRIPTS
static uint32_t g_mui_script[16];
#endif
#endif

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

int main(void)
{
    const mui_config_t config = {
        .width = 128, .height = 64, .flush = flush,
#if MUI_ARM_HEAP
        .band_lines = 8, .alloc = my_alloc, .free = my_free,
#else
        .memory.screen = MUI_MEM(g_mui_screen),
        .memory.bands = MUI_MEM(g_mui_bands),
        .memory.images = MUI_MEM(g_mui_images),
#endif
    };
    mui_begin(&config);
#if MUI_USE_PAGES
    const mui_rt_app_t application = {
        .bundle = app, .start = "home",
#if MUI_USE_SCRIPTS && !MUI_ARM_HEAP
        .script = MUI_MEM(g_mui_script),
#endif
    };
    mui_rt_begin(&application);
#else       /* one screen, with no bundle */
    const mui_asset_t screen = MUI_ASSET_MEM(app + APP_SCREEN_AT);
    mui_rt_load_screen(mui_screen(), &screen, APP_SCREEN_SIZE, NULL);
#endif
    for (;;) {
        /* A touch panel, a wheel, and keys, so that the code that handles them is linked */
        static volatile int16_t x, y;
        static volatile bool down;
        mui_input_pointer(x, y, down);
#if MUI_USE_MULTITOUCH
        mui_input_pointer2(x, y, down);
#endif
        mui_input_wheel(x, y, 0);
        mui_input_key((uint32_t)x);
        mui_tick(1);
        mui_refresh();
    }
}
