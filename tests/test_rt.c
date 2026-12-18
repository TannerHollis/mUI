/* Tests for the markup parser and the runtime. Built for every pixel format. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt.h>
#include "load_text.h"
#include <mui/mui_xml.h>
#include <mui/mui_rt_schema.h>

extern const uint8_t test_font[];
static const mui_font_t font_mem = MUI_FONT_MEM(test_font);
static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* --------------------------------------------------------------- the parser */

static char log_buf[1024];
static void add(const char *s) { strncat(log_buf, s, sizeof log_buf - strlen(log_buf) - 1); }

static bool on_start(void *u, const char *tag, const mui_xml_attr_t *a, uint8_t n)
{
    (void)u;
    add("<"); add(tag);
    for (uint8_t i = 0; i < n; i++) { add(" "); add(a[i].name); add("="); add(a[i].value); }
    add(">");
    return true;
}
static bool on_end(void *u, const char *tag) { (void)u; add("</"); add(tag); add(">"); return true; }
static bool on_text(void *u, const char *t, uint16_t n)
{
    char tmp[200];
    (void)u;
    memcpy(tmp, t, n);
    tmp[n] = 0;
    add("["); add(tmp); add("]");
    return true;
}
static const mui_xml_handler_t log_handler = { on_start, on_end, on_text };

/* Parses in chunks of `step` bytes. A step of 0 means everything at once. */
static bool parse(const char *text, size_t step, mui_xml_t *x)
{
    size_t len = strlen(text);
    log_buf[0] = 0;
    mui_xml_init(x, &log_handler, NULL);
    if (!step) step = len ? len : 1;
    for (size_t i = 0; i < len; i += step)
        if (!mui_xml_feed(x, text + i, len - i < step ? len - i : step)) return false;
    return mui_xml_finish(x);
}

/* Text pieces can be split differently by chunking, so compare without the
 * boundaries between them. */
static void squash(char *s)
{
    char *w = s;
    for (char *r = s; *r; r++) {
        if (*r == ']' && r[1] == '[') { r++; continue; }
        *w++ = *r;
    }
    *w = 0;
}

static void test_parser(void)
{
    static mui_xml_t x;
    char whole[1024];

    const char *doc =
        "<?xml version=\"1.0\"?><!DOCTYPE a><!-- note --><a id=\"1\" b='two' flag>"
        "text &lt;&amp;&gt;&quot;&apos; &#65;&#x42;&#x20AC;<b/><![CDATA[<raw>]]> tail</a>";
    CHECK(parse(doc, 0, &x));
    squash(log_buf);
    strcpy(whole, log_buf);
    CHECK(strstr(whole, "<a id=1 b=two flag=>") == whole);
    CHECK(strstr(whole, "[text <&>\"' AB\xE2\x82\xAC]"));
    CHECK(strstr(whole, "<b></b>"));
    CHECK(strstr(whole, "[<raw> tail]"));
    CHECK(strstr(whole, "</a>"));

    /* the same result for any chunk size, down to one byte */
    for (size_t step = 1; step <= 7; step++) {
        CHECK(parse(doc, step, &x));
        squash(log_buf);
        CHECK(!strcmp(log_buf, whole));
    }

    /* errors */
    CHECK(!parse("<a><b></a>", 0, &x) && x.error == MUI_XML_E_MISMATCH);
    CHECK(!parse("<a>", 0, &x) && x.error == MUI_XML_E_INCOMPLETE);
    CHECK(!parse("<a b=c/>", 0, &x) && x.error == MUI_XML_E_SYNTAX);
    CHECK(!parse("<a>&bogus;</a>", 0, &x) && x.error == MUI_XML_E_SYNTAX);
    CHECK(!parse("<a>\n\n</b>", 0, &x) && x.line == 3);
    CHECK(!parse("<>", 0, &x));
    CHECK(!parse("</a>", 0, &x) && x.error == MUI_XML_E_MISMATCH);
    CHECK(!parse("<a><a><a><a><a><a><a><a><a><a><a><a><a><a><a><a><a>", 0, &x) && x.error == MUI_XML_E_TOO_DEEP);

    char big[600] = "<a x=\"";
    memset(big + 6, 'v', 500);
    strcpy(big + 506, "\"/>");
    CHECK(!parse(big, 0, &x) && x.error == MUI_XML_E_TOO_BIG);

    char many[400] = "<a";
    for (int i = 0; i < 20; i++) strcat(many, " a=\"\"");
    strcat(many, "/>");
    CHECK(!parse(many, 0, &x) && x.error == MUI_XML_E_TOO_MANY_ATTRS);

    /* input after an error is ignored */
    CHECK(!mui_xml_feed(&x, "<ok/>", 5));
    CHECK(mui_xml_error_text(MUI_XML_E_SYNTAX)[0] != 0);

    /* long text arrives in pieces, and none is lost */
    char longtext[300] = "<a>";
    memset(longtext + 3, 'z', 200);
    strcpy(longtext + 203, "</a>");
    CHECK(parse(longtext, 0, &x));
    squash(log_buf);
    CHECK(strlen(log_buf) >= 200);
}

/* ------------------------------------------------------------- the runtime */

#define W 160
#define H 120
static uint8_t panel[MUI_STRIDE(W) * H];
static int live;

static void *count_alloc(size_t n, void *c) { (void)c; live++; return malloc(n); }
static void count_free(void *p, void *c) { (void)c; if (p) live--; free(p); }

