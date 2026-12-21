/* SPDX-License-Identifier: Apache-2.0 */
/* The header of `mui_screen --conf`: a firmware built with it runs the screens that it
 * was made from, and has nothing that they don't use.
 *
 * CMake makes `mui_conf.h` from tests/conf/panel.screen, and builds the library and
 * the runtime with it for `CONF_SCREEN`. Without that, the test checks the lists that
 * the tool writes, in a build with everything. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>
#include <mui/mui_sc.h>
#include "start.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

#ifndef CONF_SCREEN
static bool has(const char *text, const char *macro)
{
    char line[80];
    snprintf(line, sizeof line, "#define %s 1\n", macro);
    return strstr(text, line) != NULL;
}

static void add(mui_bundle_uses_t *u, const char *markup)
{
    uint8_t *screen;
    uint32_t size;
    char error[96];
    CHECK(mui_bundle_compile_screen(markup, strlen(markup), &screen, &size, error));
    CHECK(mui_bundle_uses(u, screen, size, 0, error));
    for (uint32_t cut = 0; cut < size; cut++) {         /* damaged data is refused, or at least not read past its end */
        mui_bundle_uses_t v = { 0 };
        uint8_t *part = (uint8_t *)malloc(cut ? cut : 1);
        memcpy(part, screen, cut);
        CHECK(!mui_bundle_uses(&v, part, cut, 0, error) && error[0]);
        free(part);
    }
    free(screen);
}

/* What the list has for one screen or another */
static void lists(void)
{
    mui_bundle_uses_t u = { 0 };
    add(&u, "<mui><label>A</label></mui>");
    char *t = mui_bundle_conf(&u);
    CHECK(has(t, "MUI_USE_LABEL") && has(t, "MUI_USE_PAGES") && has(t, "MUI_USE_FLICK") && has(t, "MUI_USE_TOUCH_EXTRAS"));
    CHECK(!has(t, "MUI_USE_BUTTON") && !has(t, "MUI_USE_SCRIPTS") && !has(t, "MUI_USE_STRINGS") && !has(t, "MUI_USE_IMG_RLE"));
    CHECK(!has(t, "MUI_USE_SHADOW") && !has(t, "MUI_USE_STYLES") && !has(t, "MUI_USE_OPACITY"));
    free(t);

    add(&u, "<mui><column><button id=\"b\" shadow=\"4\">B</button></column><image src=\"i\"/><script type=\"muis\"></script></mui>");
    t = mui_bundle_conf(&u);
    CHECK(u.screens == 2 && has(t, "MUI_USE_FLEX") && has(t, "MUI_USE_SHADOW") && has(t, "MUI_USE_IMG_RLE"));
    CHECK(has(t, "MUI_USE_SCRIPTS") && has(t, "MUI_USE_STRINGS") && has(t, "MUI_USE_OPACITY"));    /* no image of the script yet */
    free(t);

    /* the script's image, in a bundle: only what it uses, and its memory */
    static const char code[] = "int n = 1;\nvoid add() { after(100, add); n = n + 1; }\n";
    const mui_sc_source_t unit = { .name = "main", .text = code, .len = sizeof code - 1, .first_line = 1 };
    const mui_sc_input_t in = { .units = &unit, .unit_count = 1 };
    mui_sc_result_t r;
    CHECK(mui_sc_compile(&in, &r));
    if (!r.image) return;
    const mui_bundle_item_t item = { "main", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS, r.image, (uint32_t)r.size, 0 };
    mui_bundle_image_t img;
    char error[96];
    CHECK(mui_bundle_write(&item, 1, NULL, &img) && mui_bundle_uses(&u, img.file, img.file_size, 0, error));
    CHECK(u.scripts == 1 && u.script_memory == mui_sc_memory_size(r.image, 0));
    t = mui_bundle_conf(&u);
    CHECK(has(t, "MUI_USE_TIMERS") && !has(t, "MUI_USE_STRINGS") && !has(t, "MUI_USE_FLOAT") && !has(t, "MUI_USE_TEMPLATES"));
    free(t);
    for (uint32_t cut = 0; cut < img.file_size; cut++) {
        mui_bundle_uses_t v = { 0 };
        uint8_t *part = (uint8_t *)malloc(cut ? cut : 1);
        memcpy(part, img.file, cut);
        CHECK(!mui_bundle_uses(&v, part, cut, 0, error));
        free(part);
    }
    mui_bundle_free(&img);
    mui_sc_result_free(&r);
}

