/* Tests for the XML parser and the runtime. Built for every pixel format. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mgui/mg_rt.h>
#include <mgui/mg_rt_schema.h>

extern const uint8_t test_font[];
static const mg_font_t font_mem = MG_FONT_MEM(test_font);
static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* --------------------------------------------------------------- the parser */

static char log_buf[1024];
static void add(const char *s) { strncat(log_buf, s, sizeof log_buf - strlen(log_buf) - 1); }

static bool on_start(void *u, const char *tag, const mg_xml_attr_t *a, uint8_t n)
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
static const mg_xml_handler_t log_handler = { on_start, on_end, on_text };

/* Parses in chunks of `step` bytes. A step of 0 means everything at once. */
static bool parse(const char *xml, size_t step, mg_xml_t *x)
{
    size_t len = strlen(xml);
    log_buf[0] = 0;
    mg_xml_init(x, &log_handler, NULL);
    if (!step) step = len ? len : 1;
    for (size_t i = 0; i < len; i += step)
        if (!mg_xml_feed(x, xml + i, len - i < step ? len - i : step)) return false;
    return mg_xml_finish(x);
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
    static mg_xml_t x;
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
    CHECK(!parse("<a><b></a>", 0, &x) && x.error == MG_XML_E_MISMATCH);
    CHECK(!parse("<a>", 0, &x) && x.error == MG_XML_E_INCOMPLETE);
    CHECK(!parse("<a b=c/>", 0, &x) && x.error == MG_XML_E_SYNTAX);
    CHECK(!parse("<a>&bogus;</a>", 0, &x) && x.error == MG_XML_E_SYNTAX);
    CHECK(!parse("<a>\n\n</b>", 0, &x) && x.line == 3);
    CHECK(!parse("<>", 0, &x));
    CHECK(!parse("</a>", 0, &x) && x.error == MG_XML_E_MISMATCH);
    CHECK(!parse("<a><a><a><a><a><a><a><a><a><a><a><a><a><a><a><a><a>", 0, &x) && x.error == MG_XML_E_TOO_DEEP);

    char big[600] = "<a x=\"";
    memset(big + 6, 'v', 500);
    strcpy(big + 506, "\"/>");
    CHECK(!parse(big, 0, &x) && x.error == MG_XML_E_TOO_BIG);

    char many[400] = "<a";
    for (int i = 0; i < 20; i++) strcat(many, " a=\"\"");
    strcat(many, "/>");
    CHECK(!parse(many, 0, &x) && x.error == MG_XML_E_TOO_MANY_ATTRS);

    /* input after an error is ignored */
    CHECK(!mg_xml_feed(&x, "<ok/>", 5));
    CHECK(mg_xml_error_text(MG_XML_E_SYNTAX)[0] != 0);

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
static uint8_t panel[MG_STRIDE(W) * H];
static int live;

static void *count_alloc(size_t n, void *c) { (void)c; live++; return malloc(n); }
static void count_free(void *p, void *c) { (void)c; if (p) live--; free(p); }

static void flush(void *c, const mg_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)len;
    for (int y = 0; y < a->h; y++)
        memcpy(panel + (size_t)(a->y + y) * MG_STRIDE(W), p + (size_t)y * MG_STRIDE(a->w),
               MG_STRIDE(a->w) <= MG_STRIDE(W) ? MG_STRIDE(a->w) : 0);
    mg_display_flush_done();
}

static int clicks, changes;
static char last_name[32];
static void on_ok(mg_obj_t *o, mg_event_t ev, void *u) { (void)o; (void)u; if (ev == MG_EV_CLICKED) clicks++; }
static void on_chg(mg_obj_t *o, mg_event_t ev, void *u) { (void)o; (void)u; if (ev == MG_EV_CHANGED) changes++; }
static int picked = -99;
static void on_pick(mg_obj_t *o, mg_event_t ev, void *u)
{
    (void)u;
    if (ev == MG_EV_CLICKED) { clicks++; picked = mg_dialog_choice(o); }
}
static const mg_rt_handler_entry_t handlers[] = { { "on_ok", on_ok }, { "on_chg", on_chg }, { "on_pick", on_pick } };

