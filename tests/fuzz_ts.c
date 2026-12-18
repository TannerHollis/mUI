/* Mutates a script at random and runs it in a document. Nothing may crash,
 * overrun a buffer, read an uninitialized value, or leak, whatever the bytes
 * are. Build with a sanitizer for the most value.
 * Usage: fuzz_ts [seed] [iterations] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt_ts.h>
#include "load_text.h"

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

static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_checkbox,
    &mui_rt_tag_toggle, &mui_rt_tag_slider, &mui_rt_tag_progress, &mui_rt_tag_textfield,
};

static int32_t native_one(const char *arg) { return (int32_t)strlen(arg); }
static const mui_rt_native_t native = { "one", native_one };
static const mui_rt_native_t *const natives[] = { &native };

static int32_t values[4];
static char names[4][16];
static bool store_get(const char *key, int32_t *v)
{
    for (int i = 0; i < 4; i++) if (names[i][0] && !strcmp(names[i], key)) { *v = values[i]; return true; }
    return false;
}
static bool store_set(const char *key, int32_t v)
{
    for (int i = 0; i < 4; i++) {
        if (!names[i][0] || !strcmp(names[i], key)) {
            if (strlen(key) >= sizeof names[0]) return false;
            strcpy(names[i], key);
            values[i] = v;
            return true;
        }
    }
    return false;
}
static const mui_rt_ts_store_t store = { store_get, store_set };

/* Uses every part of the language, so that a mutation lands in all of it */
static const char seed_script[] =
    "var n = 0\n"
    "array a[4] = 1, 2, 3\n"
    "var row = 0\n"
    "title.text = \"Hi\"\n"
    "bind echo.text = title.text\n"
    "bind box.w = vol.value * 10 + 20\n"
    "on cb.change { n = n + event\nstore.k = n }\n"
    "func on_ok(who, e) {\n"
    "  n = n + 1\n"
    "  a[n % 4] = a[(n + 1) % 4] + a[-1]\n"
    "  row = template(\"Card\", box)\n  template(\"Card\").x = n\n"
    "  row.title.text = \"x\"\n"
    "  who.y = who.y + 1\n"
    "  if n > 3 { box.clear() } elseif n = 2 { vol.hide() } else { vol.show() }\n"
    "  begin()\n"
    "  print \"n=\", n, {<b>}\n"
    "  title.text = text()\n"
    "  vol.animate(\"x\", n * 5, 30)\n"
    "  log(store.get(\"k\", 7))\n"
    "  call(\"one\", title.text)\n"
    "}\n"
    "func tick() { n = n + 2\nwhile n > 20 { n = n - 7 } }\n"
    "every(100, \"tick\")\n"
    "after(150, \"tick\")\n";

static const char *const bits[] = {
    "(", ")", "{", "}", "[", "]", ".", ",", "\"", "$1", "$", "-1", "0", "9999999999", "bind ", "on ",
    "array ", "func ", "if ", "while ", "return ", "store.", "title.", "box.", "vol.", "who.", "find(", "template(\"Card\")", ".title", ".copy",
    "remove(", "navigate(", "text()", "begin()", "x", "=", "+", "*", "/", "%", "<<", "\n", ";", "<", "&", "]]>",
};

static const char head[] =
    "<mui><label id=\"title\" x=\"2\" y=\"2\">T</label><label id=\"echo\" x=\"2\" y=\"14\">E</label>"
    "<button id=\"ok\" x=\"2\" y=\"28\" onclick=\"on_ok\">OK</button><checkbox id=\"cb\" x=\"50\" y=\"28\" text=\"c\"/>"
    "<slider id=\"vol\" x=\"2\" y=\"50\" w=\"60\" h=\"10\" min=\"0\" max=\"10\" value=\"3\"/>"
    "<panel id=\"box\" x=\"70\" y=\"2\" w=\"40\" h=\"80\"/><script type=\"tinyscript\"><![CDATA[";
static const char tail[] = "]]></script></mui>";

static void load_templates(void)
{
    static const char card[] = "<mui><panel w=\"20\" h=\"10\"><label id=\"title\">-</label></panel></mui>";
    static mui_rt_template_t one = { "Card", NULL, 0 };
    uint8_t *screen;
    uint32_t size = 0;
    char why[96];
    if (!mui_bundle_compile_screen(card, sizeof card - 1, &screen, &size, why)) exit(2);
    one.data = screen;                      /* kept until the program ends */
    one.size = size;
    mui_rt_set_templates(&one, 1);
}

static void tap(int x, int y)
{
    mui_input_pointer((int16_t)x, (int16_t)y, true);
    mui_input_pointer((int16_t)x, (int16_t)y, false);
}

int main(int argc, char **argv)
{
    static char memory[3 * 1024];
    uint32_t seed = argc > 1 ? (uint32_t)atoi(argv[1]) : 1;
    int iters = argc > 2 ? atoi(argv[2]) : 2000;
    mui_display_t d = { 0 };
    int base, ran = 0, loaded = 0;

    rng = seed * 2654435761u + 12345u;
    mui_set_allocator(count_alloc, count_free, NULL);
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    if (!mui_init(&d)) return 1;
    mui_style()->font = &font_mem;
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    load_templates();
    mui_rt_set_natives(natives, 1);
    base = live;

    for (int it = 0; it < iters; it++) {
        char script[sizeof seed_script + 160];
        char text[sizeof head + sizeof script + sizeof tail];
        size_t len = sizeof seed_script - 1;
        mui_rt_error_t err;
        mui_rt_doc_t *doc;

        memcpy(script, seed_script, len);
        for (int m = (int)(rnd() % 5); m >= 0; m--) {
            size_t at = rnd() % (len + 1);
            switch (rnd() % 4) {
            case 0:                                         /* flip a byte */
                if (len) script[rnd() % len] = (char)(rnd() & 0x7f ? rnd() & 0x7f : 1);
                break;
            case 1: {                                       /* insert a token */
                const char *bit = bits[rnd() % (sizeof bits / sizeof bits[0])];
                size_t n = strlen(bit);
                if (len + n < sizeof script) {
                    memmove(script + at + n, script + at, len - at);
                    memcpy(script + at, bit, n);
                    len += n;
                }
                break;
            }
            case 2: {                                       /* delete a run */
                size_t n = 1 + rnd() % 12;
                if (at + n > len) n = len - at;
                memmove(script + at, script + at + n, len - at - n);
                len -= n;
                break;
            }
            default:                                        /* cut it short */
                len = at;
                break;
            }
        }
        script[len] = 0;

        if (mui_rt_ts_init(memory, sizeof memory)) {
            mui_rt_ts_set_store(&store);
            snprintf(text, sizeof text, "%s%s%s", head, script, tail);
            doc = load_text(mui_screen(), text, strlen(text), &err);
            if (doc) {
                loaded++;
                mui_refresh();
                tap(5, 30);
                tap(52, 30);
                tap(5, 55);
                mui_rt_tick(60);
                mui_tick(40);
                tap(5, 30);
                mui_rt_tick(200);
                mui_refresh();
                mui_rt_unload(doc);
            }
            mui_rt_ts_exec(script);                         /* the same text, with no document */
            mui_rt_ts_deinit();
            ran++;
        }
        mui_rt_timer_cancel_all();
        mui_refresh();
        if (live != base) { printf("leak at iteration %d: %d blocks\n", it, live - base); return 1; }
    }
    mui_deinit();
    printf("fuzz_ts seed %u: %d runs, %d documents loaded\n", (unsigned)seed, ran, loaded);
    return live == 0 ? 0 : 1;
}
