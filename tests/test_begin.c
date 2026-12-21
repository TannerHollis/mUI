/* SPDX-License-Identifier: Apache-2.0 */
/* `mui_begin()`: memory from buffers, from an allocator, and from both.
 *
 * - The same screen draws the same pixels wherever its memory comes from.
 * - With every buffer given, the allocator is never called.
 * - `mui_deinit()` gives back everything, and starting again works.
 * - The screen's buffer is reused from one screen to the next, and a full one
 *   reports an error and recovers.
 * - A buffer is never written outside its bounds, whatever its alignment.
 * - Missing and small memory is refused, with an error. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui.h>

extern const uint8_t test_font[], test_rle[];
extern const size_t test_font_size, test_rle_size;

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

#define W 160
#define H 120
static uint8_t panel[MUI_STRIDE(W) * H];
static uint8_t ext[256 * 1024];
static int live, total;
static uint32_t biggest_band;
static mui_error_t last_error;
static int errors;

static void *count_alloc(size_t n)
{
    void *p = malloc(n);
    if (p) { memset(p, 0xA5, n); live++; total++; }
    return p;
}
static void count_free(void *p) { live--; free(p); }
static void on_error(mui_error_t error, void *user) { last_error = error; ++*(int *)user; }

static void flush(void *ctx, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)ctx;
    if (len > biggest_band) biggest_band = len;
    for (int y = 0; y < a->h; y++)
        memcpy(panel + (a->y + y) * MUI_STRIDE(W) + (uint32_t)a->x * MUI_BPP / 8, p + y * MUI_STRIDE(a->w), MUI_STRIDE(a->w));
    mui_display_flush_done();
}
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx;
    memcpy(dst, ext + addr, len);
    mui_storage_read_done();
}

static const mui_font_t font_mem = MUI_FONT_MEM(test_font);
static const mui_storage_t storage = { .read_async = read_async };

/* Bytes around each buffer, to see a write outside it */
#define GUARD 16
#define GUARDED(name, bytes) static uint64_t name##_raw[((bytes) + 2 * GUARD + 15) / 8]
GUARDED(g_screen, 24 * 1024);
GUARDED(g_bands, MUI_BAND_BYTES(W, 16) + 64);
GUARDED(g_images, 8 * 1024);
GUARDED(g_storage, 1024);
GUARDED(g_cache, 4096);

static mui_mem_t guarded(void *raw, size_t raw_size, uint32_t size, uint32_t offset)
{
    memset(raw, 0x5C, raw_size);
    mui_mem_t mem = { (uint8_t *)raw + GUARD + offset, size };
    CHECK(GUARD + offset + size + GUARD <= raw_size);
    return mem;
}
#define BUFFER(name, size, offset) guarded(name##_raw, sizeof name##_raw, (size), (offset))

static bool intact(const void *raw, size_t raw_size, mui_mem_t mem)
{
    const uint8_t *p = (const uint8_t *)raw, *from = (const uint8_t *)mem.ptr;
    for (size_t i = 0; i < raw_size; i++)
        if ((p + i < from || p + i >= from + mem.size) && p[i] != 0x5C) return false;
    return true;
}
#define INTACT(name, mem) CHECK(intact(name##_raw, sizeof name##_raw, (mem)))

static mui_config_t base(void)
{
    mui_config_t c;
    memset(&c, 0, sizeof c);
    c.width = W; c.height = H; c.flush = flush; c.font = &font_mem;
    c.error = on_error; c.error_user = &errors;
    errors = 0;
    return c;
}

static mui_font_t font_ext = MUI_FONT_EXT(0);
static mui_image_t image_ext;

/* A label in a font from storage, a compressed image from storage, and widgets */
static uint32_t draw(void)
{
    mui_obj_t *l = mui_label_create(mui_screen(), "Hello, storage 123");
    mui_label_set_font(l, &font_ext);
    mui_obj_set_pos(l, 3, 2);
    mui_obj_set_pos(mui_button_create(mui_screen(), "Button"), 5, 24);
    mui_obj_set_pos(mui_image_create(mui_screen(), &image_ext), 91, 45);
    memset(panel, 0, sizeof panel);
    mui_refresh();
    uint32_t s = 2166136261u;
    for (size_t i = 0; i < sizeof panel; i++) s = (s ^ panel[i]) * 16777619u;
    return s;
}

