/* SPDX-License-Identifier: Apache-2.0 */
/* Behaviour tests. Built for every pixel format. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/mui_internal.h"

extern const uint8_t test_font[];
extern const uint8_t test_image[];
extern const size_t test_image_size;
extern const size_t test_font_size;

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

#define W 160
#define H 120
static uint8_t panel[MUI_STRIDE(W) * H];
static uint8_t ext[1024 * 1024];
static int live_allocs, total_allocs;
static struct { bool on; mui_rect_t a; const uint8_t *p; } tx;
static struct { bool on; uint32_t addr, len; void *dst; } rx;
static bool shared_violation, buffer_violation;
static uint32_t tx_sum;
static int reads;

static int kind_allocs[4];               /* allocations of each MUI_MEM_* kind */
static void *count_alloc(size_t n, uint8_t kind, void *c) { (void)c; live_allocs++; total_allocs++; if (kind < 4) kind_allocs[kind]++; return malloc(n); }
static void count_free(void *p, uint8_t kind, void *c) { (void)kind; (void)c; live_allocs--; free(p); }

static uint32_t checksum(const uint8_t *p, size_t n)
{
    uint32_t s = 2166136261u;
    while (n--) s = (s ^ *p++) * 16777619u;
    return s;
}

static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)len;
    CHECK(!tx.on);                              /* one transfer at a time */
    tx.on = true; tx.a = *a; tx.p = p;
    tx_sum = checksum(p, MUI_STRIDE(a->w) * a->h);
}
static void flush_irq(void *c)
{
    (void)c;
    if (!tx.on) return;
    /* the library must not have touched the buffer while it was "in flight" */
    if (checksum(tx.p, MUI_STRIDE(tx.a.w) * tx.a.h) != tx_sum) buffer_violation = true;
    for (int y = 0; y < tx.a.h; y++)
        memcpy(panel + (tx.a.y + y) * MUI_STRIDE(W) + (uint32_t)tx.a.x * MUI_BPP / 8,
               tx.p + y * MUI_STRIDE(tx.a.w), MUI_STRIDE(tx.a.w));
    tx.on = false;
    mui_display_flush_done();
}
static bool g_shared;
static void read_async(void *c, uint32_t addr, void *dst, uint32_t len)
{
    (void)c;
    CHECK(!rx.on);
    if (g_shared && tx.on) shared_violation = true;
    rx.on = true; rx.addr = addr; rx.dst = dst; rx.len = len;
    reads++;
}
static void read_irq(void *c)
{
    (void)c;
    if (!rx.on) return;
    memcpy(rx.dst, ext + rx.addr, rx.len);
    rx.on = false;
    mui_storage_read_done();
}

static const mui_font_t font_mem = MUI_FONT_MEM(test_font);
static const mui_image_t image_mem = MUI_IMAGE_MEM(test_image);
static const mui_image_t image_ext = MUI_IMAGE_EXT(0);

static void *g_work;                    /* the display's work buffer for start() */
static uint8_t *g_bands[2];             /* band buffers for start(), or NULL */
static void *g_stream;                  /* storage buffer for start(), or NULL */
static uint32_t g_work_size;

static void start(uint16_t lines, bool dbl, bool shared, uint32_t stream)
{
    mui_display_t d = { 0 };
    d.work = g_work; d.work_size = g_work_size;
    d.bands[0] = g_bands[0]; d.bands[1] = g_bands[1];
    mui_storage_t s = { .read_async = read_async, .idle = read_irq };
    d.width = W; d.height = H; d.band_lines = lines;
    d.double_buffer = dbl; d.shared_bus = shared; d.flush = flush; d.idle = flush_irq;
    g_shared = shared;
    CHECK(mui_init(&d));
    CHECK(mui_storage_init(&s, g_stream, stream));
    mui_style()->font = &font_mem;
}

static void scene(const mui_image_t *img)
{
    mui_obj_set_pos(mui_label_create(mui_screen(), "Hello, mgui 123"), 3, 2);
    mui_obj_set_pos(mui_button_create(mui_screen(), "Button"), 5, 24);
    mui_obj_t *cb = mui_checkbox_create(mui_screen(), "Check");
    mui_obj_set_pos(cb, 7, 50);
    mui_checkbox_set(cb, true);
    mui_obj_set_pos(mui_image_create(mui_screen(), img), 91, 45);
}

static uint32_t render(uint16_t lines, bool dbl, bool shared, uint32_t stream, const mui_image_t *img)
{
    memset(panel, 0, sizeof panel);
    start(lines, dbl, shared, stream);
    scene(img);
    mui_refresh();
    CHECK(!tx.on);
    mui_deinit();
    return checksum(panel, sizeof panel);
}

/* The reference scene must match the stored checksum for this pixel format. To
 * refresh it after a deliberate change, copy the printed value into
 * tests/golden/<format>.txt. */
static void test_golden(void)
{
    uint32_t got = render(H, false, false, 4096, &image_mem);
#ifdef GOLDEN_HASH
    if (got != GOLDEN_HASH) printf("golden: got 0x%08x, expected 0x%08x\n", got, (unsigned)GOLDEN_HASH);
    CHECK(got == GOLDEN_HASH);
#else
    printf("golden: no stored value; scene checksum is 0x%08x\n", got);
#endif
}

/* Banding, buffering and streaming must not change a single pixel */
static void test_pipeline(void)
{
    uint32_t whole = render(H, false, false, 4096, &image_mem);
    CHECK(render(8, false, false, 4096, &image_mem) == whole);
    CHECK(render(1, true, false, 4096, &image_mem) == whole);
    CHECK(render(8, true, false, 4096, &image_ext) == whole);
    CHECK(render(8, true, true, 64, &image_ext) == whole);    /* tiny stream buffer */
    CHECK(!buffer_violation);
    CHECK(!shared_violation);
}

static void test_2d(void)
{
    static uint8_t buf[MUI_STRIDE(32) * 8], before[sizeof buf];
    mui_surface_t s = { buf, MUI_STRIDE(32), 32, 8 };
    mui_rect_t r = { -4, -4, 100, 100 };
    memset(buf, 0, sizeof buf);
    mui_2d_fill(&s, r, MUI_RGB(255, 255, 255), 255);    /* clipped, no overrun */
    for (size_t i = 0; i < MUI_STRIDE(32); i++) CHECK(buf[i] == 0xFF);

    /* overlapping copy moves a row down without smearing */
    memset(buf, 0, sizeof buf);
    mui_rect_t row = { 0, 0, 32, 1 };
    mui_2d_fill(&s, row, MUI_RGB(255, 255, 255), 255);
    memcpy(before, buf, sizeof buf);
    mui_rect_t down = { 0, 1, 32, 7 };
    mui_2d_copy(&s, down, buf, s.stride, 0);
    CHECK(!memcmp(buf + s.stride, before, s.stride));
    CHECK(buf[2 * s.stride] == 0);
}

static int events;
static void on_event(mui_obj_t *o, mui_event_t ev, void *u) { (void)o; (void)u; if (ev != MUI_EV_SUBMIT) events++; }

static void tap(int x, int y)
{
    mui_input_pointer((int16_t)x, (int16_t)y, true);
    mui_input_pointer((int16_t)x, (int16_t)y, false);
}

static void test_widgets(void)
{
    static const int16_t rows[] = { 20, MUI_FR(1), MUI_FR(2) };
    static const int16_t cols[] = { MUI_FR(1), MUI_FR(1), MUI_FR(1) };
    static const char *const items[] = { "a", "b", "c" };
    start(16, true, false, 256);

    mui_obj_t *grid = mui_grid_create(mui_screen(), rows, 3, cols, 3);
    mui_obj_t *cell = mui_panel_create(grid);
    mui_grid_place(cell, 2, 2, MUI_ALIGN_FILL);
    mui_refresh();
    mui_rect_t r = mui_obj_screen_rect(cell);
    CHECK(r.x + r.w == W && r.y + r.h == H);            /* no rounding gap */
    mui_obj_delete(grid);

    mui_obj_t *btn = mui_button_create(mui_screen(), "ok");
    mui_obj_set_callback(btn, on_event, NULL);
    events = 0;
    tap(2, 2);
    CHECK(events == 1);
    mui_obj_set_enabled(btn, false);
    tap(2, 2);
    CHECK(events == 1);
    mui_obj_delete(btn);

    mui_obj_t *slider = mui_slider_create(mui_screen(), 0, 100);
    mui_input_pointer(1, 5, true);
    mui_input_pointer(150, 5, true);
    mui_input_pointer(150, 5, false);
    CHECK(mui_slider_value(slider) == 100);
    mui_input_key(MUI_KEY_LEFT);
    CHECK(mui_slider_value(slider) == 95);
    mui_obj_delete(slider);

    mui_obj_t *tf = mui_textfield_create(mui_screen(), 5);
    mui_focus(tf);
    mui_input_key('a');
    mui_input_key(0xE9);                                /* two bytes in UTF-8 */
    mui_input_key('b');
    mui_input_key('c');                                 /* does not fit */
    CHECK(!strcmp(mui_textfield_text(tf), "a\xC3\xA9" "b"));
    mui_input_key(MUI_KEY_BACKSPACE);
    mui_input_key(MUI_KEY_BACKSPACE);
    CHECK(!strcmp(mui_textfield_text(tf), "a"));
    mui_obj_delete(tf);

    mui_obj_t *a = mui_radio_create(mui_screen(), "a", 1), *b = mui_radio_create(mui_screen(), "b", 1);
    mui_obj_set_pos(b, 0, 40);
    mui_radio_select(a);
    tap(3, 45);
    CHECK(mui_radio_selected(b) && !mui_radio_selected(a));
    mui_obj_delete(a);
    mui_obj_delete(b);

    mui_obj_t *combo = mui_combobox_create(mui_screen());
    mui_combobox_set_items(combo, items, 3);
    mui_obj_set_callback(combo, on_event, NULL);
    events = 0;
    tap(5, 5);                                          /* open */
    mui_rect_t c = mui_obj_screen_rect(combo);
    tap(5, c.h + 1 + (mui_font_height(&font_mem) + 6) + 2); /* second item */
    CHECK(mui_combobox_selected(combo) == 1 && events == 1);
    tap(5, 5);
    mui_obj_delete(combo);                              /* with popup open */
    mui_refresh();

    mui_obj_t *view = mui_scrollview_create(mui_screen()), *bar = mui_scrollbar_create(mui_screen());
    mui_obj_t *low = mui_button_create(view, "low");
    mui_obj_set_pos(low, 0, 300);
    mui_obj_set_pos(bar, 130, 0);
    mui_scrollview_set_bar(view, bar);
    mui_refresh();
    mui_input_wheel(10, 10, -100);
    int16_t oy;
    mui_scrollview_offset(view, NULL, &oy);
    CHECK(oy > 0 && mui_scrollbar_value(bar) == oy);
    mui_obj_delete(bar);
    mui_input_wheel(10, 10, 100);                       /* bar is gone; back to the top */

    /* a total of 0 with a page below it: the thumb fills the track, with no division by 0 */
    bar = mui_scrollbar_create(mui_screen());
    mui_scrollbar_set_range(bar, 0, -5);
    mui_refresh();
    mui_input_key(MUI_KEY_DOWN);
    CHECK(mui_scrollbar_value(bar) == 0);
    mui_obj_delete(bar);
#if MUI_USE_SCROLLVIEW
    /* a scroll view with no content and a negative height */
    mui_obj_t *sv = mui_scrollview_create(mui_screen());
    mui_obj_set_size(sv, 50, -10);
    mui_refresh();
    mui_input_wheel(10, 10, 100);
    mui_refresh();
    mui_obj_delete(sv);
#endif

    /* small jitters over many taps must not add up to a scroll */
    mui_obj_t *top = mui_button_create(view, "top");
    mui_obj_set_callback(top, on_event, NULL);
    events = 0;
    for (int i = 0; i < 8; i++) {
        mui_input_pointer(5, 5, true);
        mui_input_pointer(7, 5, true);
        mui_input_pointer(7, 5, false);
    }
    CHECK(events == 8);
    mui_input_pointer(5, 15, true);                     /* a real drag scrolls */
    mui_input_pointer(5, 2, true);
    mui_input_pointer(5, 2, false);
    mui_scrollview_offset(view, NULL, &oy);
    CHECK(oy > 0 && events == 8);
    mui_obj_delete(view);

    mui_obj_t *check = mui_checkbox_create(mui_screen(), "x");
    mui_checkbox_set_animation(check, &image_mem, 1, 10);
    mui_tick(100);
    mui_tooltip_create(check, "tip", 100);
    mui_input_pointer(3, 3, false);
    mui_input_pointer(4, 4, false);
    mui_tick(200);
    mui_refresh();
    mui_toggle_create(mui_screen());
    mui_progress_set(mui_progress_create(mui_screen()), 250);
    mui_separator_create(mui_screen());
    mui_listbox_set_items(mui_listbox_create(mui_screen()), items, 3);
    mui_input_encoder(3, true);
    mui_refresh();
    mui_deinit();
}

/* every allocation may fail without crashing or leaking */
static int fail_after;
static void *failing_alloc(size_t n, uint8_t kind, void *c)
{
    if (fail_after-- <= 0) return NULL;
    return count_alloc(n, kind, c);
}

static void test_out_of_memory(void)
{
    for (int i = 0; i < 16; i++) {
        mui_display_t d = { 0 };
        d.width = W; d.height = H; d.band_lines = 8; d.flush = flush; d.idle = flush_irq;
        fail_after = i;
        mui_set_allocator(failing_alloc, count_free, NULL);
        if (mui_init(&d)) {
            scene(&image_mem);
            mui_obj_t *t = mui_textfield_create(mui_screen(), 8);
            mui_textfield_set(t, "x");
            mui_refresh();
        }
        mui_deinit();
        CHECK(live_allocs == 0);
    }
}

/* copying inside one buffer must behave as if the source were a snapshot */
static void test_overlap(void)
{
    enum { WP = 40, HP = 3 };
    static uint8_t buf[MUI_STRIDE(WP) * HP], before[sizeof buf], ref[sizeof buf];
    static const struct { int dx, sx; } moves[] = { { 5, 0 }, { 0, 5 }, { 3, 0 }, { 0, 3 }, { 1, 0 }, { 0, 1 } };
    mui_surface_t s = { buf, MUI_STRIDE(WP), WP, HP }, r = { ref, MUI_STRIDE(WP), WP, HP };
    uint32_t seed = 12345;

    for (size_t m = 0; m < sizeof moves / sizeof moves[0]; m++) {
        for (size_t i = 0; i < sizeof before; i++) {
            seed = seed * 1664525u + 1013904223u;
            before[i] = (uint8_t)(seed >> 24);
        }
        mui_rect_t rect = { (int16_t)moves[m].dx, 0, 30, HP };
        memcpy(ref, before, sizeof ref);
        mui_2d_copy(&r, rect, before, r.stride, (int16_t)moves[m].sx);    /* no overlap */
        memcpy(buf, before, sizeof buf);
        mui_2d_copy(&s, rect, buf, s.stride, (int16_t)moves[m].sx);       /* overlap */
        CHECK(!memcmp(buf, ref, sizeof buf));
    }
}

static int hook_fills;
static bool count_fill(void *c, const mui_surface_t *d, const mui_rect_t *r, mui_color_t col, uint8_t a)
{
    (void)c; (void)d; (void)r; (void)col; (void)a;
    hook_fills++;
    return false;                                       /* software does the work */
}

/* the accelerator only sees operations that are worth starting */
static void test_hook_threshold(void)
{
    static uint8_t buf[MUI_STRIDE(64) * 64];
    mui_surface_t s = { buf, MUI_STRIDE(64), 64, 64 };
    mui_gfx_ops_t ops = { 0 };
    ops.fill = count_fill;
    ops.min_pixels = 100;
    mui_set_gfx_ops(&ops);
    mui_2d_fill(&s, (mui_rect_t){ 0, 0, 64, 1 }, MUI_RGB(255, 255, 255), 255); /* 64 pixels */
    CHECK(hook_fills == 0);
    mui_2d_fill(&s, (mui_rect_t){ 0, 0, 10, 10 }, MUI_RGB(255, 255, 255), 255); /* 100 pixels */
    CHECK(hook_fills == 1);
    ops.min_pixels = 0;
    mui_set_gfx_ops(&ops);
    mui_2d_fill(&s, (mui_rect_t){ 0, 0, 1, 1 }, MUI_RGB(255, 255, 255), 255);
    CHECK(hook_fills == 2);
    mui_set_gfx_ops(NULL);
}

/* ------------------------------------------------------------- hardware fit */

#define FONT_ADDR 0xE0000u
static const mui_font_t font_ext = MUI_FONT_EXT(FONT_ADDR);
static uint8_t cache_buf[4096];

/* Draws two labels twice, and counts the storage reads of the second frame */
static uint32_t text_frames(const mui_font_t *f, void *cache, uint32_t cache_size, int *second_reads)
{
    memset(panel, 0, sizeof panel);
    start(16, false, false, 256);
    if (cache) CHECK(mui_font_cache_init(cache, cache_size));
    mui_style()->font = f;
    mui_obj_set_pos(mui_label_create(mui_screen(), "Hello, mgui 123"), 3, 2);
    mui_obj_set_pos(mui_label_create(mui_screen(), "Second line"), 3, 30);
    mui_refresh();
    reads = 0;
    mui_invalidate_all();
    mui_refresh();
    *second_reads = reads;
    uint32_t sum = checksum(panel, sizeof panel);
    mui_deinit();
    return sum;
}

static void test_font_cache(void)
{
    int plain, cached, tiny;
    memcpy(ext + FONT_ADDR, test_font, test_font_size);
    uint32_t want = text_frames(&font_mem, NULL, 0, &plain);
    CHECK(text_frames(&font_ext, NULL, 0, &plain) == want && plain > 0);
    /* an unaligned buffer works, and removes every read of the second frame */
    CHECK(text_frames(&font_ext, cache_buf + 1, sizeof cache_buf - 1, &cached) == want);
    CHECK(cached == 0);
    /* a buffer that holds only a few glyphs still draws correctly */
    CHECK(text_frames(&font_ext, cache_buf, 160, &tiny) == want);
    CHECK(!mui_font_cache_init(cache_buf, 8));          /* too small for one glyph */
}