static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)len;
    for (int y = 0; y < a->h; y++)
        memcpy(panel + (size_t)(a->y + y) * MUI_STRIDE(W), p + (size_t)y * MUI_STRIDE(a->w),
               MUI_STRIDE(a->w) <= MUI_STRIDE(W) ? MUI_STRIDE(a->w) : 0);
    mui_display_flush_done();
}

static int clicks, changes;
static char last_name[32];
static void on_ok(mui_obj_t *o, mui_event_t ev, void *u) { (void)o; (void)u; if (ev == MUI_EV_CLICKED) clicks++; }
static void on_chg(mui_obj_t *o, mui_event_t ev, void *u) { (void)o; (void)u; if (ev == MUI_EV_CHANGED) changes++; }
static int picked = -99;
static void on_pick(mui_obj_t *o, mui_event_t ev, void *u)
{
    (void)u;
    if (ev == MUI_EV_CLICKED) { clicks++; picked = mui_dialog_choice(o); }
}
static const mui_rt_handler_entry_t handlers[] = { { "on_ok", on_ok }, { "on_chg", on_chg }, { "on_pick", on_pick } };

static const mui_rt_tag_t *const all_tags[] = {
    &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_checkbox,
    &mui_rt_tag_toggle, &mui_rt_tag_slider, &mui_rt_tag_progress, &mui_rt_tag_separator,
    &mui_rt_tag_textfield, &mui_rt_tag_row, &mui_rt_tag_column, &mui_rt_tag_grid,
    &mui_rt_tag_tabview, &mui_rt_tag_tab, &mui_rt_tag_keyboard, &mui_rt_tag_dialog,
    &mui_rt_tag_scrollview, &mui_rt_tag_listbox, &mui_rt_tag_combobox, &mui_rt_tag_roller, &mui_rt_tag_radio,
    &mui_rt_tag_textarea, &mui_rt_tag_arc, &mui_rt_tag_spinner, &mui_rt_tag_scrollbar, &mui_rt_tag_tooltip,
    &mui_rt_tag_chart,
};

static void start(void)
{
    mui_display_t d = { 0 };
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    CHECK(mui_init(&d));
    mui_rt_register(all_tags, sizeof all_tags / sizeof all_tags[0]);
    mui_rt_set_handlers(handlers, 3);
    mui_style()->font = &font_mem;
}

static const char app[] =
    "<mui>\n"
    "  <panel id=\"card\" x=\"10\" y=\"10\" w=\"50%\" h=\"80\" bg=\"#223344\" radius=\"6\" border=\"1\" border-color=\"red\">\n"
    "    <label id=\"title\" x=\"4\" y=\"4\" color=\"white\">  Hello,\n   <![CDATA[<world>]]>  </label>\n"
    "    <button id=\"ok\" x=\"4\" y=\"30\" onclick=\"on_ok\">OK</button>\n"
    "    <checkbox id=\"cb\" x=\"4\" y=\"56\" text=\"Remember\" checked onchange=\"on_chg\"/>\n"
    "  </panel>\n"
    "  <slider id=\"vol\" x=\"10\" y=\"96\" w=\"100\" h=\"16\" min=\"0\" max=\"10\" value=\"4\"/>\n"
    "  <label id=\"gone\" hidden>x</label>\n"
    "</mui>\n";

static void check_app(const mui_rt_doc_t *doc)
{
    CHECK(doc);
    if (!doc) return;
    mui_obj_t *title = mui_rt_find(doc, "title"), *ok = mui_rt_find(doc, "ok"), *card = mui_rt_find(doc, "card");
    CHECK(title && mui_is_label(title) && !strcmp(mui_label_text(title), "Hello, <world>"));
    CHECK(ok && mui_is_button(ok));
    CHECK(card && mui_is_panel(card));
    CHECK(mui_obj_screen_rect(card).w == W / 2 && mui_obj_screen_rect(card).x == 10);
    CHECK(mui_checkbox_checked(mui_rt_find(doc, "cb")));
    CHECK(mui_slider_value(mui_rt_find(doc, "vol")) == 4);
    CHECK(mui_obj_screen_rect(title).w > 0 && mui_obj_screen_rect(title).h > 0); /* sized to its text */
    CHECK(mui_obj_screen_rect(ok).w > 16);
    CHECK(!mui_rt_find(doc, "nope") && !mui_rt_find(doc, NULL));
    CHECK(mui_rt_root(doc) != NULL);
}

static void test_runtime(void)
{
    mui_rt_error_t err;
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), app, sizeof app - 1, &err);
    CHECK(err.status == MUI_RT_OK);
    check_app(doc);
    mui_refresh();

    /* a click reaches the named handler, and a change reaches another */
    mui_rect_t r = mui_obj_screen_rect(mui_rt_find(doc, "ok"));
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
    CHECK(clicks == 1);
    r = mui_obj_screen_rect(mui_rt_find(doc, "cb"));
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
    CHECK(changes == 1 && !mui_checkbox_checked(mui_rt_find(doc, "cb")));
    mui_refresh();

    /* a second copy of the screen builds the same tree */
    mui_rt_doc_t *doc2 = load_text(mui_screen(), app, sizeof app - 1, &err);
    check_app(doc2);

    mui_rt_unload(doc2);
    mui_rt_unload(doc);
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);                   /* nothing leaked */
}