/* The same picture through every way to give the memory */
static void places(void)
{
    mui_config_t c = base();
    c.storage = &storage;
    c.alloc = count_alloc; c.free = count_free;
    live = total = 0;
    CHECK(mui_begin(&c));
    const uint32_t want = draw();
    CHECK(total > 0 && live > 0 && !errors);
    CHECK(mui_mem_used() > 0 && mui_mem_peak() >= mui_mem_used());
    mui_deinit();
    CHECK(live == 0 && mui_mem_used() == 0);

    /* every mix of the five, and every alignment of a buffer */
    for (unsigned mix = 0; mix < 32; mix++) {
        const uint32_t offset = mix % 8;
        c = base();
        c.storage = &storage;
        c.double_buffer = (mix & 1u) != 0;
        if (mix != 31) { c.alloc = count_alloc; c.free = count_free; }
        mui_mem_t s = BUFFER(g_screen, 24 * 1024 - 8, offset), b = BUFFER(g_bands, MUI_BAND_BYTES(W, 16) + 40, offset);
        mui_mem_t i = BUFFER(g_images, 8 * 1024 - 8, offset), r = BUFFER(g_storage, 1000, offset), f = BUFFER(g_cache, 4000, offset);
        if (mix & 1u) c.memory.screen = s;
        if (mix & 2u) c.memory.bands = b;
        if (mix & 4u) c.memory.images = i;
        if (mix & 8u) c.memory.storage = r;
        if (mix & 16u) c.memory.font_cache = f;
        live = total = 0;
        CHECK(mui_begin(&c));
        CHECK(draw() == want);
        CHECK(!errors);
        if (mix == 31 || mix == 15) CHECK(total == 0);
        CHECK(mui_mem_peak() > 0);
        mui_deinit();
        CHECK(live == 0 && mui_mem_used() == 0);
        INTACT(g_screen, s); INTACT(g_bands, b); INTACT(g_images, i); INTACT(g_storage, r); INTACT(g_cache, f);
    }

    /* A second start frees the first, with the first one's functions */
    c = base();
    c.storage = &storage;
    c.alloc = count_alloc; c.free = count_free;
    live = 0;
    CHECK(mui_begin(&c));
    draw();
    CHECK(live > 0);
    mui_config_t s = base();
    s.memory.screen = BUFFER(g_screen, 24 * 1024, 0);
    s.memory.bands = BUFFER(g_bands, MUI_BAND_BYTES(W, 8), 0);
    CHECK(mui_begin(&s) && live == 0);
    mui_deinit();
}

/* The size of the bands' buffer sets the lines, and `band_lines` the allocated ones */
static void bands(void)
{
    static const struct { uint32_t bytes; bool two; uint32_t lines; } cases[] = {
        { MUI_BAND_BYTES(W, 16), false, 16 }, { MUI_BAND_BYTES(W, 16), true, 8 }, { MUI_BAND_BYTES(W, 9) + 7, false, 9 },
        { MUI_BAND_BYTES(W, 1), false, 1 },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        mui_config_t c = base();
        c.memory.screen = BUFFER(g_screen, 4096, 0);
        c.memory.bands = BUFFER(g_bands, cases[i].bytes, 0);
        c.double_buffer = cases[i].two;
        CHECK(mui_begin(&c));
        biggest_band = 0;
        mui_refresh();
        CHECK(biggest_band == MUI_BAND_BYTES(W, cases[i].lines));
        mui_deinit();
    }
    mui_config_t c = base();
    c.alloc = count_alloc; c.free = count_free;
    for (uint16_t lines = 0; lines < 25; lines = (uint16_t)(lines + 24)) {
        c.band_lines = lines;
        CHECK(mui_begin(&c));
        biggest_band = 0;
        mui_refresh();
        CHECK(biggest_band == MUI_BAND_BYTES(W, lines ? lines : 16));
        mui_deinit();
    }
    /* a framebuffer needs no bands and no `flush` */
    c = base();
    c.flush = NULL;
    c.framebuffer = panel;
    c.memory.screen = BUFFER(g_screen, 4096, 0);
    CHECK(mui_begin(&c));
    memset(panel, 0x33, sizeof panel);
    mui_button_create(mui_screen(), "B");
    mui_refresh();
    bool changed = false;
    for (size_t i = 0; i < sizeof panel; i++) changed = changed || panel[i] != 0x33;
    CHECK(changed);
    mui_deinit();
}

