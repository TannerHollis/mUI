/* The `theme` of `<mui>`, loaded each way that a screen can be: XML, a packed
 * document, a compiled screen, and a page of a bundle. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>

#include "../rt/tools/mui_rt_pack.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static const struct { const char *name; void (*apply)(void); } themes[] = {
    { "light", mui_style_light }, { "dark", mui_style_dark }, { "mono", mui_style_mono },
    { "mui-light", mui_style_mui_light }, { "mui-dark", mui_style_mui_dark },
};

/* The style of an object that has none of its own: what the theme set */
static mui_style_t style_now(void) { return *mui_obj_style(mui_screen()); }

static void expect(const mui_style_t *want, mui_rt_doc_t *doc, const char *how, const char *name)
{
    mui_style_t got = style_now();
    CHECK(doc);
    if (memcmp(&got, want, sizeof got)) { printf("FAIL %s theme \"%s\"\n", how, name); failures++; }
    if (doc) mui_rt_unload(doc);
}

int main(void)
{
    mui_display_t d = { 0 };
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    CHECK(mui_init(&d));
    static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_mgui };
    mui_rt_register(tags, 3);

    for (size_t i = 0; i < sizeof themes / sizeof themes[0]; i++) {
        const char *name = themes[i].name;
        /* a theme that differs from the one wanted comes first, so that a load which does nothing fails */
        void (*other)(void) = themes[i].apply == mui_style_dark ? mui_style_light : mui_style_dark;
        themes[i].apply();
        const mui_style_t want = style_now();
        char xml[96];
        int n = snprintf(xml, sizeof xml, "<mui theme=\"%s\"><label text=\"a\"/></mui>", name);
        mui_rt_error_t err;

        uint8_t *screen = NULL;
        uint32_t size = 0;
        char why[96];
        CHECK(mui_bundle_compile_screen(xml, (size_t)n, &screen, &size, why));
        if (!screen) return 1;
        mui_asset_t compiled = MUI_ASSET_MEM(screen);
        other();
        expect(&want, mui_rt_load_screen(mui_screen(), &compiled, size, &err), "compiled", name);

#if MUI_RT_XML
        other();
        expect(&want, mui_rt_load(mui_screen(), xml, (size_t)n, &err), "XML", name);

#if MUI_RT_PACKED
        static uint8_t packed[256];
        size_t pn = mui_rt_pack(xml, (size_t)n, packed, 10);
        CHECK(pn && pn <= sizeof packed);
        mui_asset_t doc = MUI_ASSET_MEM(packed);
        other();
        expect(&want, mui_rt_load_packed(mui_screen(), &doc, (uint32_t)pn, &err), "packed", name);
#endif
#endif

        const mui_bundle_item_t items[] = { { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, screen, size, 1 } };
        mui_bundle_image_t img;
        CHECK(mui_bundle_write(items, 1, NULL, &img));
        static uint32_t mapped[512];
        CHECK(img.file && img.file_size <= sizeof mapped);
        memcpy(mapped, img.file, img.file_size);
        static mui_bundle_t bundle;
        mui_asset_t file = MUI_ASSET_MEM((const uint8_t *)mapped);
        CHECK(mui_bundle_open(&bundle, &file) && mui_rt_set_bundle(&bundle));
        other();
        CHECK(mui_rt_navigate("home"));
        mui_rt_tick(1);
        expect(&want, mui_rt_page(), "bundle", name);
        mui_bundle_free(&img);
        free(screen);
    }

#if MUI_RT_XML
    /* a document from before the rename has the root tag `mgui`, and loads when that tag is registered */
    {
        static const char old[] = "<mgui theme=\"dark\"><label text=\"a\"/></mgui>";
        mui_rt_error_t err;
        mui_style_dark();
        const mui_style_t want = style_now();
        mui_style_light();
        expect(&want, mui_rt_load(mui_screen(), old, sizeof old - 1, &err), "XML, old root tag", "dark");
    }
#endif

    /* no theme, or an unknown one, keeps the one that is set */
    static const char *const keep[] = { "<mui/>", "<mui theme=\"neon\"/>" };
    for (size_t i = 0; i < 2; i++) {
        uint8_t *screen = NULL;
        uint32_t size = 0;
        char why[96];
        CHECK(mui_bundle_compile_screen(keep[i], strlen(keep[i]), &screen, &size, why));
        if (!screen) return 1;
        mui_style_mui_light();
        const mui_style_t want = style_now();
        mui_asset_t compiled = MUI_ASSET_MEM(screen);
        mui_rt_error_t err;
        expect(&want, mui_rt_load_screen(mui_screen(), &compiled, size, &err), "kept", keep[i]);
        free(screen);
    }

    printf(failures ? "rt_theme: %d failures\n" : "rt_theme: all passed\n", failures);
    return failures != 0;
}