static const mg_rt_tag_t *const all_tags[] = {
    &mg_rt_tag_mgui, &mg_rt_tag_panel, &mg_rt_tag_label, &mg_rt_tag_button, &mg_rt_tag_checkbox,
    &mg_rt_tag_toggle, &mg_rt_tag_slider, &mg_rt_tag_progress, &mg_rt_tag_separator,
    &mg_rt_tag_textfield, &mg_rt_tag_row, &mg_rt_tag_column, &mg_rt_tag_grid,
    &mg_rt_tag_tabview, &mg_rt_tag_tab, &mg_rt_tag_keyboard, &mg_rt_tag_dialog,
};

static void start(void)
{
    mg_display_t d = { 0 };
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    CHECK(mg_init(&d));
    mg_rt_register(all_tags, sizeof all_tags / sizeof all_tags[0]);
    mg_rt_set_handlers(handlers, 3);
    mg_style()->font = &font_mem;
}

static const char app[] =
    "<mgui>\n"
    "  <panel id=\"card\" x=\"10\" y=\"10\" w=\"50%\" h=\"80\" bg=\"#223344\" radius=\"6\" border=\"1\" border-color=\"red\">\n"
    "    <label id=\"title\" x=\"4\" y=\"4\" color=\"white\">  Hello,\n   <![CDATA[<world>]]>  </label>\n"
    "    <button id=\"ok\" x=\"4\" y=\"30\" onclick=\"on_ok\">OK</button>\n"
    "    <checkbox id=\"cb\" x=\"4\" y=\"56\" text=\"Remember\" checked onchange=\"on_chg\"/>\n"
    "  </panel>\n"
    "  <slider id=\"vol\" x=\"10\" y=\"96\" w=\"100\" h=\"16\" min=\"0\" max=\"10\" value=\"4\"/>\n"
    "  <label id=\"gone\" hidden>x</label>\n"
    "</mgui>\n";

static void check_app(const mg_rt_doc_t *doc)
{
    CHECK(doc);
    if (!doc) return;
    mg_obj_t *title = mg_rt_find(doc, "title"), *ok = mg_rt_find(doc, "ok"), *card = mg_rt_find(doc, "card");
    CHECK(title && mg_is_label(title) && !strcmp(mg_label_text(title), "Hello, <world>"));
    CHECK(ok && mg_is_button(ok));
    CHECK(card && mg_is_panel(card));
    CHECK(mg_obj_screen_rect(card).w == W / 2 && mg_obj_screen_rect(card).x == 10);
    CHECK(mg_checkbox_checked(mg_rt_find(doc, "cb")));
    CHECK(mg_slider_value(mg_rt_find(doc, "vol")) == 4);
    CHECK(mg_obj_screen_rect(title).w > 0 && mg_obj_screen_rect(title).h > 0);   /* sized to its text */
    CHECK(mg_obj_screen_rect(ok).w > 16);
    CHECK(!mg_rt_find(doc, "nope") && !mg_rt_find(doc, NULL));
    CHECK(mg_rt_root(doc) != NULL);
}

