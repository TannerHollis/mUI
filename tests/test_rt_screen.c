/* SPDX-License-Identifier: Apache-2.0 */
/* Compiled screens: each one builds what its markup says, and damaged data is
 * refused without a leak. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint32_t g_hash = 2166136261u;
static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area;
    for (uint32_t i = 0; i < len; i++) g_hash = (g_hash ^ pixels[i]) * 16777619u;
    mui_display_flush_done();
}

static uint8_t flash[16384];
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx;
    memcpy(dst, flash + addr, len);
    mui_storage_read_done();
}

/* Loads `bin` from memory, in place, or from storage, through the window, and
 * returns the hash of the pixels, or 0 */
static uint32_t load_hash(const uint8_t *bin, uint32_t size, bool external, mui_rt_error_t *e)
{
    mui_asset_t a = MUI_ASSET_MEM(bin);
    if (external) {
        memcpy(flash + 64, bin, size);
        a = (mui_asset_t)MUI_ASSET_EXT(64);
    }
    mui_rt_doc_t *d = mui_rt_load_screen(mui_screen(), &a, size, e);
    if (!d) return 0;
    g_hash = 2166136261u;
    mui_invalidate_all();
    mui_refresh();
    const uint32_t h = g_hash;
    mui_rt_unload(d);
    mui_refresh();
    return h;
}

/* A screen with long rows, a long chart, and long text builds the same from
 * memory and from storage: the rows and the numbers stream past the window */