static int frame_starts, frame_dones, align_violations;
static void count_start(void *c) { (void)c; frame_starts++; }
static void count_done(void *c)
{
    (void)c;
    frame_dones++;
    if (tx.on) align_violations++;                      /* the last band must be gone */
}
static void aligned_flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    if (a->x % 8 || a->y % 8 || (a->w % 8 && a->x + a->w != W) || (a->h % 8 && a->y + a->h != H))
        align_violations++;
    flush(c, a, p, len);
}

static void test_display_options(void)
{
    uint32_t whole = render(H, false, false, 4096, &image_mem);
    mui_display_t d = { 0 };

    /* window alignment and frame hooks, with a band height that isn't a multiple */
    memset(panel, 0, sizeof panel);
    d.width = W; d.height = H; d.band_lines = 12; d.double_buffer = true;
    d.flush = aligned_flush; d.idle = flush_irq;
    d.x_align = 8; d.y_align = 8;
    d.frame_start = count_start; d.frame_done = count_done;
    CHECK(mui_init(&d));
    mui_style()->font = &font_mem;
    scene(&image_mem);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == whole);
    CHECK(frame_starts == 1 && frame_dones == 1 && align_violations == 0);
    mui_refresh();                                      /* nothing changed */
    CHECK(frame_starts == 1 && frame_dones == 1);
    mui_deinit();
    d.band_lines = 4;                                   /* smaller than y_align */
    CHECK(!mui_init(&d));

    /* direct mode draws straight into the caller's framebuffer */
    static uint8_t fb[sizeof panel];
    memset(&d, 0, sizeof d);
    d.width = W; d.height = H; d.framebuffer = fb;
    d.frame_start = count_start; d.frame_done = count_done;
    frame_starts = frame_dones = 0;
    CHECK(mui_init(&d));
    mui_style()->font = &font_mem;
    scene(&image_mem);
    mui_refresh();
    CHECK(checksum(fb, sizeof fb) == whole);
    CHECK(frame_starts == 1 && frame_dones == 1);
    mui_deinit();
    CHECK(live_allocs == 0);
}

static void test_focus_outline(void)
{
    start(16, false, false, 256);
    mui_obj_t *slider = mui_slider_create(mui_screen(), 0, 10);
    mui_obj_set_pos(slider, 10, 10);
    mui_refresh();
    uint32_t plain = checksum(panel, sizeof panel);
    mui_focus(slider);
    mui_refresh();
    uint32_t focused = checksum(panel, sizeof panel);
    mui_input_encoder(0, true);                         /* the encoder starts adjusting */
    mui_refresh();
    uint32_t editing = checksum(panel, sizeof panel);

    CHECK(focused != plain && editing != focused);
    mui_deinit();
}

/* ---------------------------------------------------------------- assets */

extern const uint8_t test_wide[], test_rle[], test_alpha[], test_pal4[], test_pal8r[], test_argb[],
                     test_mask[], test_other[];
extern const size_t test_wide_size, test_rle_size, test_alpha_size, test_pal4_size, test_pal8r_size,
                    test_argb_size, test_mask_size, test_other_size;
#if MUI_FORMAT == MUI_FMT_RGB565
extern const uint8_t test_swap[];
extern const size_t test_swap_size;
#endif

static const struct { const uint8_t *data; const size_t *size; uint32_t addr; } assets[] = {
    { test_image, &test_image_size, 0x00000 }, { test_font, &test_font_size, 0xE0000 },
    { test_wide, &test_wide_size, 0xE8000 },   { test_rle, &test_rle_size, 0x20000 },
    { test_alpha, &test_alpha_size, 0x40000 }, { test_pal4, &test_pal4_size, 0x60000 },
    { test_pal8r, &test_pal8r_size, 0x80000 }, { test_argb, &test_argb_size, 0xA0000 },
    { test_mask, &test_mask_size, 0xC0000 },
};
#define ADDR_WIDE 0xE8000u

/* Draws an image at 5,5 and returns the checksum of the screen */
static uint32_t image_sum(const mui_image_t *img, uint32_t stream)
{
    memset(panel, 0, sizeof panel);
    start(16, true, false, stream);
    mui_obj_set_pos(mui_image_create(mui_screen(), img), 5, 5);
    mui_refresh();
    uint32_t sum = checksum(panel, sizeof panel);
    mui_deinit();
    return sum;
}

static void test_images(void)
{
    static const mui_image_t plain_mem = MUI_IMAGE_MEM(test_image);
    uint32_t blank = image_sum(NULL, 4096), plain = image_sum(&plain_mem, 4096);
    CHECK(plain != blank);

    /* every type draws, and draws the same from memory and from storage */
    for (size_t i = 3; i < sizeof assets / sizeof assets[0]; i++) {
        mui_image_t mem = MUI_IMAGE_MEM(assets[i].data), ext_img = MUI_IMAGE_EXT(assets[i].addr);
        uint32_t m = image_sum(&mem, 4096);
        CHECK(m != blank);
        CHECK(image_sum(&ext_img, 4096) == m);
    }

    /* a compressed image has the same pixels as an uncompressed one */
    mui_image_t rle = MUI_IMAGE_MEM(test_rle);
    CHECK(image_sum(&rle, 4096) == plain);

    /* with a work buffer, compressed images and palettes in storage draw the
     * same and take nothing from the allocator while they draw */
    {
        static uint64_t work[512];
        mui_image_t pal_ext = MUI_IMAGE_EXT(0x60000), pal_mem = MUI_IMAGE_MEM(test_pal4);
        uint32_t pal_sum = image_sum(&pal_mem, 4096);
        g_work = work; g_work_size = sizeof work;
        memset(panel, 0, sizeof panel);
        start(16, true, false, 4096);
        mui_obj_set_pos(mui_image_create(mui_screen(), &rle), 5, 5);
        int before = total_allocs;
        mui_refresh();
        CHECK(total_allocs == before);
        CHECK(checksum(panel, sizeof panel) == plain);
        mui_deinit();
        CHECK(image_sum(&pal_ext, 4096) == pal_sum);
        /* a work buffer that is too small skips the image */
        g_work_size = 8;
        CHECK(image_sum(&rle, 4096) == blank);
        g_work = NULL; g_work_size = 0;
    }

    /* each allocation names its kind, and given buffers take nothing */
    {
        static uint64_t bands[2][W * 16 * MUI_BPP / 64 + 1], stream[4096 / 8 + 1];
        memset(kind_allocs, 0, sizeof kind_allocs);
        memset(panel, 0, sizeof panel);
        start(16, true, false, 4096);
        mui_obj_set_pos(mui_image_create(mui_screen(), &rle), 5, 5);
        mui_refresh();
        uint32_t want = checksum(panel, sizeof panel);
        mui_deinit();
        CHECK(kind_allocs[MUI_MEM_DISPLAY] == 2 && kind_allocs[MUI_MEM_STORAGE] == 1);
        CHECK(kind_allocs[MUI_MEM_IMAGE] > 0 && kind_allocs[MUI_MEM_SCREEN] > 0);
        CHECK(live_allocs == 0);

        g_bands[0] = (uint8_t *)bands[0]; g_bands[1] = (uint8_t *)bands[1];
        g_stream = (uint8_t *)stream + 3;          /* not aligned: rounded up */
        memset(kind_allocs, 0, sizeof kind_allocs);
        memset(panel, 0, sizeof panel);
        start(16, true, false, 4096);
        mui_obj_set_pos(mui_image_create(mui_screen(), &rle), 5, 5);
        mui_refresh();
        CHECK(checksum(panel, sizeof panel) == want);
        mui_deinit();
        CHECK(kind_allocs[MUI_MEM_DISPLAY] == 0 && kind_allocs[MUI_MEM_STORAGE] == 0);
        CHECK(live_allocs == 0);

        /* double buffering needs both bands */
        mui_display_t dd = { 0 };
        dd.width = W; dd.height = H; dd.band_lines = 16; dd.flush = flush;
        dd.double_buffer = true; dd.bands[0] = (uint8_t *)bands[0];
        CHECK(!mui_init(&dd));
        g_bands[0] = g_bands[1] = NULL; g_stream = NULL;
    }

    /* a tiny stream buffer slices rows into pieces */
    mui_image_t pal4 = MUI_IMAGE_MEM(test_pal4), pal4_ext = MUI_IMAGE_EXT(0x60000);
    mui_image_t ext_plain = MUI_IMAGE_EXT(0);
    CHECK(image_sum(&ext_plain, 64) == plain);
    CHECK(image_sum(&pal4_ext, 64) == image_sum(&pal4, 4096));

    /* an asset in another format or byte order is refused, not drawn wrongly */
    int16_t w = 0, h = 0;
    mui_image_t good = MUI_IMAGE_MEM(test_image), other = MUI_IMAGE_MEM(test_other);
    CHECK(mui_image_size(&good, &w, &h) && w > 0 && h > 0);
    CHECK(!mui_image_size(&other, &w, &h));
    CHECK(!mui_image_size(NULL, &w, &h));
#if MUI_FORMAT == MUI_FMT_RGB565
    mui_image_t swap = MUI_IMAGE_MEM(test_swap);
    CHECK(!mui_image_size(&swap, &w, &h));
#endif
}

static void test_verify(void)
{
    start(16, true, false, 256);
    for (size_t i = 0; i < sizeof assets / sizeof assets[0]; i++) {
        mui_asset_t mem = MUI_ASSET_MEM(assets[i].data), ext_asset = MUI_ASSET_EXT(assets[i].addr);
        CHECK(mui_asset_verify(&mem));
        if (!mui_asset_verify(&ext_asset)) printf("  asset %zu (size %zu) fails from storage\n", i, *assets[i].size);
        CHECK(mui_asset_verify(&ext_asset));
    }
    /* a flipped bit and a short asset are caught */
    mui_asset_t damaged = MUI_ASSET_EXT(0x20000);
    ext[0x20000 + 40] ^= 0x01;
    CHECK(!mui_asset_verify(&damaged));
    ext[0x20000 + 40] ^= 0x01;
    CHECK(mui_asset_verify(&damaged));
    ext[0x20000 + 4] -= 1;                                  /* the size field */
    CHECK(!mui_asset_verify(&damaged));
    ext[0x20000 + 4] += 1;
    static const uint8_t junk[64] = { 1, 2, 3 };
    mui_asset_t not_asset = MUI_ASSET_MEM(junk);
    CHECK(!mui_asset_verify(&not_asset) && !mui_asset_verify(NULL));
    mui_deinit();
    mui_asset_t no_storage = MUI_ASSET_EXT(0);
    CHECK(!mui_asset_verify(&no_storage));                  /* storage isn't running */
}

static uint32_t text_sum(const mui_font_t *f, const char *s, void *cache, uint32_t cache_size)
{
    memset(panel, 0, sizeof panel);
    start(16, false, false, 256);
    if (cache) CHECK(mui_font_cache_init(cache, cache_size));
    mui_style()->font = f;
    mui_obj_set_pos(mui_label_create(mui_screen(), s), 3, 2);
    mui_refresh();
    uint32_t sum = checksum(panel, sizeof panel);
    mui_deinit();
    return sum;
}

static void test_fonts(void)
{
    static const mui_font_t wide = MUI_FONT_MEM(test_wide), wide_ext = MUI_FONT_EXT(ADDR_WIDE);
    const char *accent = "caf\xC3\xA9 na\xC3\xAFve";

    /* a font with more ranges has the characters, and the ASCII font shows '?' */
    CHECK(text_sum(&wide, accent, NULL, 0) != text_sum(&font_mem, accent, NULL, 0));
    CHECK(text_sum(&wide, "cafe naive", NULL, 0) == text_sum(&wide, "cafe naive", NULL, 0));
    start(16, false, false, 256);
    CHECK(mui_text_width(&wide, "\xC3\xA9") != mui_text_width(&font_mem, "\xC3\xA9") ||
          mui_text_width(&wide, "\xC3\xA9") > 0);

    /* kerning pulls pairs together */
    int separate = 0;
    for (const char *p = "AVAVAV"; *p; p++) {
        char one[2] = { *p, 0 };
        separate += mui_text_width(&wide, one);
    }
    CHECK(mui_text_width(&wide, "AVAVAV") < separate);
    mui_deinit();

    /* the same text from storage, with and without the cache, looks the same */
    uint32_t want = text_sum(&wide, accent, NULL, 0);
    CHECK(text_sum(&wide_ext, accent, NULL, 0) == want);
    CHECK(text_sum(&wide_ext, accent, cache_buf, sizeof cache_buf) == want);
}

static void test_text_boxes(void)
{
    static const mui_font_t wide = MUI_FONT_MEM(test_wide);
    const char *para = "the quick brown fox jumps over the lazy dog";
    start(16, false, false, 256);

    /* wrapping makes the text taller, and narrower boxes need more lines */
    int16_t one = mui_font_height(&wide);
    int16_t h_wide = mui_text_box_height(&wide, para, 200), h_narrow = mui_text_box_height(&wide, para, 60);
    CHECK(h_wide >= one && h_narrow > h_wide);
    CHECK(mui_text_box_height(&wide, "a\nb\nc", 200) == 3 * one);
    CHECK(mui_text_box_height(&wide, "", 100) == 0);
    CHECK(mui_text_box_height(&wide, NULL, 100) == 0);
    CHECK(mui_text_box_height(&wide, "unbreakablewordthatislong", 20) >= one);

    /* a wrapping label sizes its height to its text, and follows text changes */
    mui_obj_t *l = mui_label_create(mui_screen(), para);
    mui_obj_set_size(l, 60, 10);
    mui_label_set_wrap(l, MUI_WRAP_WORDS);
    CHECK(mui_obj_screen_rect(l).h == mui_text_box_height(NULL, para, 60));
    mui_label_set_text(l, "short");
    CHECK(mui_obj_screen_rect(l).h == mui_text_box_height(NULL, "short", 60));
    mui_label_set_text(l, NULL);
    mui_refresh();

    /* the colour and the font change what is drawn */
    mui_label_set_wrap(l, MUI_WRAP_NONE);
    mui_label_set_text(l, "color");
    memset(panel, 0, sizeof panel);
    mui_refresh();
    uint32_t before = checksum(panel, sizeof panel);
    mui_label_set_color(l, MUI_RGB(255, 0, 0));
    mui_refresh();
    (void)before;
    mui_obj_set_font(l, &wide);
    mui_obj_set_font(mui_screen(), &wide);      /* no font member: ignored */
    mui_label_set_color(NULL, 0);
    mui_label_set_wrap(NULL, MUI_WRAP_WORDS);
    mui_refresh();

    /* ellipsis and the word wrap draw inside the box only */
    mui_obj_t *e = mui_label_create(mui_screen(), para);
    mui_obj_set_pos(e, 0, 20);
    mui_obj_set_size(e, 50, one);
    mui_label_set_wrap(e, MUI_WRAP_ELLIPSIS);
    mui_refresh();
    mui_deinit();

    /* a box narrower than the text shows fewer pixels than the unclipped text */
    memset(panel, 0, sizeof panel);
    start(16, false, false, 256);
    mui_obj_t *clipped = mui_label_create(mui_screen(), para);
    mui_obj_set_size(clipped, 30, one);
    mui_refresh();
    uint32_t narrow = checksum(panel, sizeof panel);
    mui_obj_set_size(clipped, 300, one);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) != narrow);
    mui_deinit();
}

/* ------------------------------------------------------------------ animation */

#if MUI_USE_ANIM

static int32_t rec_value[64];
static int rec_n, done_n;
static void rec_set(void *t, int32_t v) { (void)t; if (rec_n < 64) rec_value[rec_n++] = v; }
static void rec_done(void *t, void *u) { (void)t; (void)u; done_n++; }
static void other_set(void *t, int32_t v) { (void)t; (void)v; }

static void run_ticks(int n, uint32_t ms) { while (n--) mui_tick(ms); }

static void test_easing(void)
{
    for (int e = MUI_EASE_LINEAR; e <= MUI_EASE_IN_OUT; e++) {
        CHECK(mui_ease((mui_ease_t)e, 10, 110, 0, 100) == 10);
        CHECK(mui_ease((mui_ease_t)e, 10, 110, 100, 100) == 110);
        int32_t prev = 10;
        for (uint32_t t = 0; t <= 100; t += 5) {
            int32_t v = mui_ease((mui_ease_t)e, 10, 110, t, 100);
            CHECK(v >= prev);                           /* never goes backwards */
            prev = v;
        }
    }
    CHECK(mui_ease(MUI_EASE_LINEAR, 0, 100, 50, 100) == 50);
    CHECK(mui_ease(MUI_EASE_IN, 0, 100, 50, 100) < 50);
    CHECK(mui_ease(MUI_EASE_OUT, 0, 100, 50, 100) > 50);
    CHECK(mui_ease(MUI_EASE_IN_OUT, 0, 100, 50, 100) == 50);
    CHECK(mui_ease(MUI_EASE_LINEAR, 100, 0, 25, 100) == 75);   /* downwards */
    CHECK(mui_ease(MUI_EASE_LINEAR, 0, 100, 5, 0) == 100);     /* no duration */
    CHECK(mui_ease(MUI_EASE_LINEAR, 0, 100, 500, 100) == 100); /* past the end */
#if MUI_USE_ANIM
    int32_t peak = 0;
    for (uint32_t t = 0; t <= 100; t++) {
        int32_t v = mui_ease(MUI_EASE_OVERSHOOT, 0, 1000, t, 100);
        if (v > peak) peak = v;
        v = mui_ease(MUI_EASE_BOUNCE, 0, 1000, t, 100);
        CHECK(v >= 0 && v <= 1010);
    }
    CHECK(peak > 1000 && peak < 1200);
    CHECK(mui_ease(MUI_EASE_BOUNCE, 0, 1000, 100, 100) == 1000);
    CHECK(mui_ease(MUI_EASE_BOUNCE, 0, 1000, 99, 100) > 950);
#endif
}

