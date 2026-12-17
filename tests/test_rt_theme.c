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

#if MUI_USE_LISTBOX && MUI_USE_SCROLLVIEW
    static const mui_rt_tag_t *const more[] = { &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_scrollview,
        &mui_rt_tag_listbox };
    mui_rt_register(more, 4);
    static const char widgets[] = "<mui><listbox id=\"list\" w=\"60\" h=\"40\" items=\"One|Two|Three\" selected=\"1\"/>"
        "<listbox id=\"none\"/><scrollview id=\"view\" y=\"40\" w=\"60\" h=\"20\"><label id=\"in\" y=\"30\" text=\"low\"/>"
        "</scrollview></mui>";
    uint8_t *image = NULL;
    uint32_t image_size = 0;
    char problem[96];
    CHECK(mui_bundle_compile_screen(widgets, sizeof widgets - 1, &image, &image_size, problem));
    if (!image) return 1;
    mui_asset_t asset = MUI_ASSET_MEM(image);
    mui_rt_error_t failed;
    for (int how = 0; how < 1 + MUI_RT_XML; how++) {
        mui_rt_doc_t *doc = NULL;
#if MUI_RT_XML
        if (how) doc = mui_rt_load(mui_screen(), widgets, sizeof widgets - 1, &failed);
#endif
        if (!how) doc = mui_rt_load_screen(mui_screen(), &asset, image_size, &failed);
        CHECK(doc);
        if (!doc) continue;
        mui_obj_t *list = mui_rt_find(doc, "list"), *none = mui_rt_find(doc, "none");
        mui_obj_t *view = mui_rt_find(doc, "view"), *in = mui_rt_find(doc, "in");
        int32_t n = 0;
        const char *t;
        CHECK(list && mui_is_listbox(list) && view && mui_is_scrollview(view) && in && in->parent == view);
        CHECK(list && mui_rt_prop_get(list, "selected", &n, &t) == MUI_RT_PROP_NUM && n == 1);
        CHECK(list && mui_rt_prop_set_num(list, "selected", 2) && mui_listbox_selected(list) == 2);
        CHECK(none && mui_listbox_selected(none) == -1);
        mui_refresh();                              /* the list draws the copies that the document holds */
        mui_rt_unload(doc);
    }
    free(image);
#endif

#if MUI_USE_COMBOBOX && MUI_USE_ROLLER && MUI_USE_RADIO && MUI_USE_ARC && MUI_USE_SPINNER
    static const mui_rt_tag_t *const rest[] = { &mui_rt_tag_mui, &mui_rt_tag_combobox, &mui_rt_tag_roller,
        &mui_rt_tag_radio, &mui_rt_tag_arc, &mui_rt_tag_spinner };
    mui_rt_register(rest, 6);
    static const char controls[] = "<mui><combobox id=\"c\" items=\"a|b\" selected=\"1\"/><roller id=\"r\" items=\"a|b|c\"/>"
        "<radio id=\"x\" text=\"X\" group=\"2\" checked=\"true\"/><radio id=\"y\" text=\"Y\" group=\"2\"/>"
        "<arc id=\"a\" min=\"10\" max=\"20\" value=\"15\"/><spinner id=\"s\"/></mui>";
    uint8_t *built = NULL;
    uint32_t built_size = 0;
    char reason[96];
    CHECK(mui_bundle_compile_screen(controls, sizeof controls - 1, &built, &built_size, reason));
    if (!built) return 1;
    mui_asset_t from = MUI_ASSET_MEM(built);
    mui_rt_error_t bad;
    for (int how = 0; how < 1 + MUI_RT_XML; how++) {
        mui_rt_doc_t *doc = NULL;
#if MUI_RT_XML
        if (how) doc = mui_rt_load(mui_screen(), controls, sizeof controls - 1, &bad);
#endif
        if (!how) doc = mui_rt_load_screen(mui_screen(), &from, built_size, &bad);
        CHECK(doc);
        if (!doc) continue;
        int32_t n = 0;
        const char *t;
#define READS(id, prop, want) CHECK(mui_rt_prop_get(mui_rt_find(doc, id), prop, &n, &t) == MUI_RT_PROP_NUM && n == (want))
#define WRITES(id, prop, value) CHECK(mui_rt_prop_set_num(mui_rt_find(doc, id), prop, value))
        READS("c", "selected", 1); WRITES("c", "selected", 0); READS("c", "selected", 0);
        READS("r", "selected", 0); WRITES("r", "selected", 2); READS("r", "selected", 2);
        WRITES("r", "selected", 100000); READS("r", "selected", 2);
        READS("x", "checked", 1); WRITES("y", "checked", 1); READS("x", "checked", 0); READS("y", "checked", 1);
        READS("a", "value", 15); WRITES("a", "value", 100000); READS("a", "value", 20);
        CHECK(mui_is_spinner(mui_rt_find(doc, "s")));
        mui_refresh();
        mui_rt_unload(doc);
    }
    free(built);
#endif

#if MUI_CFG_TOUCH_THROUGH
    /* `touch` reaches the object from XML and from a compiled screen */
    static const char touching[] = "<mui><label id=\"a\" touch=\"block\"/><label id=\"b\" touch=\"pass\"/>"
        "<label id=\"c\" touch=\"auto\"/></mui>";
    static const char *const ids[] = { "a", "b", "c" };
    static const uint8_t modes[] = { MUI_TOUCH_BLOCK, MUI_TOUCH_PASS, MUI_TOUCH_AUTO };
    static const mui_rt_tag_t *const two[] = { &mui_rt_tag_mui, &mui_rt_tag_label };
    mui_rt_register(two, 2);
    uint8_t *touched = NULL;
    uint32_t touched_size = 0;
    char cause[96];
    CHECK(mui_bundle_compile_screen(touching, sizeof touching - 1, &touched, &touched_size, cause));
    if (!touched) return 1;
    mui_asset_t stored = MUI_ASSET_MEM(touched);
    mui_rt_error_t wrong;
    for (int how = 0; how < 1 + MUI_RT_XML; how++) {
        mui_rt_doc_t *doc = NULL;
#if MUI_RT_XML
        if (how) doc = mui_rt_load(mui_screen(), touching, sizeof touching - 1, &wrong);
#endif
        if (!how) doc = mui_rt_load_screen(mui_screen(), &stored, touched_size, &wrong);
        CHECK(doc);
        for (int i = 0; doc && i < 3; i++) {
            mui_obj_t *o = mui_rt_find(doc, ids[i]);
            CHECK(o && (o->touch & ~MUI_TOUCH_EMPTY) == modes[i]);
        }
        if (doc) mui_rt_unload(doc);
    }
    free(touched);
#endif

    printf(failures ? "rt_theme: %d failures\n" : "rt_theme: all passed\n", failures);
    return failures != 0;
}