static void two_ways(void)
{
    static const mui_storage_t storage = { read_async, NULL, NULL, NULL, 0 };
    char text[4096];
    size_t n = (size_t)snprintf(text, sizeof text, "<mui><label w=\"120\" wrap=\"words\" align=\"center\">");
    for (int i = 0; i < 300; i++) text[n++] = (char)('a' + i % 26);
    /* a tag's attributes fit in `MUI_XML_BUF_MAX` (384) bytes, and these pass the window of 288 */
    n += (size_t)snprintf(text + n, sizeof text - n, "</label><listbox y=\"20\" w=\"100\" h=\"60\" items=\"");
    for (int i = 0; i < 30; i++) n += (size_t)snprintf(text + n, sizeof text - n, "%srow %04d", i ? "|" : "", i);
    n += (size_t)snprintf(text + n, sizeof text - n, "\"/><chart y=\"80\" w=\"120\" h=\"40\" max=\"10\" values=\"");
    for (int i = 0; i < 170; i++) n += (size_t)snprintf(text + n, sizeof text - n, "%s%d", i ? "," : "", (i * 7) % 10);
    n += (size_t)snprintf(text + n, sizeof text - n, "\"/><dialog open=\"true\" title=\"Title\" message=\"A message\" buttons=\"Yes,No\"/></mui>");
    uint8_t *bin = NULL;
    uint32_t size = 0;
    char why[96];
    mui_rt_error_t e;
    CHECK(mui_bundle_compile_screen(text, n, &bin, &size, why));
    if (!bin) { printf("%s\n", why); return; }
    CHECK(size + 64 <= sizeof flash);
    CHECK(mui_storage_init(&storage, NULL, 512));
    const uint32_t in_place = load_hash(bin, size, false, &e);
    CHECK(in_place != 0);
    CHECK(load_hash(bin, size, true, &e) == in_place);
    /* a head that asks for more window than the firmware has: only storage needs one */
    bin[12] = 0xFF;
    bin[13] = 0x7F;
    CHECK(load_hash(bin, size, true, &e) == 0 && e.status == MUI_RT_E_MEMORY && !strcmp(e.tag, "window"));
    CHECK(load_hash(bin, size, false, &e) == in_place);
    bin[14] = MUI_RT_DEPTH_MAX + 1;     /* deeper than the firmware's frames */
    CHECK(load_hash(bin, size, false, &e) == 0 && e.status == MUI_RT_E_MEMORY && !strcmp(e.tag, "depth"));
    free(bin);
    /* strings past 288 bytes in one element are refused when the screen compiles */
    char big[700];
    n = (size_t)snprintf(big, sizeof big, "<mui><dialog title=\"");
    for (int i = 0; i < 150; i++) big[n++] = 't';
    n += (size_t)snprintf(big + n, sizeof big - n, "\" message=\"");
    for (int i = 0; i < 150; i++) big[n++] = 'm';
    n += (size_t)snprintf(big + n, sizeof big - n, "\"/></mui>");
    CHECK(!mui_bundle_compile_screen(big, n, &bin, &size, why) && strstr(why, "288 bytes"));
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

/* Random changes to the operations. A sanitizer finds an overrun. */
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
        mui_asset_t a = MUI_ASSET_MEM(copy);
        mui_rt_unload(mui_rt_load_screen(mui_screen(), &a, size, &e));
        free(copy);
    }
    /* more levels than the head says */
    uint8_t deep[16 + 40 * 5] = { 'M', 'U', 'V', '2', 2 };
    uint32_t n = 16;
    for (int i = 0; i < 40; i++) {
        static const uint8_t new_panel[] = { 1, 2, 0, 1, 0 };   /* NEW, 2 bytes: panel, with a box */
        memcpy(deep + n, new_panel, sizeof new_panel);
        n += sizeof new_panel;
    }
    for (int i = 0; i < 4; i++) deep[8 + i] = (uint8_t)(n >> (8 * i));
    deep[12] = 2;                       /* the longest operation */
    deep[14] = 8;                       /* how deep it nests */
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
    /* Every byte, changed in three ways. A screen has no CRC, so a change to a value
     * can still load: nothing may read outside the data, or leak. A change to the
     * format or the size is always refused. */
    for (uint32_t at = 0; at < size; at++) {
        static const uint8_t flip[] = { 1, 0x80, 0xFF };
        for (int k = 0; k < 3; k++) {
            copy = (uint8_t *)malloc(size);
            memcpy(copy, bin, size);
            copy[at] ^= flip[k];
            mui_asset_t a = MUI_ASSET_MEM(copy);
            mui_rt_doc_t *d = mui_rt_load_screen(mui_screen(), &a, size, &e);
            if (at < 5 || (at >= 8 && at < 12)) CHECK(!d && e.status == MUI_RT_E_READ);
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
    uint8_t *h, *n;
    uint32_t hs, ns;
    char why[96];
    CHECK(mui_bundle_compile_screen(home, sizeof home - 1, &h, &hs, why));
    CHECK(mui_bundle_compile_screen(next, sizeof next - 1, &n, &ns, why));
    if (!h || !n) return;
    const mui_bundle_item_t items[] = {
        { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, h, hs, 1 },
        { "next", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, n, ns, 2 },
    };
    mui_bundle_image_t img;
    mui_bundle_t b;
    CHECK(mui_bundle_write(items, 2, NULL, &img));
    mui_asset_t file = MUI_ASSET_MEM(img.file);
    CHECK(mui_bundle_open(&b, &file) && mui_rt_set_bundle(&b));
    CHECK(mui_bundle_screen(&b, "home") == 1 && mui_bundle_screen(&b, "next") == 2);
    CHECK(mui_rt_navigate("home"));
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "go"));
    CHECK(mui_rt_navigate("next"));
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "n"));
    mui_rt_unload(mui_rt_page());
    CHECK(mui_rt_set_bundle(NULL));
    mui_bundle_free(&img);
    free(h);
    free(n);
}

/* Pages in a heap that holds one page and a half: navigation frees the old page before
 * it loads the next, and a page that doesn't fit leaves the old one */
/* A heap of a fixed size, which counts the bytes that it gives */
static size_t g_budget, g_spent;
static void *budget_alloc(size_t n, void *c)
{
    (void)c;
    if (n > g_budget - g_spent) return NULL;
    size_t *p = (size_t *)malloc(sizeof(size_t) * 2 + n);
    if (!p) return NULL;
    p[0] = n;
    g_spent += n;
    return p + 2;
}
static void budget_free(void *q, void *c)
{
    (void)c;
    size_t *p = (size_t *)q - 2;
    g_spent -= p[0];
    free(p);
}

