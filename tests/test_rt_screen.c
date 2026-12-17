/* Compiled screens: each one builds what its XML builds, and damaged data is
 * refused without a leak. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

/* Writes the tree under `o` as text, to compare two documents */
static void dump(const mui_obj_t *o, int depth, char *out, size_t cap)
{
    mui_rect_t r = mui_obj_screen_rect(o);
    const char *id = mui_rt_id(o), *text = "";
    int32_t num;
    mui_obj_t *m = (mui_obj_t *)o;
    if (mui_rt_prop_get(m, "text", &num, &text) != MUI_RT_PROP_STR) text = "";
    int32_t value = -1, checked = -1;
    mui_rt_prop_get(m, "value", &value, &text);
    mui_rt_prop_get(m, "checked", &checked, &text);
    const mui_style_t *s = mui_obj_style(o);
    size_t n = strlen(out);
    snprintf(out + n, cap - n, "%d %s %d,%d,%d,%d f%x [%s] %d %d s%lx/%lx/%d\n", depth, id ? id : "-", r.x, r.y, r.w, r.h,
             (unsigned)o->flags, text, (int)value, (int)checked, (unsigned long)s->accent, (unsigned long)s->text, s->radius);
    for (const mui_obj_t *c = o->child; c; c = c->next) dump(c, depth + 1, out, cap);
}

static const char screen[] =
    "<?xml version=\"1.0\"?>\n<!-- a comment -->\n<mui>\n"
    "  <style> label { color: #112233 } .hot { bg: red; radius: 3 } </style>\n"
    "  <label id=\"title\" x=\"4\" y=\"2\">Hello &amp; <![CDATA[<you>]]>,\n"
    "      with a sentence that is longer than one piece of text from the parser, "
    "which holds sixty-four bytes at a time</label>\n"
    "  <panel id=\"box\" x=\"0\" y=\"20\" w=\"50%\" h=\"40\" bg=\"#204060\">\n"
    "    <button id=\"ok\" class=\"hot\" onclick=\"on_ok\">O<!-- split -->K</button>\n"
    "  </panel>\n"
    "  <checkbox id=\"c\" y=\"62\" text=\"Sound\" checked=\"\"/>\n"
    "  <slider id=\"v\" y=\"80\" min=\"0\" max=\"10\" value=\"7\"/>\n"
    "  <label id=\"gone\" hidden=\"true\">bye</label>\n"
    "</mui>\n";

#if MUI_RT_XML
static void compare(const char *xml)
{
    static char a[4096], b[4096];
    uint8_t *bin;
    uint32_t size;
    char why[96];
    mui_rt_error_t e1, e2;
    a[0] = b[0] = 0;
    CHECK(mui_bundle_compile_screen(xml, strlen(xml), &bin, &size, why));
    if (!bin) return;
    mui_rt_doc_t *d1 = mui_rt_load(mui_screen(), xml, strlen(xml), &e1);
    if (d1) { dump(mui_rt_root(d1), 0, a, sizeof a); mui_rt_unload(d1); }
    mui_asset_t asset = MUI_ASSET_MEM(bin);
    mui_rt_doc_t *d2 = mui_rt_load_screen(mui_screen(), &asset, size, &e2);
    if (d2) { dump(mui_rt_root(d2), 0, b, sizeof b); mui_rt_unload(d2); }
    CHECK(!d1 == !d2 && e1.status == e2.status && !strcmp(e1.tag, e2.tag));
    CHECK(!strcmp(a, b));
    if (strcmp(a, b)) printf("XML:\n%scompiled:\n%s", a, b);
    free(bin);
}
#endif

/* Gives a changed screen a correct CRC, so that only the loader's own checks stand */
static void reseal(uint8_t *bin, uint32_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 16; i < size; i++) {
        crc ^= bin[i];
        for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    for (int i = 0; i < 4; i++) bin[12 + i] = (uint8_t)(~crc >> (8 * i));
}

/* Random changes to the records, with a good CRC. A sanitizer finds an overrun. */
static void fuzz(void)
{
    uint8_t *bin, *copy;
    uint32_t size, seed = 1;
    char why[96];
    mui_rt_error_t e;
    CHECK(mui_bundle_compile_screen(screen, sizeof screen - 1, &bin, &size, why));
    if (!bin) return;
    for (int round = 0; round < 20000; round++) {
        copy = (uint8_t *)malloc(size);
        memcpy(copy, bin, size);
        for (int k = 0; k < 1 + round % 4; k++) {
            seed = seed * 1103515245u + 12345u;
            uint32_t at = 16 + (seed >> 8) % (size - 16);
            seed = seed * 1103515245u + 12345u;
            copy[at] = (uint8_t)(round & 1 ? seed >> 16 : (seed >> 16) % 4);
        }
        reseal(copy, size);
        mui_asset_t a = MUI_ASSET_MEM(copy);
        mui_rt_unload(mui_rt_load_screen(mui_screen(), &a, size, &e));
        free(copy);
    }
    /* more levels than the runtime keeps */
    uint8_t deep[16 + 40 * 10] = { 'M', 'U', 'V', '1', 1 };
    uint32_t n = 16;
    for (int i = 0; i < 40; i++) {
        static const uint8_t start_panel[] = { 1, 7, 0, 0, 'p', 'a', 'n', 'e', 'l', 0 };
        memcpy(deep + n, start_panel, sizeof start_panel);
        n += sizeof start_panel;
    }
    for (int i = 0; i < 4; i++) deep[8 + i] = (uint8_t)(n >> (8 * i));
    reseal(deep, n);
    mui_asset_t a = MUI_ASSET_MEM(deep);
    CHECK(!mui_rt_load_screen(mui_screen(), &a, n, &e) && e.status == MUI_RT_E_READ);
    free(bin);
}

