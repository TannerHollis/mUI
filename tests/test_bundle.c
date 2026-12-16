/* The bundle: writing one, finding entries in memory and in external storage,
 * and navigation that loads its screens. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mgui/mg_bundle.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint8_t flash[4096];
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx;
    memcpy(dst, flash + addr, len);
    mg_storage_read_done();
}

static void flush(void *ctx, const mg_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mg_display_flush_done();
}

static void start(void)
{
    mg_display_t d = { 0 };
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    CHECK(mg_init(&d));
    static const mg_rt_tag_t *const tags[] = { &mg_rt_tag_mgui, &mg_rt_tag_label, &mg_rt_tag_button };
    mg_rt_register(tags, 3);
}

static const char home[] = "<mgui><button id=\"go\" goto=\"settings\">Go</button></mgui>";
static const char settings[] = "<mgui><label id=\"s\">Settings</label></mgui>";

static void navigate(const mg_bundle_t *b)
{
    CHECK(mg_rt_set_bundle(b));
    CHECK(mg_rt_navigate("home"));
    mg_rt_poll();
    CHECK(mg_rt_page() && mg_rt_find(mg_rt_page(), "go"));
    CHECK(mg_rt_navigate("settings"));
    mg_rt_poll();
    CHECK(mg_rt_page() && mg_rt_find(mg_rt_page(), "s"));
    CHECK(mg_rt_navigate("nowhere"));
    mg_rt_poll();
    CHECK(mg_rt_page() && mg_rt_find(mg_rt_page(), "s"));          /* a missing screen changes nothing */
    CHECK(mg_rt_back());
    mg_rt_poll();
    CHECK(mg_rt_page() && mg_rt_find(mg_rt_page(), "go"));
    mg_rt_unload(mg_rt_page());
}

int main(void)
{
    static const uint8_t code[5] = { 1, 2, 3, 4, 5 };
    const mg_bundle_item_t items[] = {
        { "home", MG_BUNDLE_XML, MG_SECTION_SCREENS, home, sizeof home - 1 },
        { "settings", MG_BUNDLE_XML, MG_SECTION_SCREENS, settings, sizeof settings - 1 },
        { "home", MG_BUNDLE_SCRIPT, MG_SECTION_SCRIPTS, code, sizeof code },     /* the same name, another kind */
    };
    mg_bundle_image_t img;
    CHECK(mg_bundle_write(items, 3, &img));
    CHECK(img.table_size == 24 + 3 * 16 && img.section_size[MG_SECTION_SCRIPTS] == 5 && !img.section[MG_SECTION_FONTS]);
    if (!img.table) return 1;

    start();
    /* everything in memory */
    mg_bundle_t mem = { { img.table, 0 }, { { img.section[0], 0 }, { img.section[1], 0 } } };
    CHECK(mg_bundle_check(&mem));
    mg_asset_t a;
    uint32_t size;
    CHECK(mg_bundle_find(&mem, "home", MG_BUNDLE_SCRIPT, &a, &size) && size == 5 && !memcmp(a.mem, code, 5));
    CHECK(mg_bundle_find(&mem, "settings", MG_BUNDLE_XML, &a, &size) && size == sizeof settings - 1);
    CHECK(!mg_bundle_find(&mem, "settings", MG_BUNDLE_SCRIPT, &a, &size));
    CHECK(!mg_bundle_find(&mem, "", MG_BUNDLE_XML, &a, &size));
    navigate(&mem);

    /* the table and the screens in external storage */
    mg_storage_t drv = { read_async, NULL, NULL, NULL, 0 };
    CHECK(mg_storage_init(&drv, 512));
    memcpy(flash + 16, img.table, img.table_size);
    memcpy(flash + 256, img.section[0], img.section_size[0]);
    mg_bundle_t ext = { MG_ASSET_EXT(16), { MG_ASSET_EXT(256), { img.section[1], 0 } } };
    navigate(&ext);

    flash[16 + 24] ^= 1;                        /* a damaged table is refused */
    CHECK(!mg_bundle_check(&ext) && !mg_rt_set_bundle(&ext));
    CHECK(mg_rt_set_bundle(NULL) && !mg_rt_navigate("home"));      /* no source of pages any more */
    mg_bundle_free(&img);
    mg_deinit();

    const mg_bundle_item_t twice[] = { items[0], items[0] };
    CHECK(!mg_bundle_write(twice, 2, &img) && strstr(img.error, "rename"));
    mg_bundle_free(&img);
    CHECK(mg_bundle_write(NULL, 0, &img) && img.table_size == 24);
    mg_bundle_free(&img);
    printf(failures ? "%d failures\n" : "bundle: all passed\n", failures);
    return failures != 0;
}