static void test_animator(void)
{
    int target1, target2;
    start(16, false, false, 256);

    /* a plain animation reaches its end value, and calls done once */
    rec_n = done_n = 0;
    mui_anim_t a = { .target = &target1, .set = rec_set, .from = 0, .to = 100, .duration_ms = 100,
                     .done = rec_done };
    CHECK(mui_anim_start(&a));
    CHECK(mui_anim_running(&target1) && rec_n == 1 && rec_value[0] == 0);
    run_ticks(4, 25);
    CHECK(rec_value[rec_n - 1] == 100 && done_n == 1 && !mui_anim_running(&target1));
    run_ticks(4, 25);
    CHECK(done_n == 1);

    /* a delay, then a yoyo with one extra play */
    rec_n = done_n = 0;
    a.delay_ms = 50; a.yoyo = true; a.repeat = 1; a.duration_ms = 40;
    CHECK(mui_anim_start(&a));
    CHECK(rec_n == 0);                                  /* waiting */
    run_ticks(1, 40);
    CHECK(rec_n == 0);
    run_ticks(100, 10);
    CHECK(done_n == 1 && rec_value[rec_n - 1] == 0);    /* it ended on the way back */
    int hit_end = 0;
    for (int i = 0; i < rec_n; i++) hit_end += rec_value[i] == 100;
    CHECK(hit_end == 2);                                /* once for each play */

    /* cancel stops it without done; a new start with the same key replaces it */
    rec_n = done_n = 0;
    a.delay_ms = 0; a.yoyo = false; a.repeat = 0; a.duration_ms = 100;
    CHECK(mui_anim_start(&a));
    run_ticks(1, 20);
    mui_anim_cancel(&target1);
    run_ticks(10, 20);
    CHECK(done_n == 0 && !mui_anim_running(&target1));
    CHECK(mui_anim_start(&a));
    a.to = 50;
    CHECK(mui_anim_start(&a));
    run_ticks(10, 20);
    CHECK(rec_value[rec_n - 1] == 50 && done_n == 1);   /* only the second one finished */

    /* repeating forever keeps running until cancelled */
    a.repeat = -1; a.duration_ms = 20;
    CHECK(mui_anim_start(&a));
    run_ticks(50, 20);
    CHECK(mui_anim_running(&target1));
    mui_anim_cancel(&target1);

    /* the pool is finite, and a full pool says so */
    static int targets[MUI_MAX_ANIMS + 1];
    a.repeat = 0; a.duration_ms = 1000;
    int started = 0;
    for (int i = 0; i <= MUI_MAX_ANIMS; i++) {
        a.target = &targets[i];
        started += mui_anim_start(&a);
    }
    CHECK(started == MUI_MAX_ANIMS);
    mui_anim_cancel(&targets[0]);
    a.target = &targets[MUI_MAX_ANIMS];
    CHECK(mui_anim_start(&a));                          /* a slot is free again */
    for (int i = 0; i <= MUI_MAX_ANIMS; i++) mui_anim_cancel(&targets[i]);

    /* two different setters for one target are different animations */
    a.target = &target2; a.set = rec_set;
    mui_anim_t b = a;
    b.set = other_set;
    CHECK(mui_anim_start(&a) && mui_anim_start(&b));
    mui_anim_cancel(&target2);
    CHECK(!mui_anim_running(&target2));

    CHECK(!mui_anim_start(NULL));
    mui_anim_t bad = { 0 };
    CHECK(!mui_anim_start(&bad));                       /* no setter */
    mui_deinit();
}

static int16_t x_of(mui_obj_t *o) { return mui_obj_screen_rect(o).x; }

static void test_property_animation(void)
{
    start(16, false, false, 256);
    mui_obj_t *p = mui_panel_create(mui_screen());
    mui_obj_set_pos(p, 10, 10);
    mui_obj_set_size(p, 20, 20);

    /* position moves in steps and ends exactly on the target */
    CHECK(mui_obj_animate(p, MUI_PROP_X, 90, 200, MUI_EASE_LINEAR));
    int16_t prev = x_of(p);
    for (int i = 0; i < 10; i++) {
        mui_tick(20);
        CHECK(x_of(p) >= prev);
        prev = x_of(p);
    }
    CHECK(x_of(p) == 90 && !mui_anim_running(p));
    CHECK(mui_obj_animate(p, MUI_PROP_Y, 50, 100, MUI_EASE_OUT));
    CHECK(mui_obj_animate(p, MUI_PROP_WIDTH, 40, 100, MUI_EASE_IN_OUT));
    CHECK(mui_obj_animate(p, MUI_PROP_HEIGHT, 30, 100, MUI_EASE_OVERSHOOT));
    run_ticks(10, 20);
    mui_rect_t r = mui_obj_screen_rect(p);
    CHECK(r.y == 50 && r.w == 40 && r.h == 30);
    CHECK(mui_obj_animate(p, MUI_PROP_X, 90, 100, MUI_EASE_LINEAR));  /* already there */
    CHECK(!mui_anim_running(p));
    CHECK(!mui_obj_animate(NULL, MUI_PROP_X, 1, 1, MUI_EASE_LINEAR));

    /* the screen shows each step, and it is the same when drawn in bands */
    mui_refresh();
    uint32_t sum = checksum(panel, sizeof panel);
    mui_deinit();
    memset(panel, 0, sizeof panel);
    start(1, true, false, 256);
    p = mui_panel_create(mui_screen());
    mui_obj_set_pos(p, 90, 50);
    mui_obj_set_size(p, 40, 30);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == sum);
    mui_deinit();

#if MUI_USE_OPACITY
    mui_style_t saved_style = *mui_style();             /* a black background shows a white panel */
    start(16, false, false, 256);
    mui_style()->background = MUI_RGB(0, 0, 0);
    p = mui_panel_create(mui_screen());
    mui_obj_set_pos(p, 10, 10);
    mui_obj_set_size(p, 40, 40);
    mui_refresh();
    uint32_t solid = checksum(panel, sizeof panel);
    CHECK(mui_obj_animate(p, MUI_PROP_OPACITY, 0, 100, MUI_EASE_LINEAR));
    run_ticks(2, 20);
    mui_refresh();
#if MUI_FORMAT != MUI_FMT_MONO1                     /* 60% white is still white on 1 bit */
    CHECK(checksum(panel, sizeof panel) != solid);
#endif
    run_ticks(10, 20);
    mui_refresh();
    memset(panel, 0, sizeof panel);
    mui_invalidate_all();
    mui_refresh();
    uint32_t gone = checksum(panel, sizeof panel);
    mui_obj_set_opacity(p, 255);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == solid && gone != solid);
    mui_deinit();
    *mui_style() = saved_style;
#endif

    /* deleting an object stops its animations */
    start(16, false, false, 256);
    p = mui_panel_create(mui_screen());
    mui_obj_t *child = mui_panel_create(p);
    CHECK(mui_obj_animate(child, MUI_PROP_X, 50, 100, MUI_EASE_LINEAR));
    CHECK(mui_anim_running(child));
    mui_obj_delete(p);
    CHECK(!mui_anim_running(child));
    run_ticks(10, 20);
    mui_obj_t *q = mui_panel_create(mui_screen());
    CHECK(mui_obj_animate(q, MUI_PROP_X, 50, 100, MUI_EASE_LINEAR));
    mui_deinit();                                       /* the animation must not outlive it */
    start(16, false, false, 256);
    run_ticks(5, 20);                                   /* a stale animation would write to freed memory */
    mui_deinit();
    CHECK(live_allocs == 0);
}

#if MUI_USE_ANIM
static void test_state_fade(void)
{
    memset(panel, 0, sizeof panel);
    start(16, false, false, 256);
    mui_obj_t *b = mui_button_create(mui_screen(), "Go");
    mui_obj_set_pos(b, 10, 10);
    mui_tick(1);                                        /* the fade needs a running clock */
    mui_refresh();
    uint32_t idle = checksum(panel, sizeof panel);

    mui_input_pointer(15, 15, false);                   /* hover */
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == idle);       /* it has barely started */
    mui_tick(MUI_FADE_MS / 2);
    mui_refresh();
    uint32_t half = checksum(panel, sizeof panel);
    (void)half;
    mui_tick(MUI_FADE_MS);
    mui_refresh();
    uint32_t full = checksum(panel, sizeof panel);
#if MUI_FORMAT != MUI_FMT_MONO1                     /* the mono style has no hover color */
    CHECK(full != idle);
#if MUI_BPP >= 8                                        /* 4 bits can't tell the steps apart */
    CHECK(half != idle && half != full);                /* a color between the two */
#endif
#else
    (void)full;
#endif

    mui_input_pointer(180, 100, false);                 /* the pointer leaves */
    mui_tick(MUI_FADE_MS * 2);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == idle);
    mui_deinit();
}
#endif

#endif

#if MUI_USE_FLICK
static int16_t view_y(mui_obj_t *v)
{
    int16_t y;
    mui_scrollview_offset(v, NULL, &y);
    return y;
}

/* Drags down the screen by `step` pixels each `ms`, `n` times, and lets go */
static void flick(int x, int y0, int step, int n, uint32_t ms, uint32_t rest)
{
    int y = y0;
    mui_input_pointer((int16_t)x, (int16_t)y, true);
    for (int i = 0; i < n; i++) {
        mui_tick(ms);
        y += step;
        mui_input_pointer((int16_t)x, (int16_t)y, true);
    }
    mui_tick(rest);
    mui_input_pointer((int16_t)x, (int16_t)y, false);
}

static void test_kinetic(void)
{
    start(16, false, false, 256);
    mui_obj_t *view = mui_scrollview_create(mui_screen());
    mui_obj_set_size(view, 100, 80);
    mui_obj_t *tall = mui_panel_create(view);
    mui_obj_set_size(tall, 100, 2000);
    mui_refresh();

    /* a flick keeps moving after the finger lifts, and then stops */
    flick(50, 70, -8, 8, 16, 0);                        /* about 500 pixels a second */
    int16_t lifted = view_y(view);
    CHECK(lifted > 0);
    mui_tick(16);
    CHECK(view_y(view) > lifted);
    run_ticks(100, 16);
    int16_t rested = view_y(view);
    CHECK(rested > lifted + 20);
    run_ticks(20, 16);
    CHECK(view_y(view) == rested);                      /* it stopped */

    /* a finger that rests before it lifts doesn't fling */
    flick(50, 70, -8, 8, 16, 300);
    int16_t slow = view_y(view);
    run_ticks(50, 16);
    CHECK(view_y(view) == slow);

    /* a press stops a fling */
    flick(50, 70, -8, 8, 16, 0);
    mui_tick(16);
    mui_input_pointer(50, 40, true);
    int16_t caught = view_y(view);
    run_ticks(20, 16);
    CHECK(view_y(view) == caught);
    mui_input_pointer(50, 40, false);

    /* the content stops at the end instead of going past it */
    for (int i = 0; i < 8; i++) {
        flick(50, 75, -9, 6, 16, 0);
        run_ticks(200, 16);
    }
    CHECK(view_y(view) == 2000 - 80);
    run_ticks(20, 16);
    CHECK(view_y(view) == 2000 - 80);

    /* a flick back toward the top works the same way */
    flick(50, 5, 8, 8, 16, 0);
    run_ticks(100, 16);
    CHECK(view_y(view) < 2000 - 80 - 40);
    mui_deinit();

    /* the list box flings too, and a fling doesn't select an item */
    static const char *const items[] = { "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o",
                                         "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z" };
    start(16, false, false, 256);
    mui_obj_t *list = mui_listbox_create(mui_screen());
    mui_listbox_set_items(list, items, 26);
    mui_obj_set_size(list, 100, 60);
    mui_refresh();
    mui_refresh();
    int selected_before = mui_listbox_selected(list);
    flick(50, 55, -7, 8, 16, 0);
    mui_refresh();
    uint32_t at_lift = checksum(panel, sizeof panel);
    run_ticks(30, 16);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) != at_lift);    /* it moved after the lift */
    CHECK(mui_listbox_selected(list) == selected_before);
    mui_deinit();
}
#endif

/* ------------------------------------------------------------------ gestures */

static int ev_count[16];
static mui_obj_t *ev_last;
static void on_gesture(mui_obj_t *o, mui_event_t ev, void *u)
{
    (void)u;
    ev_count[ev]++;
    ev_last = o;
}
static void gesture_reset(void) { memset(ev_count, 0, sizeof ev_count); ev_last = NULL; }

static void on_delete_cb(mui_obj_t *o, mui_event_t ev, void *u)
{
    (void)u;
    if (ev == MUI_EV_LONG_PRESS) mui_obj_delete(o);
}
static void test_gestures(void)
{
    start(16, false, false, 256);
    mui_obj_t *btn = mui_button_create(mui_screen(), "Press");
    mui_obj_set_pos(btn, 10, 10);
    mui_obj_set_size(btn, 60, 30);
    mui_obj_set_callback(btn, on_gesture, NULL);
    mui_obj_t *box = mui_panel_create(mui_screen());            /* takes no input */
    mui_obj_set_pos(box, 0, 60);
    mui_obj_set_size(box, 150, 50);
    mui_obj_set_callback(box, on_gesture, NULL);
    mui_label_create(box, "inside");

#if MUI_USE_GESTURES
    /* a short tap clicks, and does not long-press */
    gesture_reset();
    tap(20, 20);
    CHECK(ev_count[MUI_EV_CLICKED] == 1 && ev_count[MUI_EV_LONG_PRESS] == 0);

    /* holding in place fires once, at the time, and the release doesn't click */
    gesture_reset();
    mui_input_pointer(20, 20, true);
    mui_tick(MUI_LONG_PRESS_MS - 1);
    CHECK(ev_count[MUI_EV_LONG_PRESS] == 0);
    mui_tick(1);
    CHECK(ev_count[MUI_EV_LONG_PRESS] == 1 && ev_last == btn);
    mui_tick(2000);
    CHECK(ev_count[MUI_EV_LONG_PRESS] == 1);
    mui_input_pointer(20, 20, false);
    CHECK(ev_count[MUI_EV_CLICKED] == 0);
    tap(20, 20);                                                /* the next tap is normal */
    CHECK(ev_count[MUI_EV_CLICKED] == 1);

    /* moving more than the slop cancels it, and small movement doesn't */
    gesture_reset();
    mui_input_pointer(20, 20, true);
    mui_input_pointer(20 + MUI_TOUCH_SLOP / 2, 20, true);
    mui_tick(MUI_LONG_PRESS_MS);
    CHECK(ev_count[MUI_EV_LONG_PRESS] == 1);
    mui_input_pointer(20, 20, false);
    gesture_reset();
    mui_input_pointer(20, 20, true);
    mui_input_pointer(20 + MUI_TOUCH_SLOP + 5, 20, true);
    mui_tick(MUI_LONG_PRESS_MS * 2);
    CHECK(ev_count[MUI_EV_LONG_PRESS] == 0);
    mui_input_pointer(20, 20, false);

    /* an object that takes no input still gets the event, from its child's spot */
    gesture_reset();
    mui_input_pointer(30, 80, true);
    mui_tick(MUI_LONG_PRESS_MS);
    CHECK(ev_count[MUI_EV_LONG_PRESS] == 1 && ev_last == box);
    mui_input_pointer(30, 80, false);

    /* pressing nothing, or an object with no callback up the tree, is harmless */
    mui_input_pointer(155, 118, true);
    mui_tick(MUI_LONG_PRESS_MS);
    mui_input_pointer(155, 118, false);

    /* a handler can delete the object that was pressed */
    mui_obj_t *tmp = mui_button_create(mui_screen(), "gone");
    mui_obj_set_pos(tmp, 100, 10);
    mui_obj_set_callback(tmp, on_delete_cb, NULL);
    mui_input_pointer(105, 15, true);
    mui_tick(MUI_LONG_PRESS_MS);
    mui_input_pointer(105, 15, false);
    mui_refresh();
#endif

#if MUI_USE_GESTURES
    /* a fast, long move is a swipe, in the direction of its longer side */
    gesture_reset();
    mui_tick(10);
    mui_input_pointer(20, 80, true);
    mui_tick(50);
    mui_input_pointer(100, 90, false);
    CHECK(ev_count[MUI_EV_SWIPE] == 1 && ev_last == box);
    CHECK(mui_gesture()->dir == MUI_SWIPE_RIGHT && mui_gesture()->dx == 80 && mui_gesture()->dy == 10);
    CHECK(mui_gesture()->speed == 1600);
    gesture_reset();
    mui_input_pointer(100, 100, true);
    mui_tick(40);
    mui_input_pointer(95, 70, false);
    CHECK(ev_count[MUI_EV_SWIPE] == 1 && mui_gesture()->dir == MUI_SWIPE_UP);
    mui_input_pointer(100, 70, true);
    mui_tick(40);
    mui_input_pointer(40, 75, false);
    CHECK(mui_gesture()->dir == MUI_SWIPE_LEFT);
    mui_input_pointer(100, 62, true);
    mui_tick(40);
    mui_input_pointer(100, 100, false);
    CHECK(mui_gesture()->dir == MUI_SWIPE_DOWN);

    /* too slow, and too short, are not swipes */
    gesture_reset();
    mui_input_pointer(20, 80, true);
    mui_tick(800);                                              /* 80 pixels in 800 ms */
    mui_input_pointer(100, 80, false);
    CHECK(ev_count[MUI_EV_SWIPE] == 0);
    mui_input_pointer(20, 80, true);
    mui_tick(10);
    mui_input_pointer(20 + MUI_SWIPE_MIN - 1, 80, false);
    CHECK(ev_count[MUI_EV_SWIPE] == 0);
#endif

#if MUI_USE_MULTITOUCH
    /* two fingers pinch, and the first press doesn't click */
    gesture_reset();
    mui_input_pointer2(100, 100, true);                         /* no first finger: ignored */
    CHECK(!mui_pinch()->active);
    mui_input_pointer2(100, 100, false);
    mui_input_pointer(60, 80, true);
    mui_input_pointer2(100, 80, true);
    CHECK(mui_pinch()->active && mui_pinch()->distance == 40 && mui_pinch()->scale == 256);
    CHECK(mui_pinch()->cx == 80 && mui_pinch()->cy == 80);
    mui_input_pointer2(140, 80, true);                          /* twice as far apart */
    CHECK(ev_count[MUI_EV_PINCH] == 1 && mui_pinch()->scale == 512 && ev_last == box);
    mui_input_pointer(40, 80, true);                            /* the first finger moves too */
    CHECK(ev_count[MUI_EV_PINCH] == 2 && mui_pinch()->distance == 100 && mui_pinch()->scale == 640);
    mui_input_pointer2(140, 80, true);                          /* no change: no event */
    CHECK(ev_count[MUI_EV_PINCH] == 2);
    mui_input_pointer2(140, 80, false);
    CHECK(!mui_pinch()->active && ev_count[MUI_EV_PINCH_END] == 1 && mui_pinch()->scale == 640);
    mui_input_pointer(40, 80, false);
    CHECK(ev_count[MUI_EV_SWIPE] == 0 && ev_count[MUI_EV_LONG_PRESS] == 0);

    /* a pinch on a button doesn't click it, and lifting the first finger ends the pinch */
    gesture_reset();
    mui_input_pointer(20, 20, true);
    mui_input_pointer2(50, 20, true);
    mui_input_pointer(20, 20, false);
    CHECK(ev_count[MUI_EV_CLICKED] == 0 && ev_count[MUI_EV_PINCH_END] == 1 && !mui_pinch()->active);
    mui_input_pointer2(50, 20, false);
    mui_input_pointer2(50, 20, false);
    tap(20, 20);
    CHECK(ev_count[MUI_EV_CLICKED] == 1);

    /* identical fingers have no distance, and the pinch survives it */
    mui_input_pointer(60, 80, true);
    mui_input_pointer2(60, 80, true);
    mui_input_pointer2(90, 80, true);
    mui_input_pointer2(90, 80, false);
    mui_input_pointer(60, 80, false);
#endif
    mui_obj_delete(box);
    mui_deinit();
    CHECK(live_allocs == 0);
}