static void damage(void)
{
    uint8_t *bin, *copy;
    uint32_t size;
    char why[96];
    mui_rt_error_t e;
    CHECK(mui_bundle_compile_screen(screen, sizeof screen - 1, &bin, &size, why));
    if (!bin) return;
    for (uint32_t len = 0; len < size; len++) {                 /* every truncation, sized to catch overruns */
        copy = (uint8_t *)malloc(len ? len : 1);
        memcpy(copy, bin, len);
        mui_asset_t a = MUI_ASSET_MEM(copy);
        CHECK(!mui_rt_load_screen(mui_screen(), &a, len, &e) && e.status != MUI_RT_OK);
        free(copy);
    }
    for (uint32_t at = 0; at < size; at++) {                    /* every byte, changed in three ways */
        static const uint8_t flip[] = { 1, 0x80, 0xFF };
        if (at >= 5 && at < 8) continue;                        /* spare */
        for (int k = 0; k < 3; k++) {
            copy = (uint8_t *)malloc(size);
            memcpy(copy, bin, size);
            copy[at] ^= flip[k];
            mui_asset_t a = MUI_ASSET_MEM(copy);
            mui_rt_doc_t *d = mui_rt_load_screen(mui_screen(), &a, size, &e);
            CHECK(!d);
            mui_rt_unload(d);
            free(copy);
        }
    }
    free(bin);
}

static void bundle(void)
{
    static const char home[] = "<mui><button id=\"go\" goto=\"next\">Go</button></mui>";
    static const char next[] = "<mui><label id=\"n\">Next</label></mui>";
    static const char stale[] = "<mui><label id=\"stale\">XML</label></mui>";   /* never loaded */
    uint8_t *h, *n;
    uint32_t hs, ns;
    char why[96];
    CHECK(mui_bundle_compile_screen(home, sizeof home - 1, &h, &hs, why));
    CHECK(mui_bundle_compile_screen(next, sizeof next - 1, &n, &ns, why));
    if (!h || !n) return;
    const mui_bundle_item_t items[] = {
        { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, h, hs, 1 },
        { "next", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, n, ns, 2 },
        { "next", MUI_BUNDLE_XML, MUI_SECTION_SCREENS, stale, sizeof stale - 1, 0 },
    };
    mui_bundle_image_t img;
    mui_bundle_t b;
    CHECK(mui_bundle_write(items, 3, NULL, &img));
    mui_asset_t file = MUI_ASSET_MEM(img.file);
    CHECK(mui_bundle_open(&b, &file) && mui_rt_set_bundle(&b));
    CHECK(mui_bundle_screen(&b, "home") == 1 && mui_bundle_screen(&b, "next") == 2);
    CHECK(mui_rt_navigate("home"));
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "go"));
    CHECK(mui_rt_navigate("next"));
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "n"));   /* the compiled one, not the XML */
    mui_rt_unload(mui_rt_page());
    CHECK(mui_rt_set_bundle(NULL));
    mui_bundle_free(&img);
    free(h);
    free(n);
}

int main(void)
{
    mui_display_t d = { 0 };
    d.width = 128; d.height = 128; d.band_lines = 8; d.flush = flush;
    CHECK(mui_init(&d));
    static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button,
                                                &mui_rt_tag_checkbox, &mui_rt_tag_slider };
    mui_rt_register(tags, 6);
#if MUI_RT_XML
    compare(screen);
    compare("<mui/>");
    compare("<mui><nothing/></mui>");                        /* the same error for an unknown tag */
    compare("<mui><slider min=\"5\" max=\"1\"/></mui>");     /* and for a bad value */
#endif
    damage();
    fuzz();
    bundle();

    uint8_t *bin;
    uint32_t size;
    char why[96];
    CHECK(!mui_bundle_compile_screen("<mui><label></mui>", 20, &bin, &size, why) && !bin && why[0]);
    mui_deinit();
    printf(failures ? "%d failures\n" : "rt_screen: all passed\n", failures);
    return failures != 0;
}