/* `onclick` on a panel hears a tap on the panel, on its label, and on its button */
static void test_click_on_panel(void)
{
    static const char doc_text[] =
        "<mui><panel w=\"100\" h=\"80\" onclick=\"on_ok\"><label id=\"l\" x=\"4\" y=\"4\">name</label>"
        "<button id=\"b\" x=\"4\" y=\"40\">go</button></panel></mui>";
    static const char *const ids[] = { "l", "b" };
    mui_rt_error_t err;
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), doc_text, sizeof doc_text - 1, &err);
    CHECK(doc);
    mui_refresh();
    clicks = 0;
    for (int i = 0; i < 2; i++) {
        mui_rect_t r = mui_obj_screen_rect(mui_rt_find(doc, ids[i]));
        mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
        mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
    }
    mui_input_pointer(95, 75, true);
    mui_input_pointer(95, 75, false);
    CHECK(clicks == 3 * MUI_CFG_CLICK_UP);
    mui_rt_unload(doc);
    mui_deinit();
}

static void test_runtime_errors(void)
{
    mui_rt_error_t err;
    start();
    int before = live;
    /* the build refuses what is wrong in the markup, with the line */
    static const struct { const char *text, *why; } bad[] = {
        { "<mui>\n<bogus/></mui>", "line 2: unknown element <bogus>" },
        { "<mui><label>x</mui>", "line 1:" },
        { "<mui><slider min=\"5\" max=\"1\"/></mui>", "max must be above min in <slider>" },
        { "<mui><arc min=\"5\" max=\"5\"/></mui>", "max must be above min in <arc>" },
        { "<mui><script type=\"muis\"><label/></script></mui>", "inside <script>" },
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        uint8_t *screen = NULL;
        uint32_t size = 0;
        char why[96];
        CHECK(!mui_bundle_compile_screen(bad[i].text, strlen(bad[i].text), &screen, &size, why) && !screen);
        if (!strstr(why, bad[i].why)) printf("compile error %u: %s\n", (unsigned)i, why);
        CHECK(strstr(why, bad[i].why) != NULL);
    }
    /* a tag that the firmware doesn't register: the error names its number */
    static const mui_rt_tag_t *const root_only[] = { &mui_rt_tag_mui };
    mui_rt_register(root_only, 1);
    CHECK(!load_text(mui_screen(), "<mui><label>x</label></mui>", strlen("<mui><label>x</label></mui>"), &err) &&
          err.status == MUI_RT_E_TAG && !strcmp(err.tag, "#2"));
    mui_rt_register(all_tags, sizeof all_tags / sizeof all_tags[0]);
    CHECK(mui_rt_error_text(&err)[0] != 0);
    CHECK(live == before);              /* a failed load frees everything */
    CHECK(!load_text(NULL, "<mui/>", strlen("<mui/>"), &err));

    /* nothing registered: every tag is unknown */
    mui_rt_register(NULL, 0);
    CHECK(!load_text(mui_screen(), "<mui/>", strlen("<mui/>"), &err) && err.status == MUI_RT_E_TAG);
    mui_deinit();
}

/* The pool: every allocation comes from one block, a screen gives all of its
 * memory back when it unloads, and a full pool fails the load cleanly */
static void test_pool(void)
{
    static uint64_t memory[8192];       /* 64 KB */
    static const char screen[] = "<mui><label id=\"a\">one</label><button onclick=\"on_ok\">two</button>"
                                 "<listbox items=\"x|y|z\"/><textfield capacity=\"40\" text=\"hi\"/></mui>";
    size_t base, used, peak;
    mui_rt_error_t err;
    CHECK(!mui_rt_set_pool(memory, 8));
    CHECK(mui_rt_set_pool((uint8_t *)memory + 1, sizeof memory - 1));  /* it aligns the start */
    start();
    mui_rt_pool_usage(&base, NULL);
    CHECK(base > 0);                    /* the display's buffer */
    mui_rt_doc_t *d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
    CHECK(d != NULL);
    mui_rt_pool_usage(&used, &peak);
    CHECK(used > base && peak >= used);
    mui_rt_unload(d);
    mui_refresh();
    mui_rt_pool_usage(&used, NULL);
    CHECK(used == base);
    for (int i = 0; i < 50; i++) {      /* load and unload: freed blocks merge, so the pool never runs out */
        d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
        CHECK(d != NULL);
        mui_rt_unload(d);
    }
    mui_rt_pool_usage(&used, NULL);
    CHECK(used == base);
    mui_deinit();
    mui_rt_pool_usage(&used, NULL);
    CHECK(used == 0);
    /* a pool with room for the display and half the screen */
    const size_t need = peak;
    CHECK(mui_rt_set_pool(memory, base + (need - base) / 2));
    start();
    CHECK(!load_text(mui_screen(), screen, sizeof screen - 1, &err) && err.status == MUI_RT_E_MEMORY);
    mui_rt_pool_usage(&used, NULL);
    CHECK(used == base);                /* the failed load gave everything back */
    mui_deinit();
    mui_set_allocator(count_alloc, count_free, NULL);
}

/* The heap: your functions, which see each size with the runtime's header, and
 * the runtime counts what was asked for; a failure fails the load and gives
 * everything back. With NULL, malloc() and free(). */
static size_t g_heap_asked;             /* the bytes that the runtime asked of the functions below, now */
static int g_heap_left = -1;            /* the allocations before one fails, or -1 */