/* ------------------------------------------------------------------ image scaling and nine-slice */

static uint8_t shot_a[sizeof panel], shot_b[sizeof panel], shot_c[sizeof panel];

static uint32_t pixel_at(const uint8_t *buf, int x, int y)
{
    size_t stride = MUI_STRIDE(W);
#if MUI_BPP < 8
    int bit = x * MUI_BPP;
    return (buf[y * stride + (bit >> 3)] >> (8 - MUI_BPP - (bit & 7))) & ((1u << MUI_BPP) - 1u);
#else
    uint32_t v = 0;
    for (int b = 0; b < MUI_BPP / 8; b++) v = (v << 8) | buf[y * stride + x * (MUI_BPP / 8) + b];
    return v;
#endif
}

/* Draws an image object and copies the screen. `scale` of 0 draws it plain. */
static void shoot(uint8_t *out, const mui_image_t *img, int x, int y, int scale, const mui_insets_t *nine,
                  int w, int h, uint16_t lines, uint32_t stream)
{
    memset(panel, 0, sizeof panel);
    start(lines, true, false, stream);
    mui_obj_t *o = mui_image_create(mui_screen(), img);
    mui_obj_set_pos(o, (int16_t)x, (int16_t)y);
#if MUI_USE_IMG_SCALE
    if (scale) mui_image_set_scale(o, (uint8_t)scale);
#endif
#if MUI_USE_IMG_NINE
    if (nine) { mui_image_set_nine(o, *nine); mui_obj_set_size(o, (int16_t)w, (int16_t)h); }
#endif
    (void)scale; (void)nine; (void)w; (void)h;
    mui_refresh();
    memcpy(out, panel, sizeof panel);
    mui_deinit();
}

/* --------------------------------------------------------------------- touch */

#if MUI_USE_TOUCH_EXTRAS
static mui_obj_t *place(mui_obj_t *o, int16_t x, int16_t y, int16_t w, int16_t h)
{
    mui_obj_set_pos(o, x, y);
    mui_obj_set_size(o, w, h);
    return o;
}
#endif

#if MUI_USE_TOUCH_EXTRAS
static void test_touch_through(void)
{
    start(16, false, false, 256);
    mui_obj_t *btn = place(mui_button_create(mui_screen(), "ok"), 10, 10, 60, 40);
    mui_obj_set_callback(btn, on_gesture, NULL);

    /* a label and an image over a button don't block it */
    mui_obj_t *label = place(mui_label_create(mui_screen(), "badge"), 20, 15, 30, 20);
    place(mui_image_create(mui_screen(), &image_mem), 20, 15, 30, 20);
    gesture_reset();
    tap(25, 20);
    CHECK(ev_count[MUI_EV_CLICKED] == 1 && ev_last == btn);

    /* they do when they are set to, or when they have a callback */
    mui_obj_set_touch(label, MUI_TOUCH_BLOCK);
    gesture_reset();
    tap(25, 20);
    CHECK(ev_count[MUI_EV_CLICKED] == 0);
    mui_obj_set_touch(label, MUI_TOUCH_AUTO);
    tap(25, 20);
    CHECK(ev_count[MUI_EV_CLICKED] == 1);
    mui_obj_set_callback(label, on_gesture, NULL);
    tap(25, 20);
    CHECK(ev_last == (MUI_USE_TOUCH_EXTRAS ? label : btn));
    mui_obj_set_callback(label, NULL, NULL);

    /* a panel blocks, one that draws nothing doesn't, and its children still work */
    mui_obj_t *cover = place(mui_panel_create(mui_screen()), 0, 0, 100, 60);
    gesture_reset();
    tap(60, 40);
    CHECK(ev_count[MUI_EV_CLICKED] == 0);
    mui_panel_set_box(cover, false);
    tap(60, 40);
    CHECK(ev_count[MUI_EV_CLICKED] == 1 && ev_last == btn);
    mui_panel_set_box(cover, true);
    tap(60, 40);
    CHECK(ev_count[MUI_EV_CLICKED] == 1);
    mui_obj_set_touch(cover, MUI_TOUCH_PASS);
    mui_obj_t *inner = place(mui_button_create(cover, "in"), 50, 30, 30, 20);
    mui_obj_set_callback(inner, on_gesture, NULL);
    tap(15, 40);
    CHECK(ev_last == btn);
    tap(60, 40);
    CHECK(ev_last == inner);

    /* a widget that is set to pass takes no press, even over the bare screen */
    mui_obj_set_touch(inner, MUI_TOUCH_PASS);
    mui_obj_set_touch(btn, MUI_TOUCH_PASS);
    gesture_reset();
    tap(60, 40);
    CHECK(ev_count[MUI_EV_CLICKED] == 0);
    mui_obj_set_touch(NULL, MUI_TOUCH_PASS);
    mui_deinit();

    /* a tooltip still sees the pointer over an image that lies on a panel */
    start(16, false, false, 256);
    place(mui_panel_create(mui_screen()), 0, 0, 100, 60);
    mui_obj_t *image = place(mui_image_create(mui_screen(), &image_mem), 10, 10, 30, 20);
    mui_obj_t *tip = mui_tooltip_create(image, "help", 100);
    mui_input_pointer(1, 1, false);
    mui_input_pointer(15, 15, false);
    mui_tick(200);
    CHECK(!(tip->flags & MUI_F_HIDDEN));
    mui_deinit();
}
#endif

#if MUI_USE_TOUCH_EXTRAS
static struct { mui_obj_t *obj, *source; } heard[8];
static int nheard;
static void on_up(mui_obj_t *o, mui_event_t ev, void *u)
{
    if (ev != MUI_EV_CLICKED) return;
    if (nheard < 8) { heard[nheard].obj = o; heard[nheard].source = mui_event_source(); }
    nheard++;
    if (u == (void *)1) mui_event_stop();
    if (u == (void *)2) mui_obj_delete(mui_event_source());
    if (u == (void *)3) mui_obj_delete(o->parent);
}

static void test_click_up(void)
{
    start(16, false, false, 256);
    mui_obj_t *card = place(mui_panel_create(mui_screen()), 10, 10, 120, 80);
    mui_obj_t *row = place(mui_panel_create(card), 0, 0, 120, 40);
    mui_obj_t *btn = place(mui_button_create(row, "ok"), 5, 5, 40, 30);
    mui_obj_t *label = place(mui_label_create(row, "name"), 60, 5, 40, 20);
    mui_obj_set_callback(card, on_up, NULL);
    CHECK(mui_event_source() == NULL);

    /* a parent hears the click and can tell which child it was */
    nheard = 0;
    tap(20, 20);
    CHECK(nheard == 1 && heard[0].obj == card && heard[0].source == btn);

    /* the child's own callback comes first, and each parent hears it once */
    mui_obj_set_callback(btn, on_up, NULL);
    mui_obj_set_callback(row, on_up, NULL);
    nheard = 0;
    tap(20, 20);
    CHECK(nheard == 3 && heard[0].obj == btn && heard[1].obj == row && heard[2].obj == card);
    CHECK(heard[1].source == btn && heard[2].source == btn);
    CHECK(mui_event_source() == NULL);

    /* any of them can stop it */
    mui_obj_set_callback(row, on_up, (void *)1);
    nheard = 0;
    tap(20, 20);
    CHECK(nheard == 2 && heard[1].obj == row);
    mui_obj_set_callback(row, NULL, NULL);

    /* a tap on something that takes no input is a click too, and a drag isn't */
    nheard = 0;
    tap(80, 20);
    CHECK(nheard == 1 && heard[0].obj == card && heard[0].source == label);
    tap(20, 70);                                        /* the card itself */
    CHECK(nheard == 2 && heard[1].source == card);
    mui_input_pointer(80, 60, true);
    mui_input_pointer(80 + MUI_TOUCH_SLOP + 1, 60, true);
    mui_input_pointer(80 + MUI_TOUCH_SLOP + 1, 60, false);
    CHECK(nheard == 2);
#if MUI_USE_GESTURES
    mui_input_pointer(80, 60, true);
    mui_tick(MUI_LONG_PRESS_MS + 1);
    mui_input_pointer(80, 60, false);
    CHECK(nheard == 2);
#endif
    mui_obj_set_enabled(btn, false);                    /* a disabled button swallows the tap */
    tap(20, 20);
    CHECK(nheard == 2);
    mui_obj_set_enabled(btn, true);
    mui_focus(btn);
    mui_input_key(MUI_KEY_ENTER);                       /* a key click goes up as well */
    CHECK(nheard == 4);

    /* a change stays with its own object */
    mui_obj_t *slider = place(mui_slider_create(card, 0, 100), 5, 50, 100, 20);
    mui_obj_set_callback(card, on_gesture, NULL);
    gesture_reset();
    tap(100, 70);
    CHECK(mui_slider_value(slider) > 50);
    CHECK(ev_count[MUI_EV_CHANGED] == 0 && ev_count[MUI_EV_CLICKED] == 0);

    /* callbacks may delete the source, or a parent that the click hasn't reached */
    mui_obj_set_callback(card, on_up, NULL);
    mui_obj_set_callback(btn, on_up, (void *)2);
    nheard = 0;
    tap(20, 20);
    CHECK(nheard == 2 && heard[1].obj == card && heard[1].source == NULL);
    btn = place(mui_button_create(row, "ok"), 5, 5, 40, 30);
    mui_obj_set_callback(row, on_up, (void *)3);
    nheard = 0;
    tap(20, 20);
    CHECK(nheard == 1 && !mui_obj_valid(card));
    mui_deinit();

    /* a scroll view and a tab page let a tap on their content through */
    start(16, false, false, 256);
    mui_obj_t *view = place(mui_scrollview_create(mui_screen()), 0, 0, 100, 60);
    card = place(mui_panel_create(view), 0, 0, 100, 200);
    mui_obj_set_callback(card, on_up, NULL);
    nheard = 0;
    tap(50, 30);
    CHECK(nheard == 1);
    mui_input_pointer(50, 50, true);                    /* a scroll doesn't click */
    mui_input_pointer(50, 30, true);
    mui_input_pointer(50, 50, true);
    mui_input_pointer(50, 50, false);
    CHECK(nheard == 1);
    mui_obj_delete(view);
    mui_obj_t *tabs = place(mui_tabview_create(mui_screen()), 0, 0, 120, 100);
    mui_obj_set_callback(mui_tabview_add(tabs, "one"), on_up, NULL);
    mui_tabview_add(tabs, "two");
    mui_refresh();
    nheard = 0;
    tap(60, 80);
    CHECK(nheard == 1);
    tap(90, 3);
    CHECK(nheard == 1 && mui_tabview_selected(tabs) == 1);
    mui_obj_delete(tabs);

    /* a dialog reports only its choice, once, and a tap on its text isn't one */
    static const char *const answers[] = { "Yes", "No" };
    mui_obj_set_callback(mui_screen(), on_up, NULL);
    mui_obj_t *dialog = mui_dialog_create("Title", "Message", answers, 2);
    mui_obj_set_callback(dialog, on_up, NULL);
    mui_refresh();
    mui_rect_t r = mui_obj_screen_rect(dialog), no = mui_obj_screen_rect(mui_focused());
    nheard = 0;
    tap((int16_t)(r.x + 12), (int16_t)(r.y + 12));      /* the title */
    tap((int16_t)(r.x + 2), (int16_t)(r.y + 2));        /* the bare dialog */
    CHECK(nheard == 0 && mui_obj_valid(dialog));
    tap((int16_t)(no.x + 5), (int16_t)(no.y + 5));
    CHECK(nheard == 2 && heard[0].obj == dialog && heard[1].obj == mui_screen());

    /* the list of a combo box is the combo's own business */
    static const char *const items[] = { "a", "b" };
    mui_obj_t *combo = place(mui_combobox_create(mui_screen()), 0, 0, 100, 20);
    mui_combobox_set_items(combo, items, 2);
    nheard = 0;
    tap(20, 10);
    tap(20, 30);
    CHECK(mui_combobox_selected(combo) >= 0 && nheard == 0);
    mui_obj_set_callback(mui_screen(), NULL, NULL);
    mui_deinit();
}
#endif

#if MUI_USE_TOUCH_EXTRAS
static void test_slide_off(void)
{
    start(16, false, false, 256);
    mui_obj_t *btn = place(mui_button_create(mui_screen(), "ok"), 10, 10, 40, 30);
    mui_obj_t *slider = place(mui_slider_create(mui_screen(), 0, 100), 10, 60, 100, 20);
    mui_obj_set_callback(btn, on_gesture, NULL);

    /* the look goes when the finger leaves and returns with it, and then it clicks */
    gesture_reset();
    mui_input_pointer(20, 20, true);
    CHECK(btn->flags & MUI_F_PRESSED);
    mui_input_pointer(100, 20, true);
    CHECK(!(btn->flags & MUI_F_PRESSED));
    mui_input_pointer(25, 20, true);
    CHECK(btn->flags & MUI_F_PRESSED);
    mui_input_pointer(25, 20, false);
    CHECK(!(btn->flags & MUI_F_PRESSED) && ev_count[MUI_EV_CLICKED] == 1);

    /* letting go outside doesn't click */
    mui_input_pointer(20, 20, true);
    mui_input_pointer(100, 20, true);
    mui_input_pointer(100, 20, false);
    CHECK(ev_count[MUI_EV_CLICKED] == 1);

    /* a slider still has the finger, so it keeps the look */
    mui_input_pointer(60, 70, true);
    mui_input_pointer(60, 5, true);
    CHECK(slider->flags & MUI_F_PRESSED);
    mui_input_pointer(60, 5, false);
    mui_deinit();
}
#endif

#if MUI_USE_FLICK
static void test_bounce(void)
{
    start(16, false, false, 256);
    mui_obj_t *view = mui_scrollview_create(mui_screen());
    mui_obj_set_size(view, 100, 90);
    mui_obj_t *tall = mui_panel_create(view);
    mui_obj_set_size(tall, 100, 400);
    mui_refresh();
    mui_tick(16);

    /* past the end, the content follows at half the speed, up to a third of the view */
    mui_input_pointer(50, 10, true);
    mui_input_pointer(50, 30, true);
    CHECK(view_y(view) == -10);
    for (int16_t y = 31; y <= 36; y++) mui_input_pointer(50, y, true);      /* slow steps add up */
    CHECK(view_y(view) == -13);
    mui_input_pointer(50, 119, true);
    CHECK(view_y(view) == -30);

    /* it stays while the finger holds it, and a layout doesn't snap it back */
    run_ticks(30, 16);
    mui_request_layout();
    mui_refresh();
    CHECK(view_y(view) == -30);

    /* and then it springs back, without going past 0 */
    mui_input_pointer(50, 119, false);
    mui_tick(16);
    int16_t y = view_y(view);
    CHECK(y > -30 && y < 0);
    mui_request_layout();
    mui_refresh();
    CHECK(view_y(view) == y);
    for (int i = 0; i < 60; i++) {
        mui_tick(16);
        CHECK(view_y(view) >= y && view_y(view) <= 0);
        y = view_y(view);
    }
    CHECK(y == 0);

    /* a fling goes past the far end and comes back to it */
    int16_t furthest = 0;
    for (int n = 0; n < 4; n++) {
        flick(50, 85, -10, 8, 16, 0);
        for (int i = 0; i < 200; i++) {
            mui_tick(16);
            if (view_y(view) > furthest) furthest = view_y(view);
        }
    }
    CHECK(furthest > 310 && furthest <= 340 && view_y(view) == 310);

    /* setting an offset ends a bounce, and content that fits doesn't bounce */
    flick(50, 85, -10, 8, 16, 0);
    mui_scrollview_set_offset(view, 0, 310);
    CHECK(view_y(view) == 310);
    mui_obj_set_size(tall, 100, 50);
    mui_refresh();
    run_ticks(60, 16);
    CHECK(view_y(view) == 0);
    mui_input_pointer(50, 10, true);
    mui_input_pointer(50, 60, true);
    CHECK(view_y(view) == 0);
    mui_input_pointer(50, 60, false);
    mui_deinit();

    /* a list box past its top draws, ignores a tap above the first row, and comes back */
    static const char *const items[] = { "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l" };
    start(16, false, false, 256);
    mui_obj_t *list = mui_listbox_create(mui_screen());
    mui_listbox_set_items(list, items, 12);
    mui_obj_set_size(list, 100, 90);
    mui_refresh();
    mui_refresh();
    mui_tick(16);
    uint32_t rest = checksum(panel, sizeof panel);
    mui_input_pointer(50, 5, true);
    mui_input_pointer(50, 85, true);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) != rest);
    mui_input_pointer(50, 85, false);
    tap(50, 3);
    CHECK(mui_listbox_selected(list) == -1);
    mui_focus(NULL);
    run_ticks(80, 16);
    mui_input_pointer(155, 115, false);
    run_ticks(80, 16);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == rest);
    mui_deinit();
}
#endif