/* Many screens in one buffer, a screen that doesn't fit, and the peak */
static void reuse(void)
{
    mui_config_t c = base();
    c.memory.screen = BUFFER(g_screen, 6 * 1024, 0);
    c.memory.bands = BUFFER(g_bands, MUI_BAND_BYTES(W, 8), 0);
    CHECK(mui_begin(&c));
    const size_t empty = mui_mem_used();
    const uint16_t failed = mui_mem_failures();
    size_t peak = 0;
    char text[64];
    for (int round = 0; round < 200; round++) {
        mui_obj_t *page = mui_panel_create(mui_screen());
        for (int i = 0; i < 12; i++) {
            memset(text, 'a' + i, sizeof text);
            text[(round * 7 + i * 5) % 40] = 0;             /* sizes that change, to make gaps */
            CHECK(mui_label_create(page, text) != NULL);
        }
        mui_refresh();
        mui_obj_delete(page);
        mui_refresh();
        CHECK(mui_mem_used() == empty);
        if (round == 100) peak = mui_mem_peak();
    }
    CHECK(!errors && peak > empty && mui_mem_peak() == peak && peak <= 6 * 1024);

    int made = 0;
    while (made < 1000 && mui_label_create(mui_screen(), "fill")) made++;
    CHECK(made > 10 && made < 1000 && errors && last_error == MUI_ERR_NO_MEMORY);
    CHECK((uint16_t)(mui_mem_failures() - failed) == 1);
    mui_refresh();                                          /* what was made still draws */
    CHECK(mui_begin(&c));                                   /* and a new start has it all again */
    CHECK(mui_mem_used() == empty && mui_mem_peak() == empty);
    int again = 0;
    while (again < 1000 && mui_label_create(mui_screen(), "fill")) again++;
    CHECK(again >= made);
    mui_deinit();
    INTACT(g_screen, c.memory.screen);
}

/* What is missing or too small is refused, with an error, and leaves nothing behind */
static void refused(void)
{
#define REFUSED(e) do { errors = 0; live = 0; CHECK(!mui_begin(&c)); CHECK(errors > 0 && last_error == (e)); CHECK(live == 0); } while (0)
    mui_config_t c = base();
    REFUSED(MUI_ERR_NO_HEAP);                               /* no memory at all */
    c.memory.screen = BUFFER(g_screen, 4096, 0);
    REFUSED(MUI_ERR_NO_HEAP);                               /* no bands */
    c.memory.bands = BUFFER(g_bands, MUI_BAND_BYTES(W, 1) - 1, 0);
    REFUSED(MUI_ERR_NO_MEMORY);                             /* less than a line */
    c.memory.bands = BUFFER(g_bands, MUI_BAND_BYTES(W, 4), 0);
    c.y_align = 8;
    REFUSED(MUI_ERR_NO_MEMORY);                             /* fewer lines than the display takes */
    c.y_align = 0;
    c.storage = &storage;
    REFUSED(MUI_ERR_NO_HEAP);                               /* a storage with nowhere to read into */
    c.storage = NULL;
    c.memory.screen = BUFFER(g_screen, 4, 0);
    REFUSED(MUI_ERR_NO_MEMORY);                             /* a buffer too small for anything */
    c = base();
    c.alloc = count_alloc; c.free = count_free;
    c.width = 0;
    live = 0;
    CHECK(!mui_begin(&c) && !mui_begin(NULL) && live == 0);
    c.width = W;
    c.timeout_ms = 5;
    CHECK(!mui_begin(&c) && live == 0);                     /* a timeout needs a clock */
    c.timeout_ms = 0;
    CHECK(mui_begin(&c));                                   /* and a good start works after them all */
    mui_deinit();
    CHECK(live == 0);

    /* a compressed image with no memory for its row isn't drawn, and says so */
    c = base();
    c.storage = &storage;
    c.memory.screen = BUFFER(g_screen, 8192, 0);
    c.memory.bands = BUFFER(g_bands, MUI_BAND_BYTES(W, 8), 0);
    c.memory.storage = BUFFER(g_storage, 512, 0);
    CHECK(mui_begin(&c));
    errors = 0;
    mui_image_create(mui_screen(), &image_ext);
    mui_refresh();
    CHECK(errors > 0 && last_error == MUI_ERR_NO_MEMORY);
    mui_deinit();
}

#if MUI_USE_SCAN
static void video(void)
{
    static uint8_t line[MUI_STRIDE(W)];
    mui_config_t c = base();
    c.flush = NULL;
    c.video = true;
    c.memory.screen = BUFFER(g_screen, 8192, 0);
    c.memory.images = BUFFER(g_images, 4096, 0);
    CHECK(mui_begin(&c));
    mui_button_create(mui_screen(), "B");
    mui_scan_unlock();
    CHECK(mui_scan_begin() && mui_scan_lines(0, 1, line));
    mui_scan_end();
    CHECK(!errors);
    mui_deinit();
    CHECK(mui_mem_used() == 0);
}
#endif

int main(void)
{
    const uint32_t image_at = (uint32_t)((test_font_size + 7u) & ~7u);
    CHECK(image_at + test_rle_size <= sizeof ext);
    memcpy(ext, test_font, test_font_size);
    memcpy(ext + image_at, test_rle, test_rle_size);
    const mui_image_t at = MUI_IMAGE_EXT(image_at);
    image_ext = at;
    places();
    bands();
    reuse();
    refused();
#if MUI_USE_SCAN
    video();
#endif
    printf("begin: %d failures\n", failures);
    return failures != 0;
}