static void *heap_alloc_fn(size_t n, void *c)
{
    CHECK(c == &g_heap_asked);
    if (g_heap_left == 0) return NULL;
    if (g_heap_left > 0) g_heap_left--;
    size_t *p = (size_t *)malloc(sizeof(size_t) * 2 + n);
    if (!p) return NULL;
    p[0] = n;
    g_heap_asked += n;
    live++;
    return p + 2;
}

static void heap_free_fn(void *ptr, void *c)
{
    (void)c;
    size_t *p = (size_t *)ptr - 2;
    g_heap_asked -= p[0];
    live--;
    free(p);
}

static void test_heap(void)
{
    static const char screen[] = "<mui><label id=\"a\">one</label><button onclick=\"on_ok\">two</button>"
                                 "<listbox items=\"x|y|z\"/><textfield capacity=\"40\" text=\"hi\"/></mui>";
    size_t base, used, peak;
    mui_rt_error_t err;
    const int before = live;
    CHECK(mui_rt_set_heap(heap_alloc_fn, heap_free_fn, &g_heap_asked));
    start();
    mui_rt_pool_usage(&base, NULL);
    const int blocks = live - before;
    CHECK(base > 0 && g_heap_asked == base + (size_t)blocks * sizeof(void *));  /* a header a block */
    mui_rt_doc_t *d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
    CHECK(d != NULL);
    mui_rt_pool_usage(&used, &peak);
    const int screen_blocks = live - before - blocks;
    CHECK(used > base && peak >= used && g_heap_asked == used + (size_t)(live - before) * sizeof(void *));
    mui_rt_unload(d);
    mui_refresh();
    mui_rt_pool_usage(&used, NULL);
    CHECK(used == base && live - before == blocks);
    /* the heap runs out halfway through the screen */
    g_heap_left = screen_blocks / 2;
    CHECK(!load_text(mui_screen(), screen, sizeof screen - 1, &err) && err.status == MUI_RT_E_MEMORY);
    g_heap_left = -1;
    mui_rt_pool_usage(&used, NULL);
    CHECK(used == base && live - before == blocks);     /* the failed load gave everything back */
    mui_deinit();
    mui_rt_pool_usage(&used, NULL);
    CHECK(used == 0 && live == before && g_heap_asked == 0);
#if MUI_CFG_STDLIB_ALLOC
    CHECK(mui_rt_set_heap(NULL, NULL, NULL));
    start();
    mui_rt_pool_usage(&base, NULL);
    d = load_text(mui_screen(), screen, sizeof screen - 1, &err);
    CHECK(d != NULL);
    mui_rt_pool_usage(&used, NULL);
    CHECK(used > base);
    mui_rt_unload(d);
    mui_refresh();
    mui_rt_pool_usage(&used, NULL);
    CHECK(used == base);
    mui_deinit();
#else
    CHECK(!mui_rt_set_heap(NULL, NULL, NULL));
#endif
    mui_set_allocator(count_alloc, count_free, NULL);
}

/* A tag of your own: the compiler writes the arguments that its list names, and
 * the tag reads them in the same order */
static char g_gauge[64];
static mui_obj_t *create_gauge(mui_obj_t *parent, mui_rt_args_t *a)
{
    int16_t value = mui_rt_i16(a);
    const char *caption = mui_rt_str(a);
    unsigned on = mui_rt_u8(a), level = mui_rt_u8(a);
    uint32_t color = mui_rt_u32(a);
    snprintf(g_gauge, sizeof g_gauge, "%d %s %u %u %06x", value, caption, on, level, (unsigned)color);
    return mui_label_create(parent, "");
}
static void text_gauge(mui_obj_t *o, const char *text, uint8_t fixed)
{
    (void)fixed;
    mui_label_set_text(o, text);
}
static const mui_rt_tag_t tag_gauge = { 130, create_gauge, text_gauge, NULL, NULL };

static void test_own_tag(void)
{
    static const mui_bundle_tag_t own[] = {
        { "gauge", 130, "value:i caption:s on:b level:u tint:c", true },
        { "broken", 131, "value:q", false },
    };
    static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &tag_gauge };
    static const char doc[] = "<mui><gauge id=\"g\" value=\"-7\" caption=\"fuel\" on=\"\" tint=\"#102030\"> half  full </gauge></mui>";
    uint8_t *screen = NULL;
    uint32_t size = 0;
    char why[96];
    mui_rt_error_t err;
    CHECK(!mui_bundle_compile_screen(doc, sizeof doc - 1, &screen, &size, why) && strstr(why, "unknown element <gauge>"));
    mui_bundle_set_tags(own, 2);
    CHECK(!mui_bundle_compile_screen("<mui><broken/></mui>", 20, &screen, &size, why) && strstr(why, "argument list"));
    start();
    mui_rt_register(tags, 2);
    mui_rt_doc_t *d = load_text(mui_screen(), doc, sizeof doc - 1, &err);
    CHECK(d != NULL);
    CHECK(!strcmp(g_gauge, "-7 fuel 1 0 102030"));
#if MUI_RT_IDS
    CHECK(d && !strcmp(mui_label_text(mui_rt_find(d, "g")), "half full"));
#endif
    mui_rt_unload(d);
    mui_bundle_set_tags(NULL, 0);
    mui_deinit();
}