static void test_runtime(void)
{
    mg_rt_error_t err;
    mg_set_allocator(count_alloc, count_free, NULL);
    start();
    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), app, sizeof app - 1, &err);
    CHECK(err.status == MG_RT_OK);
    check_app(doc);
    mg_refresh();

    /* a click reaches the named handler, and a change reaches another */
    mg_rect_t r = mg_obj_screen_rect(mg_rt_find(doc, "ok"));
    mg_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mg_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
    CHECK(clicks == 1);
    r = mg_obj_screen_rect(mg_rt_find(doc, "cb"));
    mg_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mg_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
    CHECK(changes == 1 && !mg_checkbox_checked(mg_rt_find(doc, "cb")));
    mg_refresh();

    /* feeding the document one byte at a time builds the same tree */
    mg_rt_load_t *L = mg_rt_begin(mg_screen());
    CHECK(L);
    for (size_t i = 0; i < sizeof app - 1; i++) CHECK(mg_rt_feed(L, app + i, 1));
    mg_rt_doc_t *doc2 = mg_rt_end(L, &err);
    check_app(doc2);

    /* and so does loading from an asset in memory */
    mg_asset_t a = MG_ASSET_MEM((const uint8_t *)app);
    mg_rt_doc_t *doc3 = mg_rt_load_asset(mg_screen(), &a, (uint32_t)sizeof app - 1, &err);
    check_app(doc3);

    mg_rt_unload(doc3);
    mg_rt_unload(doc2);
    mg_rt_unload(doc);
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);                   /* nothing leaked */
}

static void test_runtime_errors(void)
{
    mg_rt_error_t err;
    start();
    int before = live;
    CHECK(!mg_rt_load(mg_screen(), "<mgui><bogus/></mgui>", 21, &err) && err.status == MG_RT_E_TAG && !strcmp(err.tag, "bogus"));
    CHECK(!mg_rt_load(mg_screen(), "<mgui><label>x</mgui>", 21, &err) && err.status == MG_RT_E_XML && err.xml == MG_XML_E_MISMATCH);
    CHECK(!mg_rt_load(mg_screen(), "<mgui><slider min=\"5\" max=\"1\"/></mgui>", 38, &err) && err.status == MG_RT_E_ATTR);
    CHECK(mg_rt_error_text(&err)[0] != 0);
    CHECK(live == before);              /* a failed load frees everything */
    CHECK(!mg_rt_load(NULL, "<mgui/>", 7, &err));

    /* a half-fed document can be dropped */
    mg_rt_load_t *L = mg_rt_begin(mg_screen());
    mg_rt_feed(L, "<mgui><label>half", 17);
    mg_rt_abort(L);
    mg_refresh();
    CHECK(live == before);

    /* nothing registered: every tag is unknown */
    mg_rt_register(NULL, 0);
    CHECK(!mg_rt_load(mg_screen(), "<mgui/>", 7, &err) && err.status == MG_RT_E_TAG);
    mg_deinit();
}

#if MG_RT_CLASSES && MG_CFG_OBJ_STYLE
static void test_classes(void)
{
    mg_rt_error_t err;
    static const char sheet[] =
        "<mgui>"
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
        "</mgui>";
    mg_set_allocator(count_alloc, count_free, NULL);
    start();
    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), sheet, sizeof sheet - 1, &err);
    CHECK(doc && err.status == MG_RT_OK);
    if (doc) {
        const mg_style_t *a = mg_obj_style(mg_rt_find(doc, "a"));
        const mg_style_t *b = mg_obj_style(mg_rt_find(doc, "b"));
        const mg_style_t *c = mg_obj_style(mg_rt_find(doc, "c"));
        const mg_style_t *d = mg_obj_style(mg_rt_find(doc, "d"));
        CHECK(a->radius == 3);                      /* a tag rule */
        CHECK(b->radius == 9 && b->border == 4);    /* classes beat tags, and more than one applies */
        CHECK(c->radius == 12);                     /* inline beats a class */
        CHECK(d->radius == 9);                      /* a class works on any element */
        mg_refresh();
        mg_rt_unload(doc);
    }
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);
}
#endif