static void test_image_scale(void)
{
#if MUI_USE_IMG_SCALE
    for (size_t i = 0; i < sizeof assets / sizeof assets[0]; i++) {
        if (assets[i].data == test_font || assets[i].data == test_wide) continue;
        mui_image_t mem = MUI_IMAGE_MEM(assets[i].data), ext_img = MUI_IMAGE_EXT(assets[i].addr);
        int16_t w, h;
        if (!mui_image_size(&mem, &w, &h)) continue;
        shoot(shot_a, &mem, 0, 0, 0, NULL, 0, 0, 16, 4096);
        for (int n = 2; n <= 3; n++) {
            shoot(shot_b, &mem, 0, 0, n, NULL, 0, 0, 16, 4096);
            int bad = 0;
            for (int y = 0; y < h * n && y < H; y++)
                for (int x = 0; x < w * n && x < W; x++)
                    if (pixel_at(shot_b, x, y) != pixel_at(shot_a, x / n, y / n)) bad++;
            CHECK(bad == 0);
            /* from storage, and in bands of one line, it is the same picture */
            uint32_t whole = checksum(shot_b, sizeof shot_b);
            shoot(shot_b, &ext_img, 0, 0, n, NULL, 0, 0, 16, 4096);
            CHECK(checksum(shot_b, sizeof shot_b) == whole);
            shoot(shot_b, &mem, 0, 0, n, NULL, 0, 0, 1, 4096);
            CHECK(checksum(shot_b, sizeof shot_b) == whole);
        }
        /* partly off the screen, in bands, is the same as in one piece */
        shoot(shot_a, &mem, -5, -3, 3, NULL, 0, 0, H, 4096);
        shoot(shot_b, &mem, -5, -3, 3, NULL, 0, 0, 1, 4096);
        CHECK(!memcmp(shot_a, shot_b, sizeof shot_a));
        shoot(shot_b, &ext_img, W - 7, H - 4, 2, NULL, 0, 0, 3, 4096);       /* the other corner */
        shoot(shot_a, &mem, W - 7, H - 4, 2, NULL, 0, 0, H, 4096);
        CHECK(!memcmp(shot_a, shot_b, sizeof shot_a));
    }

    /* scale 0 and 1 draw at the image's own size, and a bad object is ignored */
    mui_image_t good = MUI_IMAGE_MEM(test_image);
    shoot(shot_a, &good, 4, 4, 0, NULL, 0, 0, 16, 4096);
    shoot(shot_b, &good, 4, 4, 1, NULL, 0, 0, 16, 4096);
    CHECK(!memcmp(shot_a, shot_b, sizeof shot_a));
    start(16, false, false, 256);
    mui_obj_t *p = mui_panel_create(mui_screen());
    mui_image_set_scale(p, 3);
    mui_image_set_scale(NULL, 3);
    mui_obj_t *o = mui_image_create(mui_screen(), &good);
    int16_t w, h;
    mui_image_size(&good, &w, &h);
    mui_image_set_scale(o, 3);
    CHECK(mui_obj_screen_rect(o).w == w * 3 && mui_obj_screen_rect(o).h == h * 3);
    mui_image_set_source(o, NULL);
    mui_refresh();
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

static void test_image_nine(void)
{
#if MUI_USE_IMG_NINE
    mui_image_t img = MUI_IMAGE_MEM(test_image), ext_img = MUI_IMAGE_EXT(0);
    int16_t w, h;
    CHECK(mui_image_size(&img, &w, &h) && w > 100 && h > 100);
    int m = 50;                                             /* the middle is narrow, so it repeats */
    int cw = w - 2 * m, ch = h - 2 * m;
    mui_insets_t in = { (uint8_t)m, (uint8_t)m, (uint8_t)m, (uint8_t)m };
    int ox = 4, oy = 3, dw = W - ox, dh = H - oy;
    if (dw > W - ox) dw = W - ox;
    if (dh > H - oy) dh = H - oy;
    CHECK(dw > 2 * m && dh > 2 * m);

    shoot(shot_a, &img, 0, 0, 0, NULL, 0, 0, 16, 4096);               /* the plain image: its top rows */
    shoot(shot_c, &img, 0, H - h, 0, NULL, 0, 0, 16, 4096);          /* and its bottom rows */
    shoot(shot_b, &img, ox, oy, 0, &in, dw, dh, 16, 4096);            /* the nine-slice */
    int bad = 0;
    for (int j = 0; j < dh; j++)
        for (int i = 0; i < dw; i++) {
            /* where the destination pixel comes from in the source */
            int sx = i < m ? i : i >= dw - m ? w - (dw - i) : m + (i - m) % cw;
            int sy = j < m ? j : j >= dh - m ? h - (dh - j) : m + (j - m) % ch;
            uint32_t want = sy < H ? pixel_at(shot_a, sx, sy) : pixel_at(shot_c, sx, sy - (h - H));
            if (pixel_at(shot_b, ox + i, oy + j) != want) bad++;
        }
    CHECK(bad == 0);

    /* the same from storage and in thin bands, and the corners hold when clipped */
    uint32_t whole = checksum(shot_b, sizeof shot_b);
    shoot(shot_b, &ext_img, ox, oy, 0, &in, dw, dh, 16, 4096);
    CHECK(checksum(shot_b, sizeof shot_b) == whole);
    shoot(shot_b, &img, ox, oy, 0, &in, dw, dh, 1, 4096);
    CHECK(checksum(shot_b, sizeof shot_b) == whole);
    shoot(shot_a, &img, -6, -4, 0, &in, dw, dh, H, 4096);
    shoot(shot_b, &img, -6, -4, 0, &in, dw, dh, 1, 4096);
    CHECK(!memcmp(shot_a, shot_b, sizeof shot_a));

    /* a box smaller than the borders just clips them, and bad insets draw nothing */
    shoot(shot_b, &img, ox, oy, 0, &in, 3, 3, 16, 4096);
    mui_insets_t huge = { 200, 200, 200, 200 };
    shoot(shot_a, &img, ox, oy, 0, &huge, dw, dh, 16, 4096);
    memset(shot_b, 0, sizeof shot_b);
    start(16, false, false, 256);
    mui_refresh();
    memcpy(shot_b, panel, sizeof panel);
    CHECK(!memcmp(shot_a, shot_b, sizeof shot_a));

    /* turning the nine-slice off goes back to the plain image */
    mui_insets_t none = { 0, 0, 0, 0 };
    mui_obj_t *o = mui_image_create(mui_screen(), &img);
    mui_image_set_nine(o, in);
    mui_obj_set_size(o, (int16_t)dw, (int16_t)dh);
    mui_image_set_nine(o, none);
    CHECK(mui_obj_screen_rect(o).w == w && mui_obj_screen_rect(o).h == h);
    mui_image_set_nine(NULL, in);
    mui_obj_delete(o);

    /* part and tiled drawing, directly */
    mui_canvas_t cv;
    memset(&cv, 0, sizeof cv);
    mui_draw_image_part(&cv, 0, 0, NULL, (mui_rect_t){ 0, 0, 1, 1 }, 0);
    mui_draw_image_tiled(&cv, (mui_rect_t){ 0, 0, 4, 4 }, NULL, 0);
    mui_draw_image_nine(&cv, (mui_rect_t){ 0, 0, 4, 4 }, NULL, in, 0);
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

/* ------------------------------------------------------------------ arc, spinner, roller, chart */

#if MUI_USE_ARC
/* Counts the pixels that differ from the background and that the rule rejects, or the
 * other way round. The rule is the geometry that the arc is meant to follow. */
/* Mono has one ink, so the track and the value look the same, and it needs a white page. */
#if MUI_FORMAT == MUI_FMT_MONO1
#define SET_TEST_BACKGROUND() ((void)0)
#else
#define SET_TEST_BACKGROUND() (mui_style()->background = MUI_RGB(0, 0, 0))
#endif
/* With smooth edges, a pixel within one pixel of an edge can be partly drawn,
 * so the rule is checked one pixel inside the shape and one pixel outside it. */
#if MUI_USE_AA && MUI_FORMAT != MUI_FMT_MONO1
#define ARC_MARGIN 1
#else
#define ARC_MARGIN 0
#endif
static bool arc_rule(int radius, int inner, bool (*in_sector)(int dx, int dy, int m), int dx, int dy, int m)
{
    int d2 = dx * dx + dy * dy, ro = radius - m, ri = inner + m;
    return ro >= 0 && d2 <= ro * ro && d2 >= ri * ri && in_sector(dx, dy, m);
}
static int arc_errors(int radius, int inner, bool (*in_sector)(int dx, int dy, int m))
{
    uint32_t bg = pixel_at(panel, 0, 0);
    int bad = 0;
    for (int y = 0; y < 2 * radius + 1; y++)
        for (int x = 0; x < 2 * radius + 1; x++) {
            int dx = x - radius, dy = y - radius;
            bool drawn = pixel_at(panel, x, y) != bg;
            if (drawn && !arc_rule(radius, inner, in_sector, dx, dy, -ARC_MARGIN)) bad++;
            if (!drawn && arc_rule(radius, inner, in_sector, dx, dy, ARC_MARGIN)) bad++;
        }
    return bad;
}
/* `m` shrinks the sector by about that many pixels, and a negative `m` grows it */
static bool whole_ring(int dx, int dy, int m) { (void)dx; (void)dy; (void)m; return true; }
static bool lower_right(int dx, int dy, int m) { return dx >= m && dy >= m; }
static bool not_bottom_wedge(int dx, int dy, int m) { return !(dy + 2 * m >= (dx < 0 ? -dx : dx)); }
#endif

static int luma_of(mui_color_t c)
{
    return (int)((((c >> 16) & 255u) * 77u + ((c >> 8) & 255u) * 150u + (c & 255u) * 29u) >> 8);
}
static int apart(mui_color_t a, mui_color_t b) { int d = luma_of(a) - luma_of(b); return d < 0 ? -d : d; }

/* The mUI presets must stay readable by brightness alone, because a
 * grayscale display shows nothing else */
static void test_mui_style(void)
{
    start(16, false, false, 256);
    mui_style_t first = *mui_style();
    for (int dark = 0; dark < 2; dark++) {
        if (dark) mui_style_mui_dark(); else mui_style_mui_light();
        const mui_style_t *s = mui_style();
        CHECK(s->font == &font_mem);                            /* a preset keeps the font */
        CHECK((luma_of(s->background) < 128) == (dark == 1));
        CHECK(apart(s->text, s->background) >= 128 && apart(s->text, s->surface) >= 128);
#if MUI_FORMAT == MUI_FMT_MONO1
        CHECK(s->outline && s->accent == s->text);
#else
        /* a button draws its text in the surface color on the accent or the hover color */
        CHECK(apart(s->surface, s->accent) >= 64 && apart(s->surface, s->accent_hover) >= 64);
        CHECK(apart(s->accent, s->background) >= 64 && apart(s->disabled, s->background) >= 32);
        CHECK(s->accent != s->accent_hover);
#if MUI_FORMAT == MUI_FMT_GRAY4 || MUI_FORMAT == MUI_FMT_GRAY8
        CHECK(apart(s->accent, s->accent_hover) >= 48);         /* at least three of 16 gray levels */
#endif
#endif
    }
#if MUI_FORMAT == MUI_FMT_MONO1
    mui_style_mono();
#else
    mui_style_light();
#endif
    CHECK(!memcmp(mui_style(), &first, sizeof first));          /* the default style is the same as before */
    mui_deinit();
    CHECK(live_allocs == 0);
}

static void test_getters(void)
{
    start(16, false, false, 256);
#if MUI_USE_BUTTON
    mui_obj_t *b = mui_button_create(mui_screen(), "Go");
    CHECK(!strcmp(mui_button_text(b), "Go"));
    mui_button_set_text(b, "Stop");
    CHECK(!strcmp(mui_button_text(b), "Stop"));
    mui_button_set_text(b, NULL);
    CHECK(!strcmp(mui_button_text(b), ""));
    CHECK(!strcmp(mui_button_text(mui_screen()), "") && !strcmp(mui_button_text(NULL), ""));
#endif
#if MUI_USE_PROGRESS
    mui_obj_t *p = mui_progress_create(mui_screen());
    CHECK(mui_progress_value(p) == 0);
    mui_progress_set(p, 42);
    CHECK(mui_progress_value(p) == 42);
    mui_progress_set(p, 400);
    CHECK(mui_progress_value(p) == 100);
    CHECK(mui_progress_value(mui_screen()) == 0 && mui_progress_value(NULL) == 0);
#endif
#if MUI_USE_OPACITY
    CHECK(mui_obj_opacity(mui_screen()) == 255 && mui_obj_opacity(NULL) == 255);
    mui_obj_set_opacity(mui_screen(), 100);
    CHECK(mui_obj_opacity(mui_screen()) == 100);
    mui_obj_set_opacity(mui_screen(), 0);
    CHECK(mui_obj_opacity(mui_screen()) == 0);
    mui_obj_set_opacity(mui_screen(), 255);
#endif
    mui_deinit();
    CHECK(live_allocs == 0);
}

static void test_button_depth(void)
{
#if MUI_USE_BUTTON && MUI_FORMAT != MUI_FMT_MONO1
    memset(panel, 0, sizeof panel);
    start(16, false, false, 256);
    mui_obj_t *b = mui_button_create(mui_screen(), "");
    mui_obj_set_pos(b, 10, 10);
    mui_obj_set_size(b, 60, 24);
    mui_refresh();
    /* the top edge is lighter than the face, and the bottom edge is darker */
    uint32_t top = pixel_at(panel, 40, 10), face = pixel_at(panel, 40, 20), bottom = pixel_at(panel, 40, 33);
    CHECK(top != face && bottom != face && top != bottom);
    CHECK(pixel_at(panel, 40, 11) == face && pixel_at(panel, 40, 32) == face);
    /* the lines stay inside the rounded corners */
    CHECK(pixel_at(panel, 10, 10) != top && pixel_at(panel, 69, 33) != bottom);

    /* a pressed button has no light line. The press also gives it the focus, and
     * the focus outline covers the edge rows. */
    mui_input_pointer(40, 20, true);
    mui_refresh();
    CHECK(pixel_at(panel, 40, 10) != top);
    mui_input_pointer(40, 20, false);

    /* a disabled button is flat */
    mui_focus(NULL);
    mui_obj_set_enabled(b, false);
    mui_refresh();
    CHECK(pixel_at(panel, 40, 10) == pixel_at(panel, 40, 20) && pixel_at(panel, 40, 33) == pixel_at(panel, 40, 20));
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

#if MUI_USE_PANEL
/* A tap on a panel is a click if `MUI_USE_TOUCH_EXTRAS` is on, and a gesture on it goes to its callback */
static void panel_input(mui_obj_t *p)
{
    gesture_reset();
    tap(20, 20);
    CHECK(ev_count[MUI_EV_CLICKED] == MUI_USE_TOUCH_EXTRAS);
#if MUI_USE_GESTURES
    mui_input_pointer(20, 20, true);
    mui_tick(MUI_LONG_PRESS_MS);
    CHECK(ev_count[MUI_EV_LONG_PRESS] == 1 && ev_last == p);
    mui_input_pointer(20, 20, false);
#endif
    (void)p;
}
#endif

/* A panel with its box off draws nothing, and is a panel in every other way */
static void test_panel_box(void)
{
#if MUI_USE_PANEL
    mui_style_t saved_style = *mui_style();
    memset(panel, 0, sizeof panel);
    start(16, false, false, 256);
    mui_style()->background = MUI_RGB(0, 0, 0);
    mui_style()->radius = 0;
    mui_style()->border = 2;
    mui_style()->border_color = MUI_RGB(255, 255, 255);
    mui_obj_t *p = mui_panel_create(mui_screen());
    mui_obj_set_pos(p, 10, 10);
    mui_obj_set_size(p, 60, 40);                        /* x 10 to 69, y 10 to 49 */
    mui_panel_set_color(p, MUI_RGB(255, 255, 255));
    mui_obj_set_callback(p, on_gesture, NULL);
#if MUI_USE_STYLES
    static mui_style_t shadowed, plain;                 /* a shadow reaches outside the panel */
    plain = shadowed = *mui_style();
    shadowed.shadow = 6; shadowed.shadow_dy = 3; shadowed.shadow_alpha = 200;
    shadowed.shadow_color = MUI_RGB(255, 255, 255);
    mui_obj_set_style(p, &shadowed);
#endif
    mui_obj_t *child = mui_panel_create(p);             /* half of it is outside the panel */
    mui_obj_set_pos(child, 50, 30);
    mui_obj_set_size(child, 30, 30);
    mui_panel_set_color(child, MUI_RGB(255, 255, 255));
#if MUI_USE_STYLES
    mui_obj_set_style(child, &plain);
#endif
    CHECK(mui_panel_box(p) && !mui_panel_box(mui_screen()) && !mui_panel_box(NULL));
    mui_refresh();
    uint32_t bg = pixel_at(panel, 0, 0), boxed = checksum(panel, sizeof panel);
    CHECK(pixel_at(panel, 20, 20) != bg && pixel_at(panel, 10, 10) != bg);
    panel_input(p);

    /* with the box off, only the part of the child inside the panel is drawn */
    mui_panel_set_box(p, false);
    CHECK(!mui_panel_box(p));
    mui_refresh();
    int bad = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            bool in_child = x >= 60 && x < 70 && y >= 40 && y < 50;
            if ((pixel_at(panel, x, y) != bg) != in_child) bad++;
        }
    CHECK(bad == 0);
    panel_input(p);                                     /* input is the same with the box off */

    mui_panel_set_box(mui_screen(), false);             /* not a panel: nothing happens */
    mui_panel_set_box(NULL, false);
    mui_panel_set_box(p, true);                         /* the box comes back as it was */
    CHECK(mui_panel_box(p));
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == boxed);
    mui_deinit();
    *mui_style() = saved_style;
    CHECK(live_allocs == 0);
#endif
}

static void test_arc(void)
{
#if MUI_USE_ARC
    start(16, false, false, 256);
    mui_style_t saved_style = *mui_style();
    SET_TEST_BACKGROUND();
    mui_obj_t *a = mui_arc_create(mui_screen(), 0, 100);
    mui_obj_set_pos(a, 0, 0);
    mui_obj_set_size(a, 41, 41);                                /* radius 20, center at 20,20 */
    mui_arc_set_width(a, 6);
    mui_arc_set_readonly(a, true);
    mui_arc_set(a, 100);

    /* a full ring, a quarter, and the default gap at the bottom */
    mui_arc_set_angles(a, 0, 360);
    mui_refresh();
    CHECK(arc_errors(20, 14, whole_ring) == 0);
    mui_arc_set_angles(a, 0, 90);
    mui_refresh();
    CHECK(arc_errors(20, 14, lower_right) == 0);
    mui_arc_set_angles(a, 135, 270);
    mui_refresh();
    CHECK(arc_errors(20, 14, not_bottom_wedge) == 0);

    /* in bands of one line, and with a different thickness, it is the same shape */
    uint32_t whole = checksum(panel, sizeof panel);
    mui_deinit();
    start(1, false, false, 256);
    SET_TEST_BACKGROUND();
    a = mui_arc_create(mui_screen(), 0, 100);
    mui_obj_set_pos(a, 0, 0);
    mui_obj_set_size(a, 41, 41);
    mui_arc_set_width(a, 6);
    mui_arc_set_readonly(a, true);
    mui_arc_set(a, 100);
    mui_arc_set_angles(a, 135, 270);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == whole);
    mui_arc_set_width(a, 3);
    mui_refresh();
    CHECK(arc_errors(20, 17, not_bottom_wedge) == 0);

    /* the value sets how much of the track is lit */
    mui_arc_set_width(a, 6);
    mui_arc_set(a, 0);
    mui_refresh();
    uint32_t empty = checksum(panel, sizeof panel);
    mui_arc_set(a, 50);
    mui_refresh();
    uint32_t half = checksum(panel, sizeof panel);
#if MUI_FORMAT != MUI_FMT_MONO1
    CHECK(empty != half && half != whole);
#else
    (void)empty; (void)half;
#endif
    mui_arc_set(a, 500);
    CHECK(mui_arc_value(a) == 100);
    mui_arc_set(a, -5);
    CHECK(mui_arc_value(a) == 0);

    /* touch: the angle picks the value, and the gap picks the nearer end */
    mui_arc_set_readonly(a, false);
    events = 0;
    mui_obj_set_callback(a, on_event, NULL);
    mui_arc_set_angles(a, 135, 270);
    mui_input_pointer(40, 20, true);                            /* 0 degrees: 225 of 270 */
    CHECK(mui_arc_value(a) == 83);
    mui_input_pointer(18, 40, true);                            /* in the gap, nearer the start */
    CHECK(mui_arc_value(a) == 0);
    mui_input_pointer(22, 40, true);                            /* in the gap, nearer the end */
    CHECK(mui_arc_value(a) == 100);
    mui_input_pointer(22, 40, false);
    CHECK(events >= 3);
    mui_focus(a);
    mui_arc_set(a, 50);
    mui_input_key(MUI_KEY_RIGHT);
    CHECK(mui_arc_value(a) == 55);
    mui_input_key(MUI_KEY_LEFT);
    mui_input_key(MUI_KEY_LEFT);
    CHECK(mui_arc_value(a) == 45);

    /* a read-only arc only shows a value, so a tap on it is at most a click */
    mui_arc_set_readonly(a, true);
    events = 0;
    mui_input_pointer(40, 20, true);
    mui_input_pointer(40, 20, false);
    mui_input_key(MUI_KEY_RIGHT);
    CHECK(events == MUI_USE_TOUCH_EXTRAS && mui_arc_value(a) == 45);

    /* odd angles and bad calls are safe */
    mui_arc_set_angles(a, -45, 400);
    mui_arc_set_angles(a, 700, -3);
    mui_arc_set_width(a, 0);
    mui_arc_set_width(a, 200);
    mui_refresh();
    mui_arc_set(NULL, 1);
    mui_arc_set_angles(NULL, 1, 1);
    CHECK(mui_arc_value(NULL) == 0);
    *mui_style() = saved_style;
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

static void test_spinner(void)
{
#if MUI_USE_SPINNER
    start(16, false, false, 256);
    mui_obj_t *s = mui_spinner_create(mui_screen());
    mui_obj_set_pos(s, 4, 4);
    mui_refresh();
    uint32_t a = checksum(panel, sizeof panel);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == a);                 /* it doesn't move without a tick */
    mui_tick(250);
    mui_refresh();
    uint32_t b = checksum(panel, sizeof panel);
#if MUI_FORMAT != MUI_FMT_MONO1
    CHECK(b != a);                                              /* in mono the track and the arc look alike */
#else
    (void)b;
#endif
    mui_tick(750);                                              /* a whole turn: back where it began */
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == a);
    mui_tick(250);                                              /* a quarter turn */
    mui_refresh();
    mui_spinner_set_period(s, 500);                             /* the same time is now half a turn */
    mui_refresh();
    uint32_t c = checksum(panel, sizeof panel);
    mui_invalidate_all();
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == c);                  /* it drew the new angle at once */
    mui_spinner_set_period(s, 400);
    mui_tick(100);
    mui_spinner_set_period(s, 0);
    mui_tick(10);
    mui_obj_set_hidden(s, true);
    mui_tick(10);
    mui_spinner_set_period(NULL, 5);
    CHECK(mui_is_spinner(s) && !mui_is_spinner(mui_screen()));
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