#if MUI_RT_STYLE_ATTRS && MUI_CFG_OBJ_STYLE && MUI_CFG_BORDER
static void test_classes(void)
{
    mui_rt_error_t err;
    static const char sheet[] =
        "<mui>"
        "<style>\n"
        "  button { radius: 3; border: 1 }\n"
        "  .round, .pill { radius: 9 }\n"
        "  .thick { border: 4; bad line }\n"
        "  garbage without braces\n"
        "</style>"
        "<button id=\"a\">A</button>"
        "<button id=\"b\" class=\"round thick\">B</button>"
        "<button id=\"c\" class=\"pill\" radius=\"12\">C</button>"
        "<label id=\"d\" class=\"round\">D</label>"
        "</mui>";
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), sheet, sizeof sheet - 1, &err);
    CHECK(doc && err.status == MUI_RT_OK);
    if (doc) {
        const mui_style_t *a = mui_obj_style(mui_rt_find(doc, "a"));
        const mui_style_t *b = mui_obj_style(mui_rt_find(doc, "b"));
        const mui_style_t *c = mui_obj_style(mui_rt_find(doc, "c"));
        const mui_style_t *d = mui_obj_style(mui_rt_find(doc, "d"));
        CHECK(a->radius == 3);                      /* a tag rule */
        CHECK(b->radius == 9 && b->border == 4);    /* classes beat tags, and more than one applies */
        CHECK(c->radius == 12);                     /* inline beats a class */
        CHECK(d->radius == 9);                      /* a class works on any element */
        mui_refresh();
        mui_rt_unload(doc);
    }
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);
}
#endif

/* A number that doesn't fit the widget's type is clamped to the range of the schema table, and it doesn't wrap */
#if MUI_CFG_OBJ_STYLE && MUI_USE_PANEL && MUI_USE_SLIDER && MUI_USE_PROGRESS && MUI_USE_FLEX
static void test_ranges(void)
{
    mui_rt_error_t err;
    static const char doc_text[] =
        "<mui>"
        "<panel id=\"in\" radius=\"255\" border=\"1\" shadow=\"2\" x=\"3\" y=\"4\"/>"
        "<panel id=\"over\" radius=\"256\" border=\"300\" shadow=\"1000\" x=\"40000\" w=\"70000\"/>"
        "<panel id=\"under\" radius=\"-1\" border=\"-300\" shadow=\"-5\" x=\"-40000\"/>"
        "<slider id=\"s\" min=\"-40000\" max=\"40000\" value=\"50000\"/>"
        "<progress id=\"p\" value=\"300\"/><progress id=\"q\" value=\"-5\"/>"
        "<row id=\"r\" gap=\"256\" padding=\"-3\"/>"
        "</mui>";
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), doc_text, sizeof doc_text - 1, &err);
    CHECK(doc && err.status == MUI_RT_OK);
    if (doc) {
        const mui_style_t *in = mui_obj_style(mui_rt_find(doc, "in"));
        const mui_style_t *over = mui_obj_style(mui_rt_find(doc, "over"));
        const mui_style_t *under = mui_obj_style(mui_rt_find(doc, "under"));
        CHECK(in->radius == 255);                                   /* the largest value is kept */
        CHECK(over->radius == 255 && over->border == 255 && over->shadow == 255);   /* 256 and more stop at 255 */
        CHECK(under->radius == 0 && under->border == 0 && under->shadow == 0);      /* a negative value is 0 */
        CHECK(mui_rt_find(doc, "over")->rect.x == 32767);
        CHECK(mui_rt_find(doc, "under")->rect.x == -32768);
        CHECK(mui_slider_value(mui_rt_find(doc, "s")) == 32767);
        CHECK(mui_progress_value(mui_rt_find(doc, "p")) == 100 && mui_progress_value(mui_rt_find(doc, "q")) == 0);
        mui_rt_unload(doc);
    }
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);
}
#endif

/* A style belongs to the element that has it and to every descendant that has none, as in mui_obj_style() */
#if MUI_CFG_OBJ_STYLE && MUI_USE_PANEL && MUI_USE_BUTTON && MUI_USE_LABEL
static void test_style_inherits(void)
{
    mui_rt_error_t err;
    static const char doc_text[] =
        "<mui>"
        "<panel id=\"p\" bg=\"#ff0000\" color=\"#00ff00\" radius=\"5\" font=\"big\">"
        "<button id=\"b\">B</button><label id=\"l\" color=\"#0000ff\">L</label><panel><label id=\"deep\">D</label></panel>"
        "</panel></mui>";
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), doc_text, sizeof doc_text - 1, &err);
    CHECK(doc && err.status == MUI_RT_OK);
    if (doc) {
        const mui_style_t *parent = mui_obj_style(mui_rt_find(doc, "p"));
        const mui_style_t *b = mui_obj_style(mui_rt_find(doc, "b"));
        const mui_style_t *l = mui_obj_style(mui_rt_find(doc, "l"));
        const mui_style_t *deep = mui_obj_style(mui_rt_find(doc, "deep"));
        CHECK(b == parent && deep == parent);                      /* no style of its own: the nearest ancestor's */
        CHECK(l != parent && l->text == MUI_RGB(0, 0, 255));       /* a style of its own starts as a copy of the inherited one */
        CHECK(l->radius == 5 && l->accent == parent->accent);
        CHECK(parent->text == MUI_RGB(0, 255, 0) && parent->radius == 5);
        CHECK(b->accent != MUI_RGB(255, 0, 0) && b->surface != MUI_RGB(255, 0, 0));  /* a panel's bg doesn't color the buttons in it */
        mui_rt_unload(doc);
    }
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);
}
#endif