/* A number that doesn't fit the widget's type is clamped to the range of the schema table, and it doesn't wrap */
#if MG_CFG_OBJ_STYLE && MG_USE_PANEL && MG_USE_SLIDER && MG_USE_PROGRESS && MG_USE_FLEX
static void test_ranges(void)
{
    mg_rt_error_t err;
    static const char doc_text[] =
        "<mgui>"
        "<panel id=\"in\" radius=\"255\" border=\"1\" shadow=\"2\" x=\"3\" y=\"4\"/>"
        "<panel id=\"over\" radius=\"256\" border=\"300\" shadow=\"1000\" x=\"40000\" w=\"70000\"/>"
        "<panel id=\"under\" radius=\"-1\" border=\"-300\" shadow=\"-5\" x=\"-40000\"/>"
        "<slider id=\"s\" min=\"-40000\" max=\"40000\" value=\"50000\"/>"
        "<progress id=\"p\" value=\"300\"/><progress id=\"q\" value=\"-5\"/>"
        "<row id=\"r\" gap=\"256\" padding=\"-3\"/>"
        "</mgui>";
    mg_set_allocator(count_alloc, count_free, NULL);
    start();
    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), doc_text, sizeof doc_text - 1, &err);
    CHECK(doc && err.status == MG_RT_OK);
    if (doc) {
        const mg_style_t *in = mg_obj_style(mg_rt_find(doc, "in"));
        const mg_style_t *over = mg_obj_style(mg_rt_find(doc, "over"));
        const mg_style_t *under = mg_obj_style(mg_rt_find(doc, "under"));
        CHECK(in->radius == 255);                                   /* the largest value is kept */
        CHECK(over->radius == 255 && over->border == 255 && over->shadow == 255);   /* 256 and more stop at 255 */
        CHECK(under->radius == 0 && under->border == 0 && under->shadow == 0);      /* a negative value is 0 */
        CHECK(mg_rt_find(doc, "over")->rect.x == 32767);
        CHECK(mg_rt_find(doc, "under")->rect.x == -32768);
        CHECK(mg_slider_value(mg_rt_find(doc, "s")) == 32767);
        CHECK(mg_progress_value(mg_rt_find(doc, "p")) == 100 && mg_progress_value(mg_rt_find(doc, "q")) == 0);
        mg_rt_unload(doc);
    }
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);
}
#endif

/* A style belongs to the element that has it and to every descendant that has none, as in mg_obj_style() */
#if MG_CFG_OBJ_STYLE && MG_USE_PANEL && MG_USE_BUTTON && MG_USE_LABEL
static void test_style_inherits(void)
{
    mg_rt_error_t err;
    static const char doc_text[] =
        "<mgui>"
        "<panel id=\"p\" bg=\"#ff0000\" color=\"#00ff00\" radius=\"5\" font=\"big\">"
        "<button id=\"b\">B</button><label id=\"l\" color=\"#0000ff\">L</label><panel><label id=\"deep\">D</label></panel>"
        "</panel></mgui>";
    mg_set_allocator(count_alloc, count_free, NULL);
    start();
    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), doc_text, sizeof doc_text - 1, &err);
    CHECK(doc && err.status == MG_RT_OK);
    if (doc) {
        const mg_style_t *parent = mg_obj_style(mg_rt_find(doc, "p"));
        const mg_style_t *b = mg_obj_style(mg_rt_find(doc, "b"));
        const mg_style_t *l = mg_obj_style(mg_rt_find(doc, "l"));
        const mg_style_t *deep = mg_obj_style(mg_rt_find(doc, "deep"));
        CHECK(b == parent && deep == parent);                      /* no style of its own: the nearest ancestor's */
        CHECK(l != parent && l->text == MG_RGB(0, 0, 255));        /* a style of its own starts as a copy of the inherited one */
        CHECK(l->radius == 5 && l->accent == parent->accent);
        CHECK(parent->text == MG_RGB(0, 255, 0) && parent->radius == 5);
        CHECK(b->accent != MG_RGB(255, 0, 0) && b->surface != MG_RGB(255, 0, 0));    /* a panel's bg doesn't color the buttons in it */
        mg_rt_unload(doc);
    }
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);
}
#endif