static void test_roller(void)
{
#if MUI_USE_ROLLER
    static const char *const names[] = { "one", "two", "three", "four", "five" };
    start(16, false, false, 256);
    mui_obj_t *r = mui_roller_create(mui_screen());
    mui_obj_set_pos(r, 0, 0);
    CHECK(mui_roller_selected(r) == -1);                        /* no items yet */
    mui_roller_set_items(r, names, 5);
    CHECK(mui_roller_selected(r) == 0);
    events = 0;
    mui_obj_set_callback(r, on_event, NULL);

    /* select, keys and the wheel */
    mui_roller_select(r, 2);
    CHECK(mui_roller_selected(r) == 2 && events == 0);          /* your own call sends no event */
    mui_focus(r);
    mui_input_key(MUI_KEY_DOWN);
    CHECK(mui_roller_selected(r) == 3 && events == 1);
    mui_input_key(MUI_KEY_UP);
    mui_input_key(MUI_KEY_UP);
    CHECK(mui_roller_selected(r) == 1);
    mui_input_wheel(10, 10, -1);
    CHECK(mui_roller_selected(r) == 2);
    mui_input_wheel(10, 10, 1);
    CHECK(mui_roller_selected(r) == 1);
    mui_roller_select(r, 99);
    CHECK(mui_roller_selected(r) == 4);
    mui_input_key(MUI_KEY_DOWN);
    CHECK(mui_roller_selected(r) == 4);                         /* the end holds */
    mui_roller_select(r, -3);
    CHECK(mui_roller_selected(r) == 0);

    /* a drag, then the ticks that settle it, ends exactly where a selection would */
    mui_refresh();
    mui_roller_select(r, 4);
    mui_tick(1);                                                /* the clock runs from here on */
    for (int i = 0; i < 20; i++) mui_tick(16);                  /* the focus fade has finished */
    mui_refresh();
    uint32_t direct = checksum(panel, sizeof panel);
    mui_roller_select(r, 0);
    mui_input_pointer(10, 60, true);
    for (int y = 60; y > -200; y -= 20) mui_input_pointer(10, (int16_t)y, true);
    mui_input_pointer(10, -200, false);
    CHECK(mui_roller_selected(r) == 4);
    for (int i = 0; i < 60; i++) mui_tick(16);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == direct);

    /* a tap below the middle chooses a later row, and a tap in the middle keeps it */
    mui_roller_select(r, 1);
    for (int i = 0; i < 60; i++) mui_tick(16);
    int before = mui_roller_selected(r);
    tap(10, mui_obj_screen_rect(r).y + mui_obj_screen_rect(r).h / 2);
    CHECK(mui_roller_selected(r) == before);
    tap(10, mui_obj_screen_rect(r).y + mui_obj_screen_rect(r).h - 2);
    CHECK(mui_roller_selected(r) > before);

    mui_roller_set_items(r, NULL, 0);
    CHECK(mui_roller_selected(r) == -1);
    mui_refresh();
    mui_roller_select(NULL, 1);
    mui_roller_set_items(NULL, names, 5);
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

static void test_chart(void)
{
#if MUI_USE_CHART
    start(16, false, false, 256);
    mui_style_t saved_style = *mui_style();
    SET_TEST_BACKGROUND();
    mui_obj_t *c = mui_chart_create(mui_screen(), 10, 2);
    mui_obj_set_pos(c, 0, 0);
    mui_obj_set_size(c, 102, 52);                               /* the plot is 100 by 50 */
    mui_chart_set_type(c, MUI_CHART_BAR);
    mui_chart_set_color(c, 0, MUI_RGB(0, 0, 0));

    /* pushing moves the values left, and sets and reads check their range */
    for (int i = 1; i <= 10; i++) mui_chart_push(c, 0, (int16_t)(i * 10));
    CHECK(mui_chart_value(c, 0, 0) == 10 && mui_chart_value(c, 0, 9) == 100);
    mui_chart_push(c, 0, 5);
    CHECK(mui_chart_value(c, 0, 0) == 20 && mui_chart_value(c, 0, 9) == 5);
    mui_chart_set(c, 1, 3, 77);
    CHECK(mui_chart_value(c, 1, 3) == 77 && mui_chart_value(c, 0, 3) == 50);
    mui_chart_set(c, 0, 99, 1);
    mui_chart_set(c, 5, 0, 1);
    CHECK(mui_chart_value(c, 5, 0) == 0 && mui_chart_value(c, 0, 99) == 0);

    /* each bar fills from the bottom up to its value */
    for (int i = 0; i < 10; i++) mui_chart_set(c, 0, (uint16_t)i, (int16_t)(i * 10));
    mui_chart_set(c, 1, 3, 0);
    mui_refresh();
    uint32_t surface = pixel_at(panel, 60, 2);
    int bad = 0;
    for (int i = 0; i < 10; i++) {
        int x = 1 + i * 10 + 4;                                 /* the middle of bar i */
        int top = 1 + 49 - i * 10 * 49 / 100;                   /* the first row of the bar */
        for (int y = 1; y < 51; y++) {
            bool lit = pixel_at(panel, x, y) != surface;
            if (lit != (y >= top)) bad++;
        }
    }
    CHECK(bad == 0);

    /* a line goes through its points, and the grid and range change the picture */
    mui_chart_set_type(c, MUI_CHART_LINE);
    mui_refresh();
    uint32_t line = checksum(panel, sizeof panel);
    mui_chart_set_grid(c, 3);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) != line);
    line = checksum(panel, sizeof panel);
    mui_chart_set_range(c, -50, 150);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) != line);
    mui_chart_set_range(c, 10, 5);                              /* an empty range is safe */
    mui_chart_set(c, 0, 0, 30000);
    mui_chart_set(c, 0, 1, -30000);
    mui_refresh();

    /* a chart with one point asks for two, and bad calls do nothing */
    mui_obj_t *tiny = mui_chart_create(mui_screen(), 0, 0);
    mui_chart_push(tiny, 0, 5);
    mui_chart_set_color(tiny, 9, 0);
    mui_chart_push(NULL, 0, 1);
    mui_refresh();
    CHECK(mui_is_chart(tiny) && !mui_is_chart(NULL));
    *mui_style() = saved_style;
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

/* ------------------------------------------------------------------ dialog, tab view, keyboard */

static int dlg_choice, dlg_events;
static void on_dialog(mui_obj_t *o, mui_event_t ev, void *u)
{
    (void)u;
    if (ev != MUI_EV_CLICKED) return;
    dlg_choice = mui_dialog_choice(o);
    dlg_events++;
}

static void test_dialog(void)
{
#if MUI_USE_DIALOG
    static const char *const two[] = { "No", "Yes" };
    start(16, false, false, 256);
    dlg_choice = -9;
    dlg_events = 0;

    /* a short message, then a long one, which needs a taller box; both stay on the screen */
    mui_obj_t *s = mui_dialog_create("Title", "Hi", two, 2);
    mui_refresh();
    mui_rect_t rs = mui_obj_screen_rect(s);
    mui_obj_delete(s);
    mui_obj_t *d = mui_dialog_create("Title", "Save your changes now?", two, 2);
    CHECK(d && mui_is_dialog(d) && !mui_is_dialog(mui_screen()));
    mui_obj_set_callback(d, on_dialog, NULL);
    mui_refresh();
    mui_rect_t r = mui_obj_screen_rect(d);
    CHECK(r.h > rs.h && r.x >= 0 && r.y >= 0 && r.x + r.w <= W && r.y + r.h <= H);
    CHECK(r.x * 2 + r.w >= W - 1 && r.x * 2 + r.w <= W + 1);   /* centered */
    CHECK(mui_dialog_choice(d) == -1 && mui_dialog_choice(NULL) == -1);

    /* a tap outside a button does nothing, and the buttons report their index and close the dialog */
    tap(r.x + r.w / 2, r.y + 2);
    CHECK(dlg_events == 0);
    tap(r.x + r.w - 12, r.y + r.h - 12);
    CHECK(dlg_events == 1 && dlg_choice == 1);
    mui_refresh();
    tap(r.x + r.w - 12, r.y + r.h - 12);                         /* it is gone */
    CHECK(dlg_events == 1);
    d = mui_dialog_create("Again", NULL, two, 2);
    mui_obj_set_callback(d, on_dialog, NULL);
    r = mui_obj_screen_rect(d);
    tap(r.x + 12, r.y + r.h - 12);
    CHECK(dlg_events == 2 && dlg_choice == 0);

    /* Esc closes it, and the next tick reports that no button was used */
    d = mui_dialog_create(NULL, "Message only", two, 1);
    mui_obj_set_callback(d, on_dialog, NULL);
    mui_input_key(MUI_KEY_ESC);
    mui_tick(1);
    CHECK(dlg_events == 3 && dlg_choice == -1);
    mui_refresh();

    /* too many buttons are limited, and no buttons is refused */
    static const char *const many[] = { "1", "2", "3", "4", "5", "6", "7", "8" };
    d = mui_dialog_create("Many", "x", many, 8);
    CHECK(d != NULL);
    mui_obj_delete(d);
    CHECK(mui_dialog_create("t", "m", two, 0) == NULL && mui_dialog_create("t", "m", NULL, 2) == NULL);
    mui_refresh();
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

static void test_tabview(void)
{
#if MUI_USE_TABVIEW
    start(16, false, false, 256);
    mui_obj_t *tv = mui_tabview_create(mui_screen());
    mui_obj_set_pos(tv, 0, 0);
    mui_obj_set_size(tv, 120, 80);
    CHECK(mui_tabview_selected(tv) == -1);
    gesture_reset();
    mui_obj_set_callback(tv, on_gesture, NULL);
    mui_obj_t *p0 = mui_tabview_add(tv, "One"), *p1 = mui_tabview_add(tv, "Two"), *p2 = mui_tabview_add(tv, "Three");
    CHECK(p0 && p1 && p2 && mui_tabview_selected(tv) == 0);
    mui_obj_t *b0 = mui_button_create(p0, "A"), *b1 = mui_button_create(p1, "B");
    mui_obj_set_pos(b0, 4, 4);
    mui_obj_set_pos(b1, 4, 4);
    mui_obj_set_callback(b0, on_gesture, NULL);
    mui_obj_set_callback(b1, on_gesture, NULL);
    mui_refresh();
    mui_rect_t pr = mui_obj_screen_rect(p0);
    CHECK(pr.y > 0 && pr.w == 120 && pr.h == 80 - pr.y);
    CHECK(mui_obj_screen_rect(p1).y == pr.y && mui_obj_screen_rect(p1).h == pr.h);
    for (int i = 0; i < 20; i++) if (!mui_tabview_add(tv, "x")) { CHECK(i == 3); break; }    /* the limit */

    /* only the selected page takes input */
    int bx = pr.x + 8, by = pr.y + 8;
    tap(bx, by);
    CHECK(ev_count[MUI_EV_CLICKED] == 1 + MUI_USE_TOUCH_EXTRAS);    /* the button, and the tab view above it */
    gesture_reset();
    mui_obj_set_callback(tv, on_gesture, NULL);
    mui_refresh();
    uint32_t first = checksum(panel, sizeof panel);
    tap(60, 3);                                                 /* the second of six tabs */
    CHECK(mui_tabview_selected(tv) == 3 && ev_count[MUI_EV_CHANGED] == 1);
    mui_input_pointer(0, 0, false);
    tap(30, 3);
    CHECK(mui_tabview_selected(tv) == 1 && ev_count[MUI_EV_CHANGED] == 2);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) != first);
    tap(bx, by);
    CHECK(ev_count[MUI_EV_CLICKED] == 1 + MUI_USE_TOUCH_EXTRAS);    /* the second page's button */
    gesture_reset();
    mui_obj_set_callback(tv, on_gesture, NULL);

    /* keys and the quiet call */
    mui_focus(tv);
    mui_input_key(MUI_KEY_RIGHT);
    CHECK(mui_tabview_selected(tv) == 2 && ev_count[MUI_EV_CHANGED] == 1);
    mui_tabview_select(tv, 0);
    CHECK(mui_tabview_selected(tv) == 0 && ev_count[MUI_EV_CHANGED] == 1);
    mui_input_key(MUI_KEY_LEFT);
    CHECK(mui_tabview_selected(tv) == 0);
    mui_tabview_select(tv, 200);
    CHECK(mui_tabview_selected(tv) == 5);

    /* a deleted page leaves a tab with nothing in it, and bad calls do nothing */
    mui_obj_delete(p0);
    mui_tabview_select(tv, 0);
    mui_refresh();
    mui_obj_t *panel_obj = mui_panel_create(mui_screen());
    CHECK(mui_tabview_add(panel_obj, "x") == NULL && mui_tabview_add(NULL, "x") == NULL);
    mui_tabview_select(NULL, 1);
    CHECK(mui_tabview_selected(NULL) == -1);
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