/* A bundle as the tools write it: the first part of the scripts, and the code of each screen */
static void split(void)
{
    static const char code[] = "void f() { print(1.5); }";
    const mui_sc_source_t units[2] = { { .text = "", .len = 0 },
                                       { .text = code, .len = sizeof code - 1, .screen = 1, .screen_name = "home" } };
    const mui_sc_input_t in = { .units = units, .unit_count = 2 };
    mui_sc_result_t r;
    const uint8_t *first, *home;
    uint32_t first_size, home_size;
    CHECK(mui_sc_compile(&in, &r));
    CHECK(mui_sc_part(r.image, r.size, 0, &first, &first_size) && mui_sc_part(r.image, r.size, 1, &home, &home_size));
    const mui_bundle_item_t items[] = {
        { "main", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS, first, first_size, 0 },
        { "@1", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS, home, home_size, 0 },
    };
    mui_bundle_image_t img;
    mui_bundle_uses_t u = { 0 };
    char error[96];
    CHECK(mui_bundle_write(items, 2, NULL, &img) && mui_bundle_uses(&u, img.file, img.file_size, 0, error));
    CHECK(u.scripts == 1 && u.script_memory == mui_sc_memory_size(r.image, 0));
    char *t = mui_bundle_conf(&u);
    CHECK(has(t, "MUI_USE_FLOAT") && has(t, "MUI_USE_STRINGS") && !has(t, "MUI_USE_TIMERS"));
    free(t);
    mui_bundle_free(&img);
    CHECK(mui_bundle_write(items + 1, 1, NULL, &img) && !mui_bundle_uses(&u, img.file, img.file_size, 0, error) && error[0]);
    mui_bundle_free(&img);
    mui_sc_result_free(&r);
}

extern const uint8_t test_rle[], test_pal4[];
extern const size_t test_rle_size, test_pal4_size;
static const uint8_t *storage_data;
static size_t storage_size;
static int errors;
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx;
    memset(dst, 0, len);
    if (addr < storage_size) memcpy(dst, storage_data + addr, len < storage_size - addr ? len : storage_size - addr);
    mui_storage_read_done();
}
static void on_error(mui_error_t error, void *user) { (void)error; (void)user; errors++; }

/* The memory that the tool gives for an image is enough, and 8 bytes less isn't */
static void images(void)
{
    static const mui_storage_t storage = { .read_async = read_async };
    static uint64_t work[512];
    const struct { const uint8_t *data; size_t size; } all[] = { { test_rle, test_rle_size }, { test_pal4, test_pal4_size } };
    for (int i = 0; i < 2; i++) {
        const mui_bundle_item_t item = { "i", MUI_BUNDLE_IMAGE, MUI_SECTION_IMAGES, all[i].data, (uint32_t)all[i].size, 0 };
        mui_bundle_image_t img;
        mui_bundle_uses_t u = { 0 };
        char error[96];
        CHECK(mui_bundle_write(&item, 1, NULL, &img) && mui_bundle_uses(&u, img.file, img.file_size, 0, error));
        mui_bundle_free(&img);
        CHECK(u.image_memory >= 8 && u.image_memory <= sizeof work);
        storage_data = all[i].data;
        storage_size = all[i].size;
        for (uint32_t less = 0; less <= 8; less += 8) {
            if (u.image_memory == less) continue;               /* no buffer at all means the allocator */
            const mui_config_t c = {
                .width = 160, .height = 120, .flush = flush, .storage = &storage, .error = on_error,
                .alloc = start_alloc, .free = start_free, .memory.images = { work, u.image_memory - less },
            };
            static const mui_image_t image = MUI_IMAGE_EXT(0);
            CHECK(mui_begin(&c));
            errors = 0;
            mui_image_create(mui_screen(), &image);
            mui_refresh();
            CHECK((errors != 0) == (less != 0));
            mui_deinit();
        }
    }
}

int main(void)
{
    images();
    lists();
    split();
    printf("conf lists: %d failures\n", failures);
    return failures != 0;
}
#else
static char *read_text(const char *path)
{
    static char text[8192];
    FILE *f = fopen(path, "rb");
    const size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0;
    if (f) fclose(f);
    text[n] = 0;
    return text;
}

int main(void)
{
#if MUI_USE_CHART || MUI_USE_LISTBOX || MUI_USE_SHADOW || MUI_USE_SCRIPTS || MUI_USE_ARC || MUI_USE_IMAGE
    CHECK(!"the header has what the screen doesn't use");
#endif
#if !MUI_USE_FLICK || !MUI_USE_ANIM
    CHECK(!"the header lost what the tool can't tell");
#endif
    const char *markup = read_text(CONF_SCREEN);
    uint8_t *screen;
    uint32_t size;
    char why[96];
    CHECK(mui_bundle_compile_screen(markup, strlen(markup), &screen, &size, why));
    const mui_bundle_item_t item = { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, screen, size, 0 };
    mui_bundle_image_t img;
    CHECK(mui_bundle_write(&item, 1, NULL, &img));
    CHECK(start_display(160, 120, 16, flush, NULL, NULL));
    const mui_rt_app_t app = { .bundle = img.file, .start = "home" };
    CHECK(mui_rt_begin(&app));
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "level") && mui_rt_find(mui_rt_page(), "name"));
    mui_tick(20);
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);
    mui_bundle_free(&img);
    free(screen);
    printf("conf: %d failures\n", failures);
    return failures != 0;
}
#endif
