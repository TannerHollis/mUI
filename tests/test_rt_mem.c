/* SPDX-License-Identifier: Apache-2.0 */
/* The memory of each feature, built once for each profile and for mixes that
 * send the library's kinds to different places. Each build compiles its own
 * `rt/src/mui_rt_mem.c` with the `MUI_RT_MEM_*` macros, in place of the
 * library's. The firmware's allocator here counts its blocks, so the test sees
 * which features took memory from it.
 *
 * - The display's bands and the image rows are in the runtime's blocks when
 *   static, and from the allocator otherwise. The storage buffer: the same.
 * - The screen: pages load and unload with all memory back; a script that
 *   writes text a thousand times doesn't run a static screen out; a screen that
 *   doesn't fit fails with `MUI_RT_E_MEMORY`, gives back everything, and the
 *   next one loads.
 * - With no allocator, a build that needs one reports `MUI_ERR_NO_HEAP`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt.h>
#include "load_text.h"

extern const uint8_t test_font[];
static const mui_font_t font_mem = MUI_FONT_MEM(test_font);
static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define W 160
#define H 120

static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    mui_display_flush_done();
}

/* The firmware's allocator: it counts its blocks, and can fail */
static int g_blocks;                    /* out now */
static int g_left = -1;                 /* allocations before one fails, or -1 */
static void *my_alloc(size_t n, void *c)
{
    CHECK(c == &g_blocks);
    if (g_left == 0) return NULL;
    if (g_left > 0) g_left--;
    void *p = malloc(n);
    if (p) g_blocks++;
    return p;
}
static void my_free(void *p, void *c)
{
    (void)c;
    g_blocks--;
    free(p);
}

static int g_error = -1;
static void on_error(mui_error_t e, void *u) { (void)u; g_error = (int)e; }

static void on_ok(mui_obj_t *o, mui_event_t ev, void *u) { (void)o; (void)ev; (void)u; }
static const mui_rt_handler_entry_t handlers[] = { { "on_ok", on_ok } };
static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_button,
                                            &mui_rt_tag_listbox, &mui_rt_tag_textfield };

static const char screen[] = "<mui><label id=\"a\">one</label><button onclick=\"on_ok\">two</button>"
                             "<listbox items=\"x|y|z\"/><textfield capacity=\"40\" text=\"hi\"/></mui>";
/* larger than the screen block: four text fields of 4,095 bytes */
static const char big[] = "<mui><textfield capacity=\"4095\"/><textfield capacity=\"4095\"/>"
                          "<textfield capacity=\"4095\"/><textfield capacity=\"4095\"/></mui>";

static void storage_read(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx; (void)addr;
    memset(dst, 0, len);
    mui_storage_read_done();
}

static mui_display_t g_display;

static bool start(void)
{
    memset(&g_display, 0, sizeof g_display);
    g_display.width = W; g_display.height = H; g_display.band_lines = 4; g_display.double_buffer = true;
    g_display.flush = flush;
    if (!mui_rt_mem_setup(&g_display)) return false;
    CHECK(mui_init(&g_display));
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_set_handlers(handlers, 1);
    mui_style()->font = &font_mem;
    return true;
}

/* Where the display, the image rows, and the storage buffer are */
static void blocks(void)
{
    const int before = g_blocks;
#if MUI_RT_MEM_DISPLAY
    CHECK(g_display.bands[0] == NULL);  /* the library allocates them */
#else
    CHECK(g_display.bands[0] && g_display.bands[1] == g_display.bands[0] + MUI_STRIDE(W) * 4);
#endif
#if MUI_RT_MEM_IMAGE
    CHECK(g_display.work == NULL);      /* rows from the allocator while an image draws */
#else
    CHECK(g_display.work && g_display.work_size >= MUI_RT_MEM_IMAGE_SIZE);
#endif
    static mui_storage_t drv;
    drv.read_async = storage_read;
    CHECK(mui_rt_storage_init(&drv));
    CHECK(g_blocks == before + MUI_RT_MEM_STORAGE);
}

static void cycle(void)
{
    mui_rt_error_t err;
    const int base = g_blocks;
    for (int i = 0; i < 20; i++) {
        mui_rt_doc_t *d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
        CHECK(d != NULL);
        if (!d) return;
        if (i == 0) {                   /* text that a script writes: the old text is freed each time */
            mui_obj_t *a = mui_rt_find(d, "a");
            char text[24];
            for (int k = 0; k < 1000; k++) {
                snprintf(text, sizeof text, "count %d", k);
                mui_label_set_text(a, text);
            }
        }
        mui_rt_unload(d);
        mui_refresh();
    }
    CHECK(mui_rt_mem_peak() > 0);
    CHECK(g_blocks == base);            /* all of it back */
}

static void runs_out(void)
{
    mui_rt_error_t err;
    const int base = g_blocks;
#if MUI_RT_MEM_SCREEN
    g_left = 6;                         /* the allocator fails halfway through the screen */
    CHECK(!load_text(mui_screen(), screen, sizeof screen - 1, &err) && err.status == MUI_RT_E_MEMORY);
    g_left = -1;
#else
    CHECK(!load_text(mui_screen(), big, sizeof big - 1, &err) && err.status == MUI_RT_E_MEMORY);
#endif
    CHECK(g_blocks == base);            /* the failed load gave everything back */
    mui_rt_doc_t *d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
    CHECK(d != NULL);                   /* and the next one loads */
    mui_rt_unload(d);
}

int main(void)
{
    mui_set_error_handler(on_error, NULL);
#if MUI_RT_MEM_ANY_ALLOC && !MUI_CFG_STDLIB_ALLOC
    CHECK(!mui_rt_mem_setup(NULL) && g_error == MUI_ERR_NO_HEAP);   /* no allocator yet */
#endif
#if MUI_RT_MEM_ANY_ALLOC
    mui_rt_set_heap(my_alloc, my_free, &g_blocks);
#endif
    CHECK(start());
    blocks();
    cycle();
    runs_out();
    mui_deinit();
    CHECK(g_blocks == 0 || (printf("%d blocks left\n", g_blocks), 0));    /* the storage buffer too */
    if (failures) printf("%d failures\n", failures);
    else printf("screen %d, image %d, display %d, storage %d: all tests passed\n", MUI_RT_MEM_SCREEN,
                MUI_RT_MEM_IMAGE, MUI_RT_MEM_DISPLAY, MUI_RT_MEM_STORAGE);
    return failures != 0;
}