/* `bg="none"` makes a panel draw no box; it still has its children, and a color brings the box back */
#if MUI_CFG_PANEL_NONE && MUI_USE_PANEL && MUI_USE_BUTTON
static void test_panel_none(void)
{
    mui_rt_error_t err;
    static const char doc_text[] =
        "<mui><style>.g { bg: none; }</style>"
        "<panel id=\"a\" bg=\"none\" x=\"10\" y=\"20\" w=\"60\" h=\"40\"><button id=\"b\" x=\"5\" y=\"6\">B</button></panel>"
        "<panel id=\"c\" bg=\"#ff0000\"/><panel id=\"d\"/><panel id=\"e\" class=\"g\"/><label id=\"l\" bg=\"none\">L</label>"
        "</mui>";
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), doc_text, sizeof doc_text - 1, &err);
    CHECK(doc && err.status == MUI_RT_OK);
    if (doc) {
        CHECK(!mui_panel_box(mui_rt_find(doc, "a")));               /* no fill, border, or shadow */
        CHECK(mui_panel_box(mui_rt_find(doc, "c")) && mui_panel_box(mui_rt_find(doc, "d"))); /* a color or nothing: drawn */
        CHECK(!mui_panel_box(mui_rt_find(doc, "e")));               /* a class works the same */
        CHECK(mui_rt_find(doc, "b")->parent == mui_rt_find(doc, "a"));                     /* the children stay in it */
        CHECK(mui_rt_find(doc, "a")->rect.x == 10 && mui_rt_find(doc, "a")->rect.h == 40);
        CHECK(mui_rt_find(doc, "l") != NULL);                       /* on another tag the value is not a color and is ignored */
        mui_rt_unload(doc);
    }
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);
}
#endif

#if MUI_USE_FLEX && MUI_USE_GRID
static void test_layout(void)
{
    mui_rt_error_t err;
    static const char page[] =
        "<mui>"
        "<row id=\"r\" w=\"100\" h=\"30\" gap=\"4\" padding=\"2\" align=\"center\">"
        "  <slider id=\"a\" w=\"20\" h=\"10\"/>"
        "  <slider id=\"b\" w=\"20\" h=\"10\" grow=\"1\"/>"
        "  <slider id=\"c\" w=\"20\" h=\"10\"/>"
        "</row>"
        "<column id=\"col\" y=\"40\" w=\"30\" h=\"50\" justify=\"between\">"
        "  <slider id=\"d\" w=\"30\" h=\"10\"/>"
        "  <slider id=\"e\" w=\"30\" h=\"10\"/>"
        "</column>"
        "<grid id=\"g\" x=\"50\" y=\"40\" w=\"100\" h=\"60\" rows=\"20,1fr\" cols=\"40,1fr\">"
        "  <slider id=\"s1\" row=\"0\" col=\"0\" w=\"5\" h=\"5\"/>"
        "  <slider id=\"s2\" row=\"1\" col=\"1\" w=\"5\" h=\"5\" cell=\"fill\"/>"
        "</grid>"
        "</mui>";
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), page, sizeof page - 1, &err);
    CHECK(doc && err.status == MUI_RT_OK);
    mui_refresh();
    if (doc) {
        /* the middle child takes the 28 pixels that are left, and a centers across */
        CHECK(mui_rt_find(doc, "a")->rect.x == 2);
        CHECK(mui_rt_find(doc, "b")->rect.x == 26 && mui_rt_find(doc, "b")->rect.w == 48);
        CHECK(mui_rt_find(doc, "c")->rect.x == 78);
        CHECK(mui_rt_find(doc, "a")->rect.y == 10);
        /* space-between pushes the two children of a column to its ends */
        CHECK(mui_rt_find(doc, "d")->rect.y == 0);
        CHECK(mui_rt_find(doc, "e")->rect.y == 40);
        /* a grid places a cell, and fills it */
        CHECK(mui_rt_find(doc, "s1")->rect.x == 0 && mui_rt_find(doc, "s1")->rect.y == 0);
        CHECK(mui_rt_find(doc, "s2")->rect.x == 40 && mui_rt_find(doc, "s2")->rect.y == 20);
        CHECK(mui_rt_find(doc, "s2")->rect.w == 60 && mui_rt_find(doc, "s2")->rect.h == 40);
        mui_rt_unload(doc);
    }
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);
}
#endif