/* `bg="none"` makes a panel draw no box; it still has its children, and a color brings the box back */
#if MG_CFG_PANEL_NONE && MG_USE_PANEL && MG_USE_BUTTON
static void test_panel_none(void)
{
    mg_rt_error_t err;
    static const char doc_text[] =
        "<mgui><style>.g { bg: none; }</style>"
        "<panel id=\"a\" bg=\"none\" x=\"10\" y=\"20\" w=\"60\" h=\"40\"><button id=\"b\" x=\"5\" y=\"6\">B</button></panel>"
        "<panel id=\"c\" bg=\"#ff0000\"/><panel id=\"d\"/><panel id=\"e\" class=\"g\"/><label id=\"l\" bg=\"none\">L</label>"
        "</mgui>";
    mg_set_allocator(count_alloc, count_free, NULL);
    start();
    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), doc_text, sizeof doc_text - 1, &err);
    CHECK(doc && err.status == MG_RT_OK);
    if (doc) {
        CHECK(!mg_panel_box(mg_rt_find(doc, "a")));                 /* no fill, border, or shadow */
        CHECK(mg_panel_box(mg_rt_find(doc, "c")) && mg_panel_box(mg_rt_find(doc, "d")));   /* a color or nothing: drawn */
        CHECK(!mg_panel_box(mg_rt_find(doc, "e")));                 /* a class works the same */
        CHECK(mg_rt_find(doc, "b")->parent == mg_rt_find(doc, "a"));                       /* the children stay in it */
        CHECK(mg_rt_find(doc, "a")->rect.x == 10 && mg_rt_find(doc, "a")->rect.h == 40);
        CHECK(mg_rt_find(doc, "l") != NULL);                        /* on another tag the value is not a color and is ignored */
        mg_rt_unload(doc);
    }
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);
}
#endif

#if MG_USE_FLEX && MG_USE_GRID
static void test_layout(void)
{
    mg_rt_error_t err;
    static const char page[] =
        "<mgui>"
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
        "</mgui>";
    mg_set_allocator(count_alloc, count_free, NULL);
    start();
    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), page, sizeof page - 1, &err);
    CHECK(doc && err.status == MG_RT_OK);
    mg_refresh();
    if (doc) {
        /* the middle child takes the 28 pixels that are left, and a centers across */
        CHECK(mg_rt_find(doc, "a")->rect.x == 2);
        CHECK(mg_rt_find(doc, "b")->rect.x == 26 && mg_rt_find(doc, "b")->rect.w == 48);
        CHECK(mg_rt_find(doc, "c")->rect.x == 78);
        CHECK(mg_rt_find(doc, "a")->rect.y == 10);
        /* space-between pushes the two children of a column to its ends */
        CHECK(mg_rt_find(doc, "d")->rect.y == 0);
        CHECK(mg_rt_find(doc, "e")->rect.y == 40);
        /* a grid places a cell, and fills it */
        CHECK(mg_rt_find(doc, "s1")->rect.x == 0 && mg_rt_find(doc, "s1")->rect.y == 0);
        CHECK(mg_rt_find(doc, "s2")->rect.x == 40 && mg_rt_find(doc, "s2")->rect.y == 20);
        CHECK(mg_rt_find(doc, "s2")->rect.w == 60 && mg_rt_find(doc, "s2")->rect.h == 40);
        mg_rt_unload(doc);
    }
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);
}
#endif