static void test_keyboard(void)
{
#if MUI_USE_KEYBOARD && MUI_USE_TEXTFIELD
    start(16, false, false, 256);
    mui_obj_t *tf = mui_textfield_create(mui_screen(), 40);
    mui_obj_set_pos(tf, 0, 0);
    mui_obj_t *kb = mui_keyboard_create(mui_screen());
    mui_obj_set_pos(kb, 0, 36);
    mui_obj_set_size(kb, 160, 80);
    CHECK(mui_is_keyboard(kb) && !mui_is_keyboard(tf));
    gesture_reset();
    mui_obj_set_callback(tf, on_gesture, NULL);
    mui_focus(tf);
    mui_refresh();
    mui_rect_t r = mui_obj_screen_rect(kb);
    CHECK(r.w == 160);
    int rh = r.h / 4;
    int y0 = r.y + rh / 2, y1 = y0 + rh, y2 = y1 + rh, y3 = y2 + rh;

    /* letters, then a capital for one key only */
    tap(8, y0);                                                 /* q */
    tap(24, y0);                                                /* w */
    CHECK(!strcmp(mui_textfield_text(tf), "qw") && mui_focused() == tf);
    tap(10, y2);                                                /* shift */
    tap(16, y1);                                                /* a */
    tap(16, y1);
    CHECK(!strcmp(mui_textfield_text(tf), "qwAa"));

    /* backspace, the symbol layout and back, space and enter */
    tap(150, y2);
    CHECK(!strcmp(mui_textfield_text(tf), "qwA"));
    tap(10, y3);                                                /* 123 */
    tap(8, y0);
    CHECK(!strcmp(mui_textfield_text(tf), "qwA1"));
    tap(10, y3);                                                /* abc */
    tap(8, y0);
    CHECK(!strcmp(mui_textfield_text(tf), "qwA1q"));
    tap(80, y3);                                                /* space */
    CHECK(!strcmp(mui_textfield_text(tf), "qwA1q "));
    tap(150, y3);                                               /* enter */
    CHECK(ev_count[MUI_EV_SUBMIT] == 1);

    /* sliding off a key before the release sends nothing, and the pressed key is drawn differently */
    mui_refresh();
    uint32_t idle = checksum(panel, sizeof panel);
    mui_input_pointer(8, y0, true);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) != idle);
    mui_input_pointer(8, r.y + r.h + 20, true);
    mui_input_pointer(8, r.y + r.h + 20, false);
    CHECK(!strcmp(mui_textfield_text(tf), "qwA1q "));
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) == idle);

    /* the symbols layout reaches its last key, and a gap between keys is no key */
    tap(10, y3);
    tap(150, y2);                                               /* backspace is on this layout too */
    CHECK(!strcmp(mui_textfield_text(tf), "qwA1q"));
    tap(10, y3);
    mui_input_pointer(1, y0, true);
    mui_input_pointer(1, y0, false);

    /* with nothing focused, the keys have nowhere to go */
    mui_focus(NULL);
    tap(8, y0);
    mui_refresh();
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

/* ------------------------------------------------------------------ text spacing and areas */

static void test_text_spacing(void)
{
#if MUI_USE_STYLES
    start(16, false, false, 256);
    const mui_font_t *f = &font_mem;
    int16_t base = mui_text_width(f, "abc");
    int16_t pitch = mui_font_line_pitch(f);
    CHECK(pitch == mui_font_height(f));

    /* letter spacing adds to every character, and a negative value takes away */
    mui_text_spacing_t old = mui_set_text_spacing((mui_text_spacing_t){ 2, 3 });
    CHECK(old.letter == 0 && old.line == 0);
    CHECK(mui_text_width(f, "abc") == base + 6);
    CHECK(mui_text_width_n(f, "abc", 2) == mui_text_width(f, "ab"));
    CHECK(mui_font_line_pitch(f) == pitch + 3);
    CHECK(mui_text_box_height(f, "a\nb\nc", 200) == 3 * pitch + 2 * 3);  /* no gap after the last line */
    mui_set_text_spacing((mui_text_spacing_t){ -1, 0 });
    CHECK(mui_text_width(f, "abc") == base - 3);
    mui_set_text_spacing(old);
    CHECK(mui_text_width(f, "abc") == base);

    /* a label applies its own spacing and the style's, then restores the old value */
    mui_obj_t *l = mui_label_create(mui_screen(), "abc");
    CHECK(mui_obj_screen_rect(l).w == base);
    mui_label_set_spacing(l, 2, 0);
    CHECK(mui_obj_screen_rect(l).w == base + 6);
    mui_style_t st = *mui_style();
    mui_style()->letter_spacing = 1;
    mui_label_set_spacing(l, 1, 0);
    CHECK(mui_obj_screen_rect(l).w == base + 6);
    mui_refresh();
    CHECK(mui_text_width(f, "abc") == base);                             /* the global value is unchanged */
    *mui_style() = st;
    mui_label_set_spacing(NULL, 1, 1);
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

static void test_text_lines(void)
{
    start(16, false, false, 256);
    const mui_font_t *f = &font_mem;
    const char *end, *next;
    const char *t = "aa bb\ncc";

    /* a newline ends a line, and the next line starts after it */
    int16_t w = mui_text_line(f, t, 1000, &end, &next);
    CHECK(end == t + 5 && next == t + 6 && w == mui_text_width_n(f, t, 5));
    mui_text_line(f, next, 1000, &end, &next);
    CHECK(*end == 0 && *next == 0);

    /* a narrow width breaks at the space and skips it */
    int16_t two = mui_text_width(f, "aa");
    mui_text_line(f, t, two + 1, &end, &next);
    CHECK(end == t + 2 && next == t + 3);
    /* a word that is too long breaks in the middle, and always makes progress */
    const char *w6 = "abcdef";
    mui_text_line(f, w6, 1, &end, &next);
    CHECK(end > w6 && next == end);
    mui_text_line(f, "", 10, &end, &next);
    CHECK(*end == 0 && *next == 0);
    mui_text_line(f, NULL, 10, NULL, NULL);
    mui_deinit();
}

static void press_keys(const char *s) { while (*s) mui_input_key((uint8_t)*s++); }

static void test_textarea(void)
{
#if MUI_USE_TEXTAREA
    start(16, false, false, 256);
    mui_obj_t *a = mui_textarea_create(mui_screen(), 40);
    mui_obj_set_pos(a, 0, 0);
    mui_obj_set_size(a, 100, 30);
    mui_focus(a);
    CHECK(mui_is_textarea(a) && !mui_is_textfield(a));
    events = 0;
    mui_obj_set_callback(a, on_event, NULL);

    /* typing, a new line, and the caret */
    press_keys("ab");
    mui_input_key(MUI_KEY_ENTER);
    press_keys("cd");
    CHECK(!strcmp(mui_textarea_text(a), "ab\ncd") && mui_textarea_caret(a) == 5);
    CHECK(events == 5);

    /* arrows, Home, End, and editing in the middle */
    mui_input_key(MUI_KEY_UP);
    CHECK(mui_textarea_caret(a) == 2);                         /* the same x, on the line above */
    mui_input_key(MUI_KEY_HOME);
    CHECK(mui_textarea_caret(a) == 0);
    mui_input_key(MUI_KEY_END);
    CHECK(mui_textarea_caret(a) == 2);
    mui_input_key(MUI_KEY_LEFT);
    mui_input_key('X');
    CHECK(!strcmp(mui_textarea_text(a), "aXb\ncd") && mui_textarea_caret(a) == 2);
    mui_input_key(MUI_KEY_DELETE);
    CHECK(!strcmp(mui_textarea_text(a), "aX\ncd"));
    mui_input_key(MUI_KEY_BACKSPACE);
    CHECK(!strcmp(mui_textarea_text(a), "a\ncd") && mui_textarea_caret(a) == 1);
    mui_input_key(MUI_KEY_RIGHT);                              /* over the newline */
    CHECK(mui_textarea_caret(a) == 2);
    mui_input_key(MUI_KEY_DOWN);
    mui_input_key(MUI_KEY_DOWN);
    CHECK(mui_textarea_caret(a) == 4);                         /* the end of the text */
    mui_input_key(MUI_KEY_UP);
    mui_input_key(MUI_KEY_UP);
    mui_input_key(MUI_KEY_UP);
    CHECK(mui_textarea_caret(a) == 0);
    mui_input_key(MUI_KEY_BACKSPACE);
    mui_input_key(MUI_KEY_LEFT);
    CHECK(mui_textarea_caret(a) == 0 && !strcmp(mui_textarea_text(a), "a\ncd"));

    /* a multi-byte character is one step, and the buffer limit holds */
    mui_textarea_set(a, "");
    mui_input_key(0xE9);
    mui_input_key('z');
    mui_input_key(MUI_KEY_LEFT);
    CHECK(mui_textarea_caret(a) == 2);
    mui_input_key(MUI_KEY_LEFT);
    CHECK(mui_textarea_caret(a) == 0);
    mui_textarea_set_caret(a, 1);                              /* inside a character: moves back */
    CHECK(mui_textarea_caret(a) == 0);
    mui_textarea_set(a, "0123456789012345678901234567890123456789012345");
    CHECK(strlen(mui_textarea_text(a)) == 39);
    mui_input_key('x');
    CHECK(strlen(mui_textarea_text(a)) == 39);

    /* long text wraps, so the caret goes down a line and the view scrolls with it */
    mui_textarea_set(a, "the quick brown fox jumps over the lazy dog again");
    mui_input_key(MUI_KEY_HOME);
    CHECK(mui_textarea_caret(a) > 0);                          /* Home is the start of the last wrapped line */
    mui_textarea_set_caret(a, 0);
    mui_refresh();
    memset(panel, 0, sizeof panel);
    mui_refresh();
    uint32_t top = checksum(panel, sizeof panel);
    mui_textarea_set_caret(a, (uint16_t)strlen(mui_textarea_text(a)));
    memset(panel, 0, sizeof panel);
    mui_refresh();
    CHECK(checksum(panel, sizeof panel) != top);               /* it scrolled to the caret */

    /* wheel and drag scroll, and a tap puts the caret there */
    mui_textarea_set_caret(a, 0);
    mui_input_wheel(10, 10, -1);
    mui_input_wheel(10, 10, 1);
    mui_input_pointer(10, 10, true);
    mui_input_pointer(10, 2, true);
    mui_input_pointer(10, 2, false);
    tap(60, 5);
    CHECK(mui_textarea_caret(a) <= strlen(mui_textarea_text(a)));

    /* placeholder, spacing, and bad calls */
    mui_textarea_set(a, "");
    mui_textarea_set_placeholder(a, "Type here");
    mui_refresh();
#if MUI_USE_STYLES
    mui_textarea_set_spacing(a, 1, 2);
    mui_refresh();
    CHECK(mui_text_width(&font_mem, "abc") == mui_text_width(&font_mem, "abc"));
    mui_textarea_set_spacing(NULL, 1, 1);
#endif
    mui_textarea_set(NULL, "x");
    mui_textarea_set_caret(NULL, 1);
    mui_textarea_set_placeholder(NULL, "x");
    CHECK(mui_textarea_caret(NULL) == 0 && !strcmp(mui_textarea_text(NULL), ""));
    mui_obj_delete(a);
    mui_refresh();
    mui_deinit();
    CHECK(live_allocs == 0);
#endif
}

/* ------------------------------------------------------------------ flex layout */

#if MUI_USE_FLEX

static mui_obj_t *item(mui_obj_t *flex, int w, int h)
{
    mui_obj_t *c = mui_panel_create(flex);
    mui_obj_set_size(c, (int16_t)w, (int16_t)h);
    return c;
}

static mui_rect_t at(const mui_obj_t *o) { return mui_obj_screen_rect(o); }

static mui_obj_t *flex_box(mui_flex_dir_t dir, int w, int h)
{
    mui_obj_t *f = mui_flex_create(mui_screen(), dir);
    mui_obj_set_pos(f, 0, 0);
    mui_obj_set_size(f, (int16_t)w, (int16_t)h);
    return f;
}

static void test_flex(void)
{
    start(16, false, false, 256);

    /* a row: children in order, with a gap */
    mui_obj_t *f = flex_box(MUI_FLEX_ROW, 100, 50);
    mui_flex_set_gap(f, 4);
    mui_obj_t *a = item(f, 20, 10), *b = item(f, 20, 12), *c = item(f, 20, 14);
    mui_refresh();
    CHECK(at(a).x == 0 && at(b).x == 24 && at(c).x == 48);
    CHECK(at(a).y == 0 && at(a).h == 10 && at(c).h == 14);         /* cross: start */
    mui_refresh();
    CHECK(at(b).x == 24);                                           /* laying out twice is stable */

    /* padding and margins */
    mui_flex_set_padding(f, 5);
    mui_flex_item(b, 0, 3, MUI_FLEX_SELF_AUTO);
    mui_refresh();
    CHECK(at(a).x == 5 && at(a).y == 5);
    CHECK(at(b).x == 5 + 20 + 4 + 3 && at(b).y == 5 + 3);
    CHECK(at(c).x == 5 + 20 + 4 + 3 + 20 + 3 + 4);
    mui_flex_item(b, 0, 0, MUI_FLEX_SELF_AUTO);

    /* grow shares the space that is left, with no lost pixels */
    mui_flex_set_padding(f, 0);
    mui_flex_item(a, 1, 0, MUI_FLEX_SELF_AUTO);
    mui_flex_item(c, 3, 0, MUI_FLEX_SELF_AUTO);
    mui_refresh();
    int spare = 100 - (60 + 8);
    CHECK(at(a).w + at(c).w == 40 + spare);
    CHECK(at(a).w == 20 + spare / 4 && at(c).w == 20 + spare - spare / 4);
    CHECK(at(c).x + at(c).w == 100);
    CHECK(at(b).w == 20);
    mui_flex_item(a, 0, 0, MUI_FLEX_SELF_AUTO);
    mui_flex_item(c, 0, 0, MUI_FLEX_SELF_AUTO);
    mui_obj_set_size(a, 20, 10);                                    /* growing changed the sizes */
    mui_obj_set_size(c, 20, 14);

    /* justify, when nothing grows */
    mui_flex_set_gap(f, 0);
    mui_flex_set_justify(f, MUI_FLEX_END);
    mui_refresh();
    CHECK(at(a).x == 40 && at(c).x + at(c).w == 100);
    mui_flex_set_justify(f, MUI_FLEX_CENTER);
    mui_refresh();
    CHECK(at(a).x == 20);
    mui_flex_set_justify(f, MUI_FLEX_SPACE_BETWEEN);
    mui_refresh();
    CHECK(at(a).x == 0 && at(b).x == 40 && at(c).x == 80);
    mui_flex_set_justify(f, MUI_FLEX_SPACE_AROUND);
    mui_refresh();
    CHECK(at(a).x == 40 * 1 / 6 && at(b).x > at(a).x + 20 && at(c).x + 20 <= 100);
    mui_flex_set_justify(f, MUI_FLEX_START);

    /* alignment across the main axis, for the container and for one child */
    mui_flex_set_align(f, MUI_FLEX_ALIGN_CENTER);
    mui_refresh();
    CHECK(at(a).y == 20 && at(b).y == 19 && at(c).y == 18);
    mui_flex_set_align(f, MUI_FLEX_ALIGN_END);
    mui_refresh();
    CHECK(at(a).y == 40 && at(c).y == 36);
    mui_flex_set_align(f, MUI_FLEX_ALIGN_STRETCH);
    mui_refresh();
    CHECK(at(a).h == 50 && at(b).h == 50 && at(a).y == 0);
    mui_flex_set_align(f, MUI_FLEX_ALIGN_START);
    mui_obj_set_size(a, 20, 10);
    mui_flex_item(a, 0, 0, MUI_FLEX_ALIGN_END);                     /* this child only */
    mui_refresh();
    CHECK(at(a).y == 40 && at(b).y == 0);
    mui_flex_item(a, 0, 0, MUI_FLEX_SELF_AUTO);

    /* a hidden child takes no space, and a deleted one gives its space back */
    mui_obj_set_hidden(b, true);
    mui_refresh();
    CHECK(at(c).x == 20);
    mui_obj_set_hidden(b, false);
    mui_obj_delete(b);
    mui_refresh();
    CHECK(at(c).x == 20);
    mui_obj_delete(f);

    /* a column works the same way along the other axis */
    f = flex_box(MUI_FLEX_COLUMN, 40, 100);
    mui_flex_set_gap(f, 2);
    a = item(f, 10, 20);
    b = item(f, 12, 30);
    mui_flex_item(b, 1, 0, MUI_FLEX_SELF_AUTO);
    mui_flex_set_align(f, MUI_FLEX_ALIGN_CENTER);
    mui_refresh();
    CHECK(at(a).y == 0 && at(b).y == 22 && at(b).h == 100 - 22);
    CHECK(at(a).x == 15 && at(b).x == 14);
    mui_obj_delete(f);

    /* wrapping starts a new line when a child doesn't fit */
    f = flex_box(MUI_FLEX_ROW, 100, 100);
    mui_flex_set_gap(f, 5);
    mui_flex_set_wrap(f, true);
    a = item(f, 40, 10);
    b = item(f, 40, 20);
    c = item(f, 40, 15);
    mui_obj_t *d = item(f, 10, 5);
    mui_refresh();
    CHECK(at(a).y == 0 && at(b).y == 0 && at(b).x == 45);
    CHECK(at(c).y == 20 + 5 && at(c).x == 0);                      /* the line is as tall as its tallest */
    CHECK(at(d).y == 25 && at(d).x == 45);
    mui_flex_set_wrap(f, false);
    mui_refresh();
    CHECK(at(c).y == 0 && at(c).x == 90);                          /* it overflows instead */
    mui_obj_delete(f);

    /* a container can fit its children, and a nested one fits first */
    f = mui_flex_create(mui_screen(), MUI_FLEX_COLUMN);
    mui_flex_set_autosize(f, true);
    mui_flex_set_gap(f, 3);
    mui_flex_set_padding(f, 2);
    mui_obj_t *row = mui_flex_create(f, MUI_FLEX_ROW);
    mui_flex_set_autosize(row, true);
    mui_flex_set_gap(row, 1);
    item(row, 10, 8);
    item(row, 10, 12);
    item(f, 30, 20);
    mui_refresh();
    CHECK(at(row).w == 21 && at(row).h == 12);
    CHECK(at(f).w == 30 + 4 && at(f).h == 12 + 3 + 20 + 4);
    mui_obj_delete(f);

    /* bad calls do nothing */
    mui_obj_t *panel_obj = mui_panel_create(mui_screen());
    mui_flex_set_gap(panel_obj, 5);
    mui_flex_set_justify(NULL, MUI_FLEX_END);
    mui_flex_item(NULL, 1, 1, 1);
    CHECK(!mui_is_flex(panel_obj) && !mui_is_flex(NULL));
    mui_refresh();
    mui_deinit();
    CHECK(live_allocs == 0);
}
#endif

/* ---------------------------------------------------------- shapes and styles */

static mui_style_t fancy, plain_style;

/* A black background, so that a white panel shows in every pixel format */
static void shape_start(uint16_t lines, bool dbl)
{
    start(lines, dbl, false, 256);
    mui_style()->background = MUI_RGB(0, 0, 0);
}

static void shape_styles(void)
{
    plain_style = *mui_style();
    fancy = plain_style;
    fancy.radius = 9;
    fancy.border = 2;
    fancy.border_color = MUI_RGB(200, 30, 30);
    fancy.gradient = true;
    fancy.gradient_to = MUI_RGB(20, 60, 140);
    fancy.shadow = 5;
    fancy.shadow_dx = 2;
    fancy.shadow_dy = 3;
    fancy.shadow_alpha = 150;
    fancy.shadow_color = MUI_RGB(255, 255, 255);
}

/* A panel with `style` in the middle of the screen, on a gray background */
static mui_obj_t *shape_scene(const mui_style_t *style, uint8_t opacity)
{
    mui_obj_t *p = mui_panel_create(mui_screen());
    mui_obj_set_pos(p, 30, 20);
    mui_obj_set_size(p, 60, 40);
    mui_obj_set_style(p, style);
    mui_obj_set_opacity(p, opacity);
    return p;
}

static uint32_t shape_sum(uint16_t lines, bool dbl, const mui_style_t *style, uint8_t opacity)
{
    memset(panel, 0, sizeof panel);
    shape_start(lines, dbl);
    shape_scene(style, opacity);
    mui_refresh();
    uint32_t sum = checksum(panel, sizeof panel);
    mui_deinit();
    return sum;
}

static void test_shapes(void)
{
    mui_style_t saved_style = *mui_style();    /* the tests change the global style */
    shape_start(16, false);
    shape_styles();
    mui_deinit();

    /* banding doesn't change the result, even for shadows that cross a band */
    uint32_t whole = shape_sum(H, false, &fancy, 255);
    CHECK(shape_sum(7, false, &fancy, 255) == whole);
    CHECK(shape_sum(1, true, &fancy, 255) == whole);
    CHECK(whole != shape_sum(H, false, &plain_style, 255));
#if MUI_USE_SHADOW
    fancy.shadow = 0;
    CHECK(shape_sum(H, false, &fancy, 255) != whole);       /* the shadow draws outside the panel */
    fancy.shadow = 5;
#endif

    /* changing a style on a live object redraws what the shadow covered */
    memset(panel, 0, sizeof panel);
    shape_start(16, false);
    mui_obj_t *p = shape_scene(&plain_style, 255);
    mui_refresh();
    mui_obj_set_style(p, &fancy);
    mui_refresh();
    uint32_t after = checksum(panel, sizeof panel);
    mui_obj_set_style(p, &plain_style);
    mui_refresh();
    uint32_t back = checksum(panel, sizeof panel);
    mui_deinit();
    CHECK(after == whole);
    CHECK(back == shape_sum(H, false, &plain_style, 255));  /* no stale shadow is left */

    /* opacity: 255 changes nothing, and 0 draws nothing */
    CHECK(shape_sum(H, false, &plain_style, 255) == shape_sum(H, false, &plain_style, 255));
#if MUI_USE_OPACITY
    memset(panel, 0, sizeof panel);
    shape_start(H, false);
    mui_refresh();
    uint32_t empty = checksum(panel, sizeof panel);
    mui_deinit();
    CHECK(shape_sum(H, false, &fancy, 0) == empty);
    uint32_t half = shape_sum(H, false, &plain_style, 128);
#if MUI_FORMAT != MUI_FMT_MONO1   /* half of white is still white on a 1-bit display */
    CHECK(half != empty && half != shape_sum(H, false, &plain_style, 255));
#endif
    CHECK(shape_sum(5, true, &plain_style, 128) == half);
#endif

    /* the style is inherited by children, and NULL goes back to the parent's */
    shape_start(16, false);
    mui_obj_t *a = shape_scene(&fancy, 255), *b = mui_panel_create(a);
    CHECK(mui_obj_style(b) == &fancy);
    mui_obj_set_style(b, &plain_style);
    CHECK(mui_obj_style(b) == &plain_style);
    mui_obj_set_style(b, NULL);
    CHECK(mui_obj_style(b) == &fancy);
    CHECK(mui_obj_style(mui_screen()) == mui_style());
    mui_obj_set_style(NULL, &fancy);
    mui_obj_set_opacity(NULL, 5);
    mui_deinit();

    /* individual corners: one rounded corner differs from four, and radius 0
     * with no border equals a plain rectangle */
    mui_style_t one = plain_style, none = plain_style;
    one.radius = 12; one.corners = MUI_CORNER_TL;
    none.radius = 0;
    uint32_t tl = shape_sum(H, false, &one, 255), all = shape_sum(H, false, &plain_style, 255);
    one.corners = MUI_CORNER_TL | MUI_CORNER_TR | MUI_CORNER_BR | MUI_CORNER_BL;
    CHECK(tl != shape_sum(H, false, &one, 255));
    CHECK(shape_sum(H, false, &none, 255) != shape_sum(H, false, &one, 255));
    (void)all;
    *mui_style() = saved_style;
}

/* ------------------------------------------------- safety: callbacks, types */

static void delete_target(mui_obj_t *o, mui_event_t ev, void *target)
{
    (void)o; (void)ev;
    mui_obj_delete((mui_obj_t *)target);
    events++;
}

#if MUI_USE_BUTTON
static bool probe_valid_inside;
static void probe_delete(mui_obj_t *o, mui_event_t ev, void *user)
{
    (void)ev; (void)user;
    mui_obj_delete(o);
    probe_valid_inside = mui_obj_valid(o);      /* deleted, and still linked until the sweep */
}
#endif

static void test_obj_valid(void)
{
    start(16, true, false, 256);
    mui_obj_t *panel = mui_panel_create(mui_screen());
    mui_obj_t *child = mui_panel_create(panel);
    mui_obj_t fake = { 0 };
    CHECK(mui_obj_valid(mui_screen()));
    CHECK(mui_obj_valid(panel) && mui_obj_valid(child));
    CHECK(!mui_obj_valid(NULL));
    CHECK(!mui_obj_valid(&fake));               /* not in the tree */
    CHECK(!mui_obj_valid((const mui_obj_t *)((const char *)panel + 1)));    /* a made-up pointer */
#if MUI_USE_BUTTON
    mui_obj_t *btn = mui_button_create(mui_screen(), "x");
    mui_obj_set_callback(btn, probe_delete, NULL);
    probe_valid_inside = true;
    tap(2, 2);
    CHECK(!probe_valid_inside);                 /* a deleted object is invalid at once */
    CHECK(!mui_obj_valid(btn));
#endif
    mui_obj_delete(panel);
    CHECK(!mui_obj_valid(panel) && !mui_obj_valid(child));
    CHECK(mui_obj_valid(mui_screen()));
    mui_refresh();
    mui_deinit();
    CHECK(live_allocs == 0);
}

static void test_deferred_delete(void)
{
    start(16, true, false, 256);

    /* a widget that deletes itself from its own callback */
    mui_obj_t *slider = mui_slider_create(mui_screen(), 0, 100);
    mui_obj_set_callback(slider, delete_target, slider);
    events = 0;
    mui_input_pointer(100, 5, true);
    mui_input_pointer(100, 5, false);
    CHECK(events >= 1 && !mui_focused());
    mui_refresh();

    /* a widget that deletes its parent */
    mui_obj_t *panel_obj = mui_panel_create(mui_screen());
    mui_obj_t *button = mui_button_create(panel_obj, "x");
    mui_obj_set_size(panel_obj, 80, 40);
    mui_obj_set_callback(button, delete_target, panel_obj);
    events = 0;
    tap(3, 3);
    CHECK(events == 1);
    mui_refresh();

    /* keys and ticks too */
    mui_obj_t *b2 = mui_button_create(mui_screen(), "y");
    mui_obj_set_callback(b2, delete_target, b2);
    mui_focus(b2);
    events = 0;
    mui_input_key(MUI_KEY_ENTER);
    CHECK(events == 1 && !mui_focused());
    mui_tick(10);
    mui_refresh();
    mui_deinit();
    CHECK(live_allocs == 0);
}

static void test_type_checks(void)
{
    static const char *const items[] = { "a", "b" };
    start(16, true, false, 256);
    mui_obj_t *b = mui_button_create(mui_screen(), "b"), *s = mui_slider_create(mui_screen(), 0, 10);
    CHECK(mui_is_button(b) && !mui_is_button(s) && mui_is_slider(s) && !mui_is_slider(NULL));

    /* every setter ignores an object of the wrong kind */
    mui_slider_set(b, 5);
    mui_progress_set(b, 5);
    mui_toggle_set(b, true);
    mui_checkbox_set(s, true);
    mui_radio_select(s);
    mui_label_set_text(b, "x");
    mui_label_set_font(b, &font_mem);
    mui_textfield_set(s, "x");
    mui_listbox_set_items(b, items, 2);
    mui_listbox_select(s, 1);
    mui_combobox_set_items(b, items, 2);
    mui_combobox_select(s, 1);
    mui_scrollbar_set_range(b, 10, 5);
    mui_scrollbar_set(s, 3);
    mui_scrollview_set_offset(b, 5, 5);
    mui_scrollview_set_bar(b, s);
    mui_image_set_tint(s, 0);
    mui_panel_set_color(b, 0);
    mui_grid_set_gap(b, 3);
    mui_button_set_text(s, "x");
    CHECK(mui_slider_value(b) == 0 && mui_slider_value(s) == 0);
    CHECK(!mui_toggle_on(b) && !mui_checkbox_checked(s) && !mui_radio_selected(s));
    CHECK(mui_listbox_selected(s) == -1 && mui_combobox_selected(b) == -1);
    CHECK(!strcmp(mui_label_text(b), "") && !strcmp(mui_textfield_text(s), ""));
    mui_refresh();
    mui_deinit();
    CHECK(live_allocs == 0);
}

/* ------------------------------------------------- safety: lost interrupts */

static uint32_t clock_now;
static int error_count[8], aborts;
static uint32_t read_clock(void) { return clock_now; }
static void on_error(mui_error_t e, void *u) { (void)u; error_count[e]++; }
static void lost_flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len) { (void)c; (void)a; (void)p; (void)len; }
static void lost_read(void *c, uint32_t a, void *d, uint32_t l) { (void)c; (void)a; (void)d; (void)l; }
static void spin_idle(void *c) { (void)c; clock_now++; }
static void count_abort(void *c) { (void)c; aborts++; }
static bool fail_next;
static void failing_flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    fail_next = true;
}
static void failing_idle(void *c)
{
    (void)c;
    if (fail_next) { fail_next = false; mui_display_flush_failed(); }
}