#if MUI_USE_TABVIEW && MUI_USE_KEYBOARD && MUI_USE_DIALOG
static void test_widget_tags(void)
{
    mui_rt_error_t err;
    static const char page[] =
        "<mui>"
        "<tabview id=\"tv\" w=\"150\" h=\"80\" selected=\"1\" onchange=\"on_chg\">"
        "  <tab title=\"One\"><label id=\"l1\">a</label></tab>"
        "  <tab title=\"Two\"><label id=\"l2\">b</label></tab>"
        "</tabview>"
        "<keyboard id=\"kb\" y=\"80\"/>"
        "<dialog id=\"closed\" title=\"T\" message=\"M\" buttons=\"No,Yes\" onchoice=\"on_pick\"/>"
        "<dialog id=\"d\" open=\"true\" title=\"Save?\" message=\"Sure\" buttons=\"Cancel,Save\" onchoice=\"on_pick\"/>"
        "</mui>";
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), page, sizeof page - 1, &err);
    CHECK(doc && err.status == MUI_RT_OK);
    mui_refresh();
    if (doc) {
        mui_obj_t *tv = mui_rt_find(doc, "tv");
        CHECK(mui_is_tabview(tv) && mui_tabview_selected(tv) == 1);     /* the selected attribute */
        CHECK(mui_rt_find(doc, "l2")->parent->parent == tv);            /* a tab is the page */
        CHECK(mui_is_keyboard(mui_rt_find(doc, "kb")));
        CHECK(!mui_is_dialog(mui_rt_find(doc, "closed")));              /* closed until opened */
        CHECK(mui_is_dialog(mui_rt_find(doc, "d")));
        clicks = 0; picked = -99;
        mui_input_key(MUI_KEY_ENTER);                                   /* the first button has the focus */
        CHECK(clicks == 1 && picked == 0);                              /* onchoice sees the choice */
        mui_refresh();
        mui_rt_unload(doc);
    }
    {
        /* a dialog belongs to its page: unloading the page closes it */
        static const char open_doc[] = "<mui><dialog id=\"d\" open=\"true\" buttons=\"A\"/></mui>";
        mui_rt_doc_t *p = load_text(mui_screen(), open_doc, sizeof open_doc - 1, &err);
        mui_obj_t *dlg = p ? mui_rt_find(p, "d") : NULL;
        CHECK(dlg && mui_obj_valid(dlg));
        mui_rt_unload(p);
        CHECK(!mui_obj_valid(dlg));
        mui_refresh();
    }
    /* a designer asks for the preview, and a closed dialog is drawn open */
    mui_rt_set_preview(true);
    doc = load_text(mui_screen(), page, sizeof page - 1, &err);
    CHECK(doc && mui_is_dialog(mui_rt_find(doc, "closed")));
    mui_rt_set_preview(false);
    mui_refresh();
    if (doc) mui_rt_unload(doc);
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);
}
#endif

/* Every attribute that the compiler reads is in the table */
static void test_schema_attributes(void)
{
    static const char *const sources[] = { "rt/tools/mui_screen_write.c" };
    int scanned = 0;
    for (size_t f = 0; f < sizeof sources / sizeof sources[0]; f++) {
        char path[512];
        long size;
        char *text;
        FILE *fp;
        snprintf(path, sizeof path, "%s/%s", MUI_ROOT, sources[f]);
        fp = fopen(path, "rb");
        CHECK(fp != NULL);
        if (!fp) continue;
        fseek(fp, 0, SEEK_END);
        size = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        text = (char *)malloc((size_t)size + 1);
        if (text && fread(text, 1, (size_t)size, fp) == (size_t)size) {
            text[size] = 0;
            /* `attr(a, n, "name")` and `style_value(w, tag, a, n, "name")` */
            static const char *const calls[] = { "attr(", "style_value(" };
            for (int c = 0; c < 2; c++)
            for (const char *p = text; (p = strstr(p, calls[c])) != NULL; p++) {
                const char *close = strchr(p, ')');
                const char *q1 = strchr(p, '"'), *q2;
                char name[24];
                bool found = false;
                if (!close || !q1 || q1 > close || (p > text && (p[-1] == '_' || (p[-1] >= 'a' && p[-1] <= 'z')))) continue;
                q2 = strchr(q1 + 1, '"');
                if (!q2 || q2 - q1 > (long)sizeof name) continue;
                memcpy(name, q1 + 1, (size_t)(q2 - q1 - 1));
                name[q2 - q1 - 1] = 0;
                for (size_t i = 0; i < mui_rt_schema_count(); i++) {
                    const mui_rt_schema_row_t *r = mui_rt_schema_at(i);
                    if (r->kind != MUI_RT_SCHEMA_MEMBER && !strcmp(r->name, name)) found = true;
                }
                scanned++;
                if (!found) printf("attribute read by %s and missing from the table: %s\n", sources[f], name);
                CHECK(found);
            }
        }
        free(text);
        fclose(fp);
    }
    CHECK(scanned > 60);                                    /* the scan really found them */
}

#if MUI_USE_TEXTAREA
/* a text area needs a font to load its text */
static void test_textarea(void)
{
    static const char text[] = "<mui><textarea id=\"t\" capacity=\"4\" text=\"hello\"/></mui>";
    mui_rt_error_t err;
    start();
    mui_rt_doc_t *doc = load_text(mui_screen(), text, sizeof text - 1, &err);
    CHECK(doc);
    if (!doc) return;
    CHECK(!strcmp(mui_textarea_text(mui_rt_find(doc, "t")), "hel"));
    mui_rt_unload(doc);
}
#endif

