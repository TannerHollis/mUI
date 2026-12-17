/* Mutates a document at random and loads it. Nothing may crash, overrun a
 * buffer, or leak, whatever the bytes are. Build with a sanitizer for the most
 * value. Usage: fuzz_rt [seed] [iterations] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt.h>

extern const uint8_t test_font[];
static const mui_font_t font_mem = MUI_FONT_MEM(test_font);

#define W 120
#define H 90
static int live;
static uint32_t rng;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static void *count_alloc(size_t n, void *c) { (void)c; live++; return malloc(n); }
static void count_free(void *p, void *c) { (void)c; if (p) live--; free(p); }
static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    mui_display_flush_done();
}
static void any(mui_obj_t *o, mui_event_t e, void *u) { (void)o; (void)e; (void)u; }
static const mui_rt_handler_entry_t handlers[] = { { "h", any } };

static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_checkbox,
    &mui_rt_tag_toggle, &mui_rt_tag_slider, &mui_rt_tag_progress, &mui_rt_tag_separator, &mui_rt_tag_textfield,
};

static const char seed_doc[] =
    "<?xml version=\"1.0\"?><mui><panel id=\"a\" x=\"5\" y=\"5\" w=\"50%\" h=\"40\" bg=\"#123\" radius=\"4\" border=\"2\" shadow=\"3\">"
    "<label x=\"2\" y=\"2\" color=\"red\" align=\"center\" wrap=\"words\">Hello &amp; <![CDATA[<x>]]> there</label>"
    "<button id=\"b\" x=\"2\" y=\"20\" onclick=\"h\" onchange=\"h\">Go</button></panel>"
    "<checkbox checked text=\"c\"/><toggle on/><slider min=\"-5\" max=\"5\" value=\"9\"/><progress value=\"50\"/>"
    "<separator x=\"0\" y=\"80\" w=\"100%\" h=\"1\"/><textfield capacity=\"8\" text=\"t\" opacity=\"128\" hidden disabled/>"
    "<!-- c --></mui>";

int main(int argc, char **argv)
{
    uint32_t seed = argc > 1 ? (uint32_t)atoi(argv[1]) : 1;
    int iters = argc > 2 ? atoi(argv[2]) : 5000;
    mui_display_t d = { 0 };
    rng = seed * 2654435761u + 12345u;
    mui_set_allocator(count_alloc, count_free, NULL);
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    if (!mui_init(&d)) return 1;
    mui_style()->font = &font_mem;
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_set_handlers(handlers, 1);
    int base = live, loaded = 0;

    for (int it = 0; it < iters; it++) {
        char doc[sizeof seed_doc + 64];
        size_t len = sizeof seed_doc - 1;
        memcpy(doc, seed_doc, len);
        for (int m = (int)(rnd() % 6); m >= 0; m--) {
            if (!len) break;
            size_t at = rnd() % len;
            switch (rnd() % 5) {
            case 0: doc[at] = (char)rnd(); break;                              /* any byte */
            case 1: doc[at] = "<>&;\"'/=![]-? \n"[rnd() % 15]; break;          /* markup characters */
            case 2: len = at; break;                                           /* truncate */
            case 3: if (len + 8 < sizeof doc) { memmove(doc + at + 8, doc + at, len - at); memcpy(doc + at, "&#x41;<a/>", 8); len += 8; } break;
            default: memcpy(doc + at, doc + (rnd() % len), 1); break;
            }
        }
        /* feed in uneven chunks */
        mui_rt_load_t *L = mui_rt_begin(mui_screen());
        if (!L) { puts("begin failed"); return 1; }
        for (size_t at = 0; at < len;) {
            size_t n = 1 + rnd() % 23;
            if (n > len - at) n = len - at;
            if (!mui_rt_feed(L, doc + at, n)) break;
            at += n;
        }
        mui_rt_error_t err;
        mui_rt_doc_t *r = mui_rt_end(L, &err);
        if (r) {
            loaded++;
            mui_refresh();
            mui_rt_unload(r);
        }
        mui_refresh();
        if (live != base) { printf("leak after iteration %d: %d blocks\n", it, live - base); return 1; }
    }
    mui_deinit();
    printf("fuzz_rt seed %u: %d of %d documents loaded\n", seed, loaded, iters);
    return live == 0 ? 0 : 1;
}