#if MG_USE_TABVIEW && MG_USE_KEYBOARD && MG_USE_DIALOG
static void test_widget_tags(void)
{
    mg_rt_error_t err;
    static const char page[] =
        "<mgui>"
        "<tabview id=\"tv\" w=\"150\" h=\"80\" selected=\"1\" onchange=\"on_chg\">"
        "  <tab title=\"One\"><label id=\"l1\">a</label></tab>"
        "  <tab title=\"Two\"><label id=\"l2\">b</label></tab>"
        "</tabview>"
        "<keyboard id=\"kb\" y=\"80\"/>"
        "<dialog id=\"closed\" title=\"T\" message=\"M\" buttons=\"No,Yes\" onchoice=\"on_pick\"/>"
        "<dialog id=\"d\" open=\"true\" title=\"Save?\" message=\"Sure\" buttons=\"Cancel,Save\" onchoice=\"on_pick\"/>"
        "</mgui>";
    mg_set_allocator(count_alloc, count_free, NULL);
    start();
    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), page, sizeof page - 1, &err);
    CHECK(doc && err.status == MG_RT_OK);
    mg_refresh();
    if (doc) {
        mg_obj_t *tv = mg_rt_find(doc, "tv");
        CHECK(mg_is_tabview(tv) && mg_tabview_selected(tv) == 1);       /* the selected attribute */
        CHECK(mg_rt_find(doc, "l2")->parent->parent == tv);             /* a tab is the page */
        CHECK(mg_is_keyboard(mg_rt_find(doc, "kb")));
        CHECK(!mg_is_dialog(mg_rt_find(doc, "closed")));                /* closed until opened */
        CHECK(mg_is_dialog(mg_rt_find(doc, "d")));
        clicks = 0; picked = -99;
        mg_input_key(MG_KEY_ENTER);                                     /* the first button has the focus */
        CHECK(clicks == 1 && picked == 0);                              /* onchoice sees the choice */
        mg_refresh();
        mg_rt_unload(doc);
    }
    {
        /* a dialog belongs to its page: unloading the page closes it */
        static const char open_doc[] = "<mgui><dialog id=\"d\" open=\"true\" buttons=\"A\"/></mgui>";
        mg_rt_doc_t *p = mg_rt_load(mg_screen(), open_doc, sizeof open_doc - 1, &err);
        mg_obj_t *dlg = p ? mg_rt_find(p, "d") : NULL;
        CHECK(dlg && mg_obj_valid(dlg));
        mg_rt_unload(p);
        CHECK(!mg_obj_valid(dlg));
        mg_refresh();
    }
    /* a designer asks for the preview, and a closed dialog is drawn open */
    mg_rt_set_preview(true);
    doc = mg_rt_load(mg_screen(), page, sizeof page - 1, &err);
    CHECK(doc && mg_is_dialog(mg_rt_find(doc, "closed")));
    mg_rt_set_preview(false);
    mg_refresh();
    if (doc) mg_rt_unload(doc);
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);
}
#endif

/* Every attribute that the runtime's source reads is in the table */
static void test_schema_attributes(void)
{
    static const char *const sources[] = { "rt/src/mg_rt.c", "rt/src/mg_rt_tags.c", "rt/src/mg_rt_nav.c" };
    int scanned = 0;
    for (size_t f = 0; f < sizeof sources / sizeof sources[0]; f++) {
        char path[512];
        long size;
        char *text;
        FILE *fp;
        snprintf(path, sizeof path, "%s/%s", MGUI_ROOT, sources[f]);
        fp = fopen(path, "rb");
        CHECK(fp != NULL);
        if (!fp) continue;
        fseek(fp, 0, SEEK_END);
        size = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        text = (char *)malloc((size_t)size + 1);
        if (text && fread(text, 1, (size_t)size, fp) == (size_t)size) {
            text[size] = 0;
            for (const char *p = text; (p = strstr(p, "mg_rt_attr")) != NULL; p++) {
                const char *open = strchr(p, '(');
                const char *comma = open ? strchr(open, ',') : NULL;
                const char *q1, *q2;
                char name[24];
                bool found = false;
                if (!comma) continue;
                for (q1 = comma + 1; *q1 == ' '; q1++) {}
                if (*q1 != '"') continue;                           /* the name isn't a literal */
                q2 = strchr(q1 + 1, '"');
                if (!q2 || q2 - q1 > (long)sizeof name) continue;
                memcpy(name, q1 + 1, (size_t)(q2 - q1 - 1));
                name[q2 - q1 - 1] = 0;
                for (size_t i = 0; i < mg_rt_schema_count(); i++) {
                    const mg_rt_schema_row_t *r = mg_rt_schema_at(i);
                    if (r->kind != MG_RT_SCHEMA_MEMBER && !strcmp(r->name, name)) found = true;
                }
                scanned++;
                if (!found) printf("attribute read by %s and missing from the table: %s\n", sources[f], name);
                CHECK(found);
            }
        }
        free(text);
        fclose(fp);
    }
    CHECK(scanned > 40);                                    /* the scan really found them */
}

