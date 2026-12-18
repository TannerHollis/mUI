/* The runtime's memory in the mode that `MUI_RT_MEM` chooses, built once for each:
 * a screen takes memory and gives all of it back when it unloads, a failure in
 * the middle of a load fails it with `MUI_RT_E_MEMORY` and gives back everything,
 * and `mui_rt_mem_usage()` counts. The target compiles its own
 * `rt/src/mui_rt_mem.c` with the mode, in place of the library's. */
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

static void on_ok(mui_obj_t *o, mui_event_t ev, void *u) { (void)o; (void)ev; (void)u; }
static const mui_rt_handler_entry_t handlers[] = { { "on_ok", on_ok } };
static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_button,
                                            &mui_rt_tag_listbox, &mui_rt_tag_textfield };

static void start(void)
{
    mui_display_t d = { 0 };
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    CHECK(mui_init(&d));
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_set_handlers(handlers, 1);
    mui_style()->font = &font_mem;
}

static const char screen[] = "<mui><label id=\"a\">one</label><button onclick=\"on_ok\">two</button>"
                             "<listbox items=\"x|y|z\"/><textfield capacity=\"40\" text=\"hi\"/></mui>";

/* Loads and unloads the screen, and returns the peak, after checking that the
 * memory goes back to `base` each time */
static size_t cycle(size_t base)
{
    mui_rt_error_t err;
    size_t used, peak;
    mui_rt_doc_t *d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
    CHECK(d != NULL);
    mui_rt_mem_usage(&used, &peak);
    CHECK(used > base && peak >= used);
    mui_rt_unload(d);
    mui_refresh();
    mui_rt_mem_usage(&used, NULL);
    CHECK(used == base);
    for (int i = 0; i < 50; i++) {      /* freed blocks merge, so the memory never runs out */
        d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
        CHECK(d != NULL);
        mui_rt_unload(d);
    }
    mui_rt_mem_usage(&used, NULL);
    CHECK(used == base);
    return peak;
}

/* A load that runs out fails cleanly */
static void runs_out(const char *text, size_t len, size_t base)
{
    mui_rt_error_t err;
    size_t used;
    CHECK(!load_text(mui_screen(), text, len, &err) && err.status == MUI_RT_E_MEMORY);
    mui_rt_mem_usage(&used, NULL);
    CHECK(used == base);                /* the failed load gave everything back */
}

#if MUI_RT_MEM == MUI_RT_MEM_STATIC

static void test_mode(void)
{
    /* larger than the arena: four text fields of 4,095 bytes */
    static const char big[] = "<mui><textfield capacity=\"4095\"/><textfield capacity=\"4095\"/>"
                              "<textfield capacity=\"4095\"/><textfield capacity=\"4095\"/></mui>";
    size_t base, used;
    mui_rt_set_arena();
    start();
    mui_rt_mem_usage(&base, NULL);
    CHECK(base > 0);                    /* the display's band */
    cycle(base);
    runs_out(big, sizeof big - 1, base);
    cycle(base);                        /* and works again */
    mui_deinit();
    mui_rt_mem_usage(&used, NULL);
    CHECK(used == 0);
}

#elif MUI_RT_MEM == MUI_RT_MEM_POOL

static void test_mode(void)
{
    static uint64_t memory[8192];       /* 64 KB */
    size_t base, used, peak;
    CHECK(!mui_rt_set_pool(memory, 8));
    CHECK(mui_rt_set_pool((uint8_t *)memory + 1, sizeof memory - 1));  /* it aligns the start */
    start();
    mui_rt_mem_usage(&base, NULL);
    CHECK(base > 0);                    /* the display's band */
    peak = cycle(base);
    mui_deinit();
    mui_rt_mem_usage(&used, NULL);
    CHECK(used == 0);
    /* a pool with room for the display and half the screen */
    CHECK(mui_rt_set_pool(memory, base + (peak - base) / 2));
    start();
    runs_out(screen, sizeof screen - 1, base);
    mui_deinit();
}

#else

/* Your functions: they see each size with the runtime's header, and the
 * runtime counts what was asked for */
static size_t g_asked;                  /* the bytes that the runtime asked of the functions below, now */
static int g_blocks;                    /* the blocks out now */
static int g_left = -1;                 /* the allocations before one fails, or -1 */

static void *my_alloc(size_t n, void *c)
{
    CHECK(c == &g_asked);
    if (g_left == 0) return NULL;
    if (g_left > 0) g_left--;
    size_t *p = (size_t *)malloc(sizeof(size_t) * 2 + n);
    if (!p) return NULL;
    p[0] = n;
    g_asked += n;
    g_blocks++;
    return p + 2;
}

static void my_free(void *ptr, void *c)
{
    (void)c;
    size_t *p = (size_t *)ptr - 2;
    g_asked -= p[0];
    g_blocks--;
    free(p);
}

static void test_mode(void)
{
    mui_rt_error_t err;
    size_t base, used;
    mui_rt_set_heap(my_alloc, my_free, &g_asked);
    start();
    mui_rt_mem_usage(&base, NULL);
    const int blocks = g_blocks;
    CHECK(base > 0 && g_asked == base + (size_t)blocks * sizeof(void *));  /* a header a block */
    mui_rt_doc_t *d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
    CHECK(d != NULL);
    mui_rt_mem_usage(&used, NULL);
    const int screen_blocks = g_blocks - blocks;
    CHECK(used > base && g_asked == used + (size_t)g_blocks * sizeof(void *));
    mui_rt_unload(d);
    mui_refresh();
    cycle(base);
    CHECK(g_blocks == blocks);
    g_left = screen_blocks / 2;         /* the heap runs out halfway through the screen */
    runs_out(screen, sizeof screen - 1, base);
    g_left = -1;
    CHECK(g_blocks == blocks);
    mui_deinit();
    mui_rt_mem_usage(&used, NULL);
    CHECK(used == 0 && g_blocks == 0 && g_asked == 0);

    /* malloc() and free() */
    mui_rt_set_heap(mui_rt_malloc, mui_rt_free, NULL);
    start();
    mui_rt_mem_usage(&base, NULL);
    CHECK(base > 0);
    cycle(base);
    mui_deinit();
}

#endif

int main(void)
{
    test_mode();
    if (failures) printf("%d failures in mode %d\n", failures, MUI_RT_MEM);
    else printf("mode %d: all tests passed\n", MUI_RT_MEM);
    return failures != 0;
}
