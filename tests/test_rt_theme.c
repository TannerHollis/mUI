/* The `theme` of `<mui>`, loaded each way that a screen can be: XML, a packed
 * document, a compiled screen, and a page of a bundle. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mg_bundle.h>

#include "../rt/tools/mg_rt_pack.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void flush(void *ctx, const mg_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mg_display_flush_done();
}

static const struct { const char *name; void (*apply)(void); } themes[] = {
    { "light", mg_style_light }, { "dark", mg_style_dark }, { "mono", mg_style_mono },
    { "mui-light", mg_style_mui_light }, { "mui-dark", mg_style_mui_dark },
};

/* The style of an object that has none of its own: what the theme set */
static mg_style_t style_now(void) { return *mg_obj_style(mg_screen()); }

static void expect(const mg_style_t *want, mg_rt_doc_t *doc, const char *how, const char *name)
{
    mg_style_t got = style_now();
    CHECK(doc);
    if (memcmp(&got, want, sizeof got)) { printf("FAIL %s theme \"%s\"\n", how, name); failures++; }
    if (doc) mg_rt_unload(doc);
}

int main(void)
{
    mg_display_t d = { 0 };
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    CHECK(mg_init(&d));
    static const mg_rt_tag_t *const tags[] = { &mg_rt_tag_mui, &mg_rt_tag_label, &mg_rt_tag_mgui };
    mg_rt_register(tags, 3);

    for (size_t i = 0; i < sizeof themes / sizeof themes[0]; i++) {
        const char *name = themes[i].name;
        /* a theme that differs from the one wanted comes first, so that a load which does nothing fails */
        void (*other)(void) = themes[i].apply == mg_style_dark ? mg_style_light : mg_style_dark;
        themes[i].apply();
        const mg_style_t want = style_now();
        char xml[96];
        int n = snprintf(xml, sizeof xml, "<mui theme=\"%s\"><label text=\"a\"/></mui>", name);
        mg_rt_error_t err;

        uint8_t *screen = NULL;
        uint32_t size = 0;
        char why[96];
        CHECK(mg_bundle_compile_screen(xml, (size_t)n, &screen, &size, why));
        if (!screen) return 1;
        mg_asset_t compiled = MG_ASSET_MEM(screen);
        other();
        expect(&want, mg_rt_load_screen(mg_screen(), &compiled, size, &err), "compiled", name);

#if MG_RT_XML
        other();
        expect(&want, mg_rt_load(mg_screen(), xml, (size_t)n, &err), "XML", name);

#if MG_RT_PACKED
        static uint8_t packed[256];
        size_t pn = mg_rt_pack(xml, (size_t)n, packed, 10);
        CHECK(pn && pn <= sizeof packed);
        mg_asset_t doc = MG_ASSET_MEM(packed);
        other();
        expect(&want, mg_rt_load_packed(mg_screen(), &doc, (uint32_t)pn, &err), "packed", name);
#endif
#endif

        const mg_bundle_item_t items[] = { { "home", MG_BUNDLE_SCREEN, MG_SECTION_SCREENS, screen, size, 1 } };
        mg_bundle_image_t img;
        CHECK(mg_bundle_write(items, 1, NULL, &img));
        static uint32_t mapped[512];
        CHECK(img.file && img.file_size <= sizeof mapped);
        memcpy(mapped, img.file, img.file_size);
        static mg_bundle_t bundle;
        mg_asset_t file = MG_ASSET_MEM((const uint8_t *)mapped);
        CHECK(mg_bundle_open(&bundle, &file) && mg_rt_set_bundle(&bundle));
        other();
        CHECK(mg_rt_navigate("home"));
        mg_rt_tick(1);
        expect(&want, mg_rt_page(), "bundle", name);
        mg_bundle_free(&img);
        free(screen);
    }

#if MG_RT_XML
    /* a document from before the rename has the root tag `mgui`, and loads when that tag is registered */
    {
        static const char old[] = "<mgui theme=\"dark\"><label text=\"a\"/></mgui>";
        mg_rt_error_t err;
        mg_style_dark();
        const mg_style_t want = style_now();
        mg_style_light();
        expect(&want, mg_rt_load(mg_screen(), old, sizeof old - 1, &err), "XML, old root tag", "dark");
    }
#endif

    /* no theme, or an unknown one, keeps the one that is set */
    static const char *const keep[] = { "<mui/>", "<mui theme=\"neon\"/>" };
    for (size_t i = 0; i < 2; i++) {
        uint8_t *screen = NULL;
        uint32_t size = 0;
        char why[96];
        CHECK(mg_bundle_compile_screen(keep[i], strlen(keep[i]), &screen, &size, why));
        if (!screen) return 1;
        mg_style_mui_light();
        const mg_style_t want = style_now();
        mg_asset_t compiled = MG_ASSET_MEM(screen);
        mg_rt_error_t err;
        expect(&want, mg_rt_load_screen(mg_screen(), &compiled, size, &err), "kept", keep[i]);
        free(screen);
    }

    printf(failures ? "rt_theme: %d failures\n" : "rt_theme: all passed\n", failures);
    return failures != 0;
}