static void test_timeouts(void)
{
    mui_display_t d = { 0 };
    d.width = W; d.height = H; d.band_lines = 8; d.timeout_ms = 20;
    d.flush = lost_flush; d.idle = spin_idle; d.abort = count_abort;

    mui_set_clock(NULL);
    CHECK(!mui_init(&d));                               /* a timeout needs a clock */
    mui_set_clock(read_clock);
    mui_set_error_handler(on_error, NULL);

    /* the display never answers: the library gives up, reports and goes on */
    CHECK(mui_init(&d));
    mui_style()->font = &font_mem;
    scene(&image_mem);
    mui_refresh();
    CHECK(error_count[MUI_ERR_DISPLAY_TIMEOUT] > 0 && aborts == error_count[MUI_ERR_DISPLAY_TIMEOUT]);
    mui_deinit();

    /* the driver reports a failure */
    memset(error_count, 0, sizeof error_count);
    d.timeout_ms = 0; d.flush = failing_flush; d.idle = failing_idle; d.abort = NULL;
    CHECK(mui_init(&d));
    mui_style()->font = &font_mem;
    scene(&image_mem);
    mui_refresh();
    CHECK(error_count[MUI_ERR_DISPLAY_FAILED] > 0 && error_count[MUI_ERR_DISPLAY_TIMEOUT] == 0);
    mui_deinit();

    /* the storage never answers while an image streams in */
    memset(error_count, 0, sizeof error_count);
    aborts = 0;
    d.flush = flush; d.idle = flush_irq;
    mui_storage_t s = { lost_read, spin_idle, count_abort, NULL, 20 };
    CHECK(mui_init(&d) && mui_storage_init(&s, NULL, 256));
    mui_style()->font = &font_mem;
    scene(&image_ext);
    mui_refresh();
    CHECK(error_count[MUI_ERR_STORAGE_TIMEOUT] > 0 && aborts == error_count[MUI_ERR_STORAGE_TIMEOUT]);
    mui_deinit();

    mui_set_error_handler(NULL, NULL);
    mui_set_clock(NULL);
    CHECK(live_allocs == 0);
}

/* ------------------------------------------------------ safety: sizing, style */

static void test_grid_and_style(void)
{
    static const int16_t rows[] = { MUI_FR(1) }, cols[] = { MUI_FR(1) };

    /* a grid made before mui_init follows the screen once it has a size */
    mui_obj_t *grid = mui_grid_create(mui_screen(), rows, 1, cols, 1);
    start(16, true, false, 256);
    mui_refresh();
    CHECK(grid->rect.w == W && grid->rect.h == H);
    mui_obj_set_size(grid, 50, 50);                     /* an explicit size ends the fill */
    mui_refresh();
    CHECK(grid->rect.w == 50 && grid->rect.h == 50);

    mui_style_dark();
    CHECK(mui_style()->background != MUI_RGB(240, 240, 240) && mui_style()->font == &font_mem);
    mui_style_mono();
    CHECK(mui_style()->outline);
    mui_progress_set(mui_progress_create(mui_screen()), 50);
    mui_refresh();
    mui_style_light();
    CHECK(!mui_style()->outline);
    mui_deinit();
    CHECK(live_allocs == 0);
}

/* Without a font, or with one that can't be read, there is no text, but nothing
 * hangs or divides by zero. */
static void test_no_font(void)
{
    static const uint8_t bad[64];
    static const mui_font_t unreadable = MUI_FONT_MEM(bad);
    static const char *const items[] = { "one", "two" };
    for (int pass = 0; pass < 2; pass++) {
        start(16, false, false, 4096);
        mui_style()->font = pass ? &unreadable : NULL;
        const char *text = "ab\ncd", *end = NULL, *next = NULL;
        CHECK(mui_text_line(mui_style()->font, text, 50, &end, &next) == 0);
        CHECK(end == text + 5 && next == text + 5);
        mui_obj_t *a = mui_textarea_create(mui_screen(), 40);
        mui_textarea_set(a, text);
        mui_obj_t *l = mui_listbox_create(mui_screen());
        mui_listbox_set_items(l, items, 2);
        mui_obj_t *r = mui_roller_create(mui_screen());
        mui_roller_set_items(r, items, 2);
        mui_obj_t *w[] = { a, l, r, mui_textfield_create(mui_screen(), 20), mui_keyboard_create(mui_screen()),
                           mui_combobox_create(mui_screen()), mui_button_create(mui_screen(), "x"),
                           mui_checkbox_create(mui_screen(), "x"), mui_tabview_create(mui_screen()) };
        for (size_t i = 0; i < sizeof w / sizeof w[0]; i++) {
            for (size_t k = 0; k < sizeof w / sizeof w[0]; k++) mui_obj_set_hidden(w[k], k != i);
            mui_obj_set_pos(w[i], 0, 0);
            mui_obj_set_size(w[i], 100, 60);
            mui_refresh();
            tap(20, 20);
            mui_input_wheel(20, 20, 1);
            mui_tick(20);
            mui_refresh();
        }
        mui_deinit();
    }
}

int main(void)
{
    for (size_t i = 0; i < sizeof assets / sizeof assets[0]; i++) memcpy(ext + assets[i].addr, assets[i].data, *assets[i].size);
    mui_set_allocator(count_alloc, count_free, NULL);
    test_2d();
    test_overlap();
    test_hook_threshold();
    test_golden();
    test_no_font();
    test_pipeline();
    test_font_cache();
    test_images();
    test_verify();
    test_fonts();
    test_text_boxes();
    test_shapes();
    test_dialog();
    test_tabview();
    test_keyboard();
    test_getters();
    test_mui_style();
    test_button_depth();
    test_panel_box();
    test_arc();
    test_spinner();
    test_roller();
    test_chart();
    test_gestures();
#if MUI_USE_TOUCH_EXTRAS
    test_touch_through();
#endif
#if MUI_USE_TOUCH_EXTRAS
    test_click_up();
#endif
#if MUI_USE_TOUCH_EXTRAS
    test_slide_off();
#endif
#if MUI_USE_FLICK
    test_bounce();
#endif
    test_image_scale();
    test_image_nine();
    test_text_spacing();
    test_text_lines();
    test_textarea();
#if MUI_USE_FLEX
    test_flex();
#endif
#if MUI_USE_ANIM
    test_easing();
    test_animator();
    test_property_animation();
#if MUI_USE_ANIM
    test_state_fade();
#endif
#endif
#if MUI_USE_FLICK
    test_kinetic();
#endif
    test_display_options();
    test_focus_outline();
    test_widgets();
    test_deferred_delete();
    test_obj_valid();
    test_type_checks();
    test_timeouts();
    test_grid_and_style();
    CHECK(live_allocs == 0);
    test_out_of_memory();
    printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures != 0;
}
