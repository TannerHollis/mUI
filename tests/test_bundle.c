/* SPDX-License-Identifier: Apache-2.0 */
/* The bundle: writing one, finding entries in memory and in external storage,
 * and navigation that loads its screens. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint8_t flash[4096];
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx;
    memcpy(dst, flash + addr, len);
    mui_storage_read_done();
}

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static void start(void)
{
    mui_display_t d = { 0 };
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    CHECK(mui_init(&d));
    static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_button };
    mui_rt_register(tags, 3);
}

static const char home_text[] = "<mui><button id=\"go\" goto=\"settings\">Go</button></mui>";
static const char settings_text[] = "<mui><label id=\"s\">Settings</label></mui>";

static void navigate(const mui_bundle_t *b)
{
    CHECK(mui_rt_set_bundle(b));
    CHECK(mui_rt_navigate("home"));
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "go"));
    CHECK(mui_rt_navigate("settings"));
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "s"));
    CHECK(mui_rt_navigate("nowhere"));
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "s"));       /* a missing screen changes nothing */
    CHECK(mui_rt_back());
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "go"));
    mui_rt_unload(mui_rt_page());
}

int main(void)
{
    static const uint8_t code[5] = { 1, 2, 3, 4, 5 };
    uint8_t *home, *settings;
    uint32_t home_size, settings_size;
    char why[96];
    CHECK(mui_bundle_compile_screen(home_text, sizeof home_text - 1, &home, &home_size, why));
    CHECK(mui_bundle_compile_screen(settings_text, sizeof settings_text - 1, &settings, &settings_size, why));
    if (!home || !settings) return 1;
    const mui_bundle_item_t items[] = {
        { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, home, home_size },
        { "settings", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, settings, settings_size },
        { "home", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS, code, sizeof code },   /* the same name, another kind */
    };
    mui_bundle_image_t img;
    CHECK(mui_bundle_write(items, 3, NULL, &img));
    CHECK(img.table_size == 36 + 3 * 16 && img.section_size[MUI_SECTION_SCRIPTS] == 5 && !img.section[MUI_SECTION_FONTS]);
    if (!img.table) return 1;

    start();
    /* everything in memory */
    mui_bundle_t mem = { { img.table, 0 }, { { img.section[0], 0 }, { img.section[1], 0 } } };
    CHECK(mui_bundle_check(&mem));
    mui_asset_t a;
    uint32_t size;
    CHECK(mui_bundle_find(&mem, "home", MUI_BUNDLE_SCRIPT, &a, &size) && size == 5 && !memcmp(a.mem, code, 5));
    CHECK(mui_bundle_find(&mem, "settings", MUI_BUNDLE_SCREEN, &a, &size) && size == settings_size);
    CHECK(!mui_bundle_find(&mem, "settings", MUI_BUNDLE_SCRIPT, &a, &size));
    CHECK(!mui_bundle_find(&mem, "", MUI_BUNDLE_SCREEN, &a, &size));
    navigate(&mem);

    /* the table and the screens in external storage */
    mui_storage_t drv = { read_async, NULL, NULL, NULL, 0 };
    CHECK(mui_storage_init(&drv, NULL, 512));
    memcpy(flash + 16, img.table, img.table_size);
    memcpy(flash + 256, img.section[0], img.section_size[0]);
    mui_bundle_t ext = { MUI_ASSET_EXT(16), { MUI_ASSET_EXT(256), { img.section[1], 0 } } };
    navigate(&ext);

    flash[36 + 16] ^= 1;                        /* a damaged table is refused */
    CHECK(!mui_bundle_check(&ext) && !mui_rt_set_bundle(&ext));
    CHECK(mui_rt_set_bundle(NULL) && !mui_rt_navigate("home"));    /* no source of pages any more */
    /* one file, in memory and behind one read function */
    mui_bundle_t one;
    mui_asset_t file = MUI_ASSET_MEM(img.file);
    CHECK(mui_bundle_open(&one, &file) && mui_bundle_find(&one, "home", MUI_BUNDLE_SCRIPT, &a, &size));
    CHECK(size == 5 && !memcmp(a.mem, code, 5) && !one.section[MUI_SECTION_FONTS].mem);
    navigate(&one);
    CHECK(img.file_size <= sizeof flash - 100);
    memcpy(flash + 100, img.file, img.file_size);
    mui_asset_t stored = MUI_ASSET_EXT(100);
    CHECK(mui_bundle_open(&one, &stored));
    navigate(&one);
    flash[100 + 16] ^= 4;                       /* a damaged place of a section is refused */
    CHECK(!mui_bundle_open(&one, &stored));
    CHECK(mui_rt_set_bundle(NULL));

    mui_bundle_free(&img);
    mui_deinit();

    const mui_bundle_item_t twice[] = { items[0], items[0] };
    CHECK(!mui_bundle_write(twice, 2, NULL, &img) && strstr(img.error, "rename"));
    mui_bundle_free(&img);
    CHECK(mui_bundle_write(NULL, 0, NULL, &img) && img.table_size == 36 && img.file_size == 36);
    mui_bundle_free(&img);
    const uint32_t align[MUI_BUNDLE_SECTIONS] = { 4, 256, 0, 0 };
    CHECK(mui_bundle_write(items, 3, align, &img) && img.section_offset[MUI_SECTION_SCRIPTS] % 256 == 0);
    CHECK(img.section_offset[MUI_SECTION_SCRIPTS] && !img.section_offset[MUI_SECTION_FONTS]);
    mui_bundle_free(&img);
    const uint32_t odd[MUI_BUNDLE_SECTIONS] = { 6 };
    CHECK(!mui_bundle_write(items, 3, odd, &img));
    mui_bundle_free(&img);
    free(home);
    free(settings);
    printf(failures ? "%d failures\n" : "bundle: all passed\n", failures);
    return failures != 0;
}