static void pooled_pages(void)
{
    char text[3][700];
    uint8_t *bin[3];
    uint32_t size[3];
    char why[96];
    for (int k = 0; k < 3; k++) {       /* "a" and "b" are alike, "big" is three times as big */
        size_t n = (size_t)snprintf(text[k], sizeof text[k], "<mui><button id=\"%s\" goto=\"b\">Go</button>", k == 1 ? "b" : "go");
        for (int i = 0; i < (k == 2 ? 30 : 10); i++) n += (size_t)snprintf(text[k] + n, sizeof text[k] - n, "<label>row %d</label>", i);
        n += (size_t)snprintf(text[k] + n, sizeof text[k] - n, "</mui>");
        CHECK(mui_bundle_compile_screen(text[k], n, &bin[k], &size[k], why));
        if (!bin[k]) return;
    }
    const mui_bundle_item_t items[] = {
        { "a", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, bin[0], size[0], 1 },
        { "b", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, bin[1], size[1], 2 },
        { "big", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, bin[2], size[2], 3 },
    };
    mui_bundle_image_t img;
    mui_bundle_t b;
    CHECK(mui_bundle_write(items, 3, NULL, &img));
    mui_asset_t file = MUI_ASSET_MEM(img.file);
    mui_display_t d = { 0 };
    d.width = 128; d.height = 128; d.band_lines = 8; d.flush = flush;
    /* measure one page with all the memory */
    g_budget = (size_t)-1;
    mui_rt_set_heap(budget_alloc, budget_free, NULL);
    CHECK(mui_rt_mem_setup(&d) && mui_init(&d));
    const size_t base = g_spent;
    CHECK(mui_bundle_open(&b, &file) && mui_rt_set_bundle(&b));
    CHECK(mui_rt_navigate("a"));
    mui_rt_poll();
    const size_t one = g_spent;
    mui_rt_unload(mui_rt_page());
    mui_deinit();
    /* room for one page and a half */
    g_budget = base + (one - base) * 3 / 2;
    d.bands[0] = d.bands[1] = NULL;
    CHECK(mui_rt_mem_setup(&d) && mui_init(&d));
    for (int i = 0; i < 4; i++) {
        CHECK(mui_rt_navigate(i % 2 ? "b" : "a"));
        mui_rt_poll();
        CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), i % 2 ? "b" : "go"));
    }
    CHECK(mui_rt_navigate("big"));      /* too big: "b" comes back */
    mui_rt_poll();
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "b"));
    mui_rt_unload(mui_rt_page());
    CHECK(mui_rt_set_bundle(NULL));
    mui_deinit();
    mui_rt_set_heap(NULL, NULL, NULL);          /* malloc() again, for the tests after */
    mui_rt_mem_setup(NULL);
    mui_bundle_free(&img);
    for (int k = 0; k < 3; k++) free(bin[k]);
}

int main(void)
{
    mui_display_t d = { 0 };
    d.width = 128; d.height = 128; d.band_lines = 8; d.flush = flush;
    CHECK(mui_init(&d));
    static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button,
                                                &mui_rt_tag_checkbox, &mui_rt_tag_slider, &mui_rt_tag_listbox,
                                                &mui_rt_tag_chart, &mui_rt_tag_dialog };
    mui_rt_register(tags, 9);
    two_ways();
    damage();
    fuzz();
    bundle();

    uint8_t *bin;
    uint32_t size;
    char why[96];
    CHECK(!mui_bundle_compile_screen("<mui><label></mui>", 20, &bin, &size, why) && !bin && why[0]);
    mui_deinit();
    pooled_pages();
    printf(failures ? "%d failures\n" : "rt_screen: all passed\n", failures);
    return failures != 0;
}