/* Every member in the table works on its widget, so a tool can trust the table */
static void test_schema(void)
{
    mg_set_allocator(count_alloc, count_free, NULL);
    start();
    CHECK(mg_rt_schema_count() > 40 && !mg_rt_schema_at(mg_rt_schema_count()));
    for (size_t i = 0; i < mg_rt_schema_count(); i++) {
        const mg_rt_schema_row_t *r = mg_rt_schema_at(i);
        char xml[160];
        mg_rt_error_t err;
        mg_obj_t *o;
        int32_t num = 0;
        const char *str = NULL;
        const char *tag = strcmp(r->tag, "*") ? r->tag : "panel";
        CHECK(!strcmp(r->tag, "*") || mg_rt_schema_has_tag(r->tag));
        if (r->kind != MG_RT_SCHEMA_MEMBER) continue;
        if (!strcmp(tag, "tabview")) snprintf(xml, sizeof xml, "<mgui><tabview id=\"t\"><tab title=\"a\"/></tabview></mgui>");
        else if (!strcmp(tag, "dialog")) snprintf(xml, sizeof xml, "<mgui><dialog id=\"t\" open=\"true\"/></mgui>");
        else snprintf(xml, sizeof xml, "<mgui><%s id=\"t\"%s/></mgui>", tag, !strcmp(tag, "textfield") ? " capacity=\"8\"" : "");
        mg_rt_doc_t *doc = mg_rt_load(mg_screen(), xml, strlen(xml), &err);
        if (!doc) { CHECK(0); continue; }
        o = mg_rt_find(doc, "t");
        CHECK(o);
        if (!MG_CFG_OPACITY && !strcmp(r->name, "opacity")) { mg_rt_unload(doc); continue; }
        if (o && r->access != MG_RT_SCHEMA_WRITE_ONLY)
            CHECK(mg_rt_prop_get(o, r->name, &num, &str) != MG_RT_PROP_NONE);
        if (o && r->access != MG_RT_SCHEMA_READ_ONLY && r->type != MG_RT_SCHEMA_TEXT)
            CHECK(mg_rt_prop_set_num(o, r->name, 1));
        mg_rt_unload(doc);
        mg_refresh();
    }
    mg_deinit();
    CHECK(live == 0);
}

int main(void)
{
    test_parser();
    test_runtime();
    test_runtime_errors();
#if MG_USE_FLEX && MG_USE_GRID
    test_layout();
#endif
#if MG_RT_CLASSES && MG_CFG_OBJ_STYLE
    test_classes();
#endif
#if MG_CFG_OBJ_STYLE && MG_USE_PANEL && MG_USE_SLIDER && MG_USE_PROGRESS && MG_USE_FLEX
    test_ranges();
#endif
#if MG_CFG_OBJ_STYLE && MG_USE_PANEL && MG_USE_BUTTON && MG_USE_LABEL
    test_style_inherits();
#if MG_CFG_PANEL_NONE && MG_USE_PANEL && MG_USE_BUTTON
    test_panel_none();
#endif
#endif
#if MG_USE_TABVIEW && MG_USE_KEYBOARD && MG_USE_DIALOG
    test_widget_tags();
#endif
    test_schema();
    test_schema_attributes();
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    puts("all runtime tests passed");
    return 0;
}