#if MUI_USE_SCROLLBAR && MUI_USE_SCROLLVIEW && MUI_USE_TOOLTIP && MUI_USE_CHART
/* `for` joins elements, and a chart reads its series from text */
static void test_attached(void)
{
    static const char text[] = "<mui><scrollview id=\"v\" w=\"60\" h=\"40\"><label y=\"100\" text=\"low\"/></scrollview>"
        "<scrollbar id=\"b\" for=\"v\" x=\"60\" w=\"6\" h=\"40\"/><tooltip for=\"v\" text=\"tip\"/>"
        "<chart id=\"c\" values=\"1,2,3|40,-5\" colors=\"red|#00f\" min=\"-10\" type=\"bar\"/></mui>";
    static const char *const wrong[] = { "<mui><tooltip for=\"none\" text=\"t\"/></mui>",
        "<mui><label id=\"l\" text=\"x\"/><scrollbar for=\"l\"/></mui>" };
    mui_rt_error_t err;
    start();
    for (int round = 0; round < 2; round++) {          /* a second load finds no tooltip left over */
        mui_rt_doc_t *doc = load_text(mui_screen(), text, sizeof text - 1, &err);
        CHECK(doc);
        if (!doc) return;
        mui_obj_t *view = mui_rt_find(doc, "v"), *bar = mui_rt_find(doc, "b"), *chart = mui_rt_find(doc, "c");
        mui_refresh();
        int16_t y = 0;
        mui_scrollview_set_offset(view, 0, 20);             /* the bar follows the view */
        mui_scrollview_offset(view, NULL, &y);
        CHECK(y == 20 && mui_scrollbar_value(bar) == 20);
        CHECK(mui_chart_value(chart, 0, 2) == 3 && mui_chart_value(chart, 1, 0) == 40 &&
              mui_chart_value(chart, 1, 1) == -5 && mui_chart_value(chart, 1, 2) == 0);
        mui_tick(1000);
        mui_rt_unload(doc);
        CHECK(!mui_screen()->child);
    }
    for (int i = 0; i < 2; i++) CHECK(!load_text(mui_screen(), wrong[i], strlen(wrong[i]), &err));
    CHECK(!mui_screen()->child);
}
#endif

/* Every member in the table works on its widget, so a tool can trust the table */
static void test_schema(void)
{
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    CHECK(mui_rt_schema_count() > 40 && !mui_rt_schema_at(mui_rt_schema_count()));
    for (size_t i = 0; i < mui_rt_schema_count(); i++) {
        const mui_rt_schema_row_t *r = mui_rt_schema_at(i);
        char text[160];
        mui_rt_error_t err;
        mui_obj_t *o;
        int32_t num = 0;
        const char *str = NULL;
        const char *tag = strcmp(r->tag, "*") ? r->tag : "panel";
        CHECK(!strcmp(r->tag, "*") || mui_rt_schema_has_tag(r->tag));
        if (r->kind != MUI_RT_SCHEMA_MEMBER) continue;
        if (!strcmp(tag, "tabview")) snprintf(text, sizeof text, "<mui><tabview id=\"t\"><tab title=\"a\"/></tabview></mui>");
        else if (!strcmp(tag, "dialog")) snprintf(text, sizeof text, "<mui><dialog id=\"t\" open=\"true\"/></mui>");
        else snprintf(text, sizeof text, "<mui><%s id=\"t\"%s/></mui>", tag, !strcmp(tag, "textfield") ? " capacity=\"8\"" : "");
        mui_rt_doc_t *doc = load_text(mui_screen(), text, strlen(text), &err);
        if (!doc) { CHECK(0); continue; }
        o = mui_rt_find(doc, "t");
        CHECK(o);
        if (!MUI_CFG_OPACITY && !strcmp(r->name, "opacity")) { mui_rt_unload(doc); continue; }
        if (o && r->access != MUI_RT_SCHEMA_WRITE_ONLY)
            CHECK(mui_rt_prop_get(o, r->name, &num, &str) != MUI_RT_PROP_NONE);
        if (o && r->access != MUI_RT_SCHEMA_READ_ONLY && r->type != MUI_RT_SCHEMA_TEXT)
            CHECK(mui_rt_prop_set_num(o, r->name, 1));
        mui_rt_unload(doc);
        mui_refresh();
    }
    mui_deinit();
    CHECK(live == 0);
}

int main(void)
{
    test_parser();
    test_runtime();
    test_click_on_panel();
    test_runtime_errors();
#if MUI_USE_LABEL
    test_own_tag();
#endif
#if MUI_USE_LABEL && MUI_USE_BUTTON && MUI_USE_LISTBOX && MUI_USE_TEXTFIELD
    test_pool();
    test_heap();
#endif
#if MUI_USE_FLEX && MUI_USE_GRID
    test_layout();
#endif
#if MUI_RT_STYLE_ATTRS && MUI_CFG_OBJ_STYLE && MUI_CFG_BORDER
    test_classes();
#endif
#if MUI_CFG_OBJ_STYLE && MUI_USE_PANEL && MUI_USE_SLIDER && MUI_USE_PROGRESS && MUI_USE_FLEX
    test_ranges();
#endif
#if MUI_CFG_OBJ_STYLE && MUI_USE_PANEL && MUI_USE_BUTTON && MUI_USE_LABEL
    test_style_inherits();
#if MUI_CFG_PANEL_NONE && MUI_USE_PANEL && MUI_USE_BUTTON
    test_panel_none();
#endif
#endif
#if MUI_USE_TABVIEW && MUI_USE_KEYBOARD && MUI_USE_DIALOG
    test_widget_tags();
#endif
    test_schema();
#if MUI_USE_SCROLLBAR && MUI_USE_SCROLLVIEW && MUI_USE_TOOLTIP && MUI_USE_CHART
    test_attached();
#endif
#if MUI_USE_TEXTAREA
    test_textarea();
#endif
    test_schema_attributes();
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    puts("all runtime tests passed");
    return 0;
}
