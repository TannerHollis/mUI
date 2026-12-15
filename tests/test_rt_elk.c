/* Tests for the Elk binding: JavaScript scripts, handlers, and errors. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mgui/mg_rt_elk.h>

extern const uint8_t test_font[];
static const mg_font_t font_mem = MG_FONT_MEM(test_font);

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define W 160
#define H 120
static int live;
static void *count_alloc(size_t n, void *c) { (void)c; live++; return malloc(n); }
static void count_free(void *p, void *c) { (void)c; if (p) live--; free(p); }
static void flush(void *c, const mg_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    mg_display_flush_done();
}

static const mg_rt_tag_t *const tags[] = {
    &mg_rt_tag_mgui, &mg_rt_tag_panel, &mg_rt_tag_label, &mg_rt_tag_button, &mg_rt_tag_checkbox,
    &mg_rt_tag_toggle, &mg_rt_tag_slider, &mg_rt_tag_progress, &mg_rt_tag_textfield,
};

static const char app[] =
    "<mgui>\n"
    "  <label id=\"title\" x=\"5\" y=\"5\">Hello</label>\n"
    "  <button id=\"ok\" x=\"5\" y=\"25\" onclick=\"on_ok\">OK</button>\n"
    "  <checkbox id=\"cb\" x=\"5\" y=\"50\" text=\"x\" onchange=\"on_change\"/>\n"
    "  <slider id=\"vol\" x=\"5\" y=\"70\" w=\"80\" h=\"14\" min=\"0\" max=\"10\" value=\"2\"/>\n"
    "  <script type=\"javascript\"><![CDATA[\n"
    "let count = 0; let changes = 0;\n"
    "set('title', 'text', 'Loaded');\n"
    "set('cb', 'checked', true);\n"
    "set('vol', 'value', 7);\n"
    "set('vol', 'x', 12);\n"
    "let on_ok = function(id, ev) {\n"
    "  count = count + 1;\n"
    "  set('title', 'text', 'Clicked ' + id + str(count));\n"
    "};\n"
    "let on_change = function(id, ev) {\n"
    "  if (ev === CHANGE) { changes = changes + 1; } else { changes = changes + 100; }\n"
    "};\n"
    "]]></script>\n"
    "</mgui>\n";

static int32_t twice(const char *arg) { return 2 * atoi(arg); }
static const mg_rt_native_t native_twice = { "double", twice };
static const mg_rt_native_t *const natives[] = { &native_twice };
static char log_text[256];
static void on_log(const char *text)
{
    if (strlen(log_text) + strlen(text) + 2 < sizeof log_text) { strcat(log_text, text); strcat(log_text, ";"); }
}

static const char *page_source(const char *name, size_t *len, void *user)
{
    static const char home[] =
        "<mgui><button id=\"go\" onclick=\"to_about\">Go</button>"
        "<script type=\"javascript\">let to_about = function(id, ev) { navigate('about'); };</script></mgui>";
    static const char about[] =
        "<mgui><button id=\"back\">Back</button>"
        "<script type=\"javascript\">let visits = 1;</script></mgui>";
    static const char broken[] = "<mgui><nonsense/></mgui>";
    (void)user;
    if (!strcmp(name, "home")) { *len = sizeof home - 1; return home; }
    if (!strcmp(name, "about")) { *len = sizeof about - 1; return about; }
    if (!strcmp(name, "broken")) { *len = sizeof broken - 1; return broken; }
    return NULL;
}

static void tap(mg_obj_t *o)
{
    mg_rect_t r = mg_obj_screen_rect(o);
    mg_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mg_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
}

int main(void)
{
    static char memory[8 * 1024];
    mg_display_t d = { 0 };
    mg_rt_error_t err;

    mg_set_allocator(count_alloc, count_free, NULL);
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    CHECK(mg_init(&d));
    mg_style()->font = &font_mem;
    mg_rt_register(tags, sizeof tags / sizeof tags[0]);
    CHECK(mg_rt_elk_init(memory, sizeof memory));

    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), app, sizeof app - 1, &err);
    CHECK(doc && err.status == MG_RT_OK);
    if (err.status) printf("script error: %s\n", mg_rt_elk_last_error());
    if (!doc) { printf("load: %s (%s)\n", mg_rt_error_text(&err), mg_rt_elk_last_error()); return 1; }
    mg_obj_t *title = mg_rt_find(doc, "title");
    CHECK(!strcmp(mg_label_text(title), "Loaded"));
    CHECK(mg_checkbox_checked(mg_rt_find(doc, "cb")));
    CHECK(mg_slider_value(mg_rt_find(doc, "vol")) == 7);
    CHECK(mg_rt_find(doc, "vol")->rect.x == 12);
    mg_refresh();

    /* a click calls the function that onclick names, with the element's id */
    tap(mg_rt_find(doc, "ok"));
    CHECK(!strcmp(mg_label_text(title), "Clicked ok1"));
    tap(mg_rt_find(doc, "ok"));
    CHECK(!strcmp(mg_label_text(title), "Clicked ok2"));
    tap(mg_rt_find(doc, "cb"));
    CHECK(!mg_checkbox_checked(mg_rt_find(doc, "cb")));
    CHECK(mg_rt_elk_exec("if (changes !== 1) { nope(); }"));

    /* reading properties */
    CHECK(mg_rt_elk_exec("if (get('title', 'x') !== 5) { nope(); }"));
    CHECK(mg_rt_elk_exec("if (get('cb', 'checked')) { nope(); }"));
    CHECK(mg_rt_elk_exec("if (get('title', 'text') !== 'Clicked ok2') { nope(); }"));

    /* timers, animation, natives, and the log */
    mg_rt_set_natives(natives, 1);
    mg_rt_set_log(on_log);
    CHECK(mg_rt_elk_exec(
        "let ticks = 0; let once = 0; let tid = 0;"
        "let on_tick = function() { ticks = ticks + 1; if (ticks === 3) { cancel(tid); } };"
        "let on_once = function() { once = once + 1; set('title', 'text', 'Fired'); };"
        "tid = every(100, 'on_tick'); after(250, 'on_once');"
        "log('started'); log(7);"));
    mg_rt_tick(99);  CHECK(mg_rt_elk_exec("if (ticks !== 0) { nope(); }"));
    mg_rt_tick(1);   CHECK(mg_rt_elk_exec("if (ticks !== 1) { nope(); }"));
    mg_rt_tick(150); CHECK(mg_rt_elk_exec("if (once !== 1) { nope(); }"));    /* both fired once more */
    CHECK(!strcmp(mg_label_text(title), "Fired"));
    mg_rt_tick(1000);                                                          /* cancelled after the third tick */
    CHECK(mg_rt_elk_exec("if (ticks !== 3 || once !== 1) { nope(); }"));
    CHECK(!mg_rt_elk_exec("after(10, 'a_name_that_is_far_too_long_for_a_timer');"));
    CHECK(mg_rt_elk_exec("if (call('double', 21) !== 42) { nope(); }"));
    CHECK(mg_rt_elk_exec("if (call('double', '5') !== 10) { nope(); }"));
    CHECK(!mg_rt_elk_exec("call('missing', 1);"));
    CHECK(strstr(log_text, "started") && strstr(log_text, "7"));
    CHECK(mg_rt_elk_exec("animate('vol', 'x', 50, 100, 'linear');"));
    mg_tick(100);
    CHECK(mg_rt_find(doc, "vol")->rect.x == 50);
    CHECK(!mg_rt_elk_exec("animate('vol', 'bogus', 50, 100);"));
    CHECK(mg_rt_elk_exec("after(1000, 'on_once');"));                         /* left pending, and cleaned up on unload */

    /* adding and removing elements */
    CHECK(mg_rt_elk_exec("append('', \"<button id='dyn' x='5' y='95' onclick='on_ok' class='k'>New</button>\");"));
    CHECK(mg_rt_find(doc, "dyn") != NULL);
    tap(mg_rt_find(doc, "dyn"));                                  /* handlers work in a fragment */
    CHECK(!strcmp(mg_label_text(title), "Clicked dyn3"));
    CHECK(mg_rt_elk_exec("append('', \"<label id='a'>A</label><label id='b'>B</label>\");"));   /* more than one root */
    CHECK(mg_rt_find(doc, "a") && mg_rt_find(doc, "b"));
    CHECK(!mg_rt_elk_exec("append('', \"<label id='gone'>x</label><nonsense/>\");"));          /* a failure adds nothing */
    CHECK(strstr(mg_rt_elk_last_error(), "append failed"));
    CHECK(mg_rt_find(doc, "gone") == NULL);
    CHECK(!mg_rt_elk_exec("append('', '<script>1</script>');"));                              /* not in a fragment */
    CHECK(!mg_rt_elk_exec("append('nothing', '<label/>');"));
    CHECK(mg_rt_elk_exec("remove('dyn');"));
    CHECK(mg_rt_find(doc, "dyn") == NULL);
    CHECK(!mg_rt_elk_exec("remove('dyn');"));
    mg_refresh();

    /* errors are reported, not fatal */
    CHECK(!mg_rt_elk_exec("nope();"));
    CHECK(!mg_rt_elk_exec("let = ;"));
    CHECK(!mg_rt_elk_exec("set('title', 'checked', true);"));         /* unsupported */
    CHECK(strstr(mg_rt_elk_last_error(), "isn't supported"));
    CHECK(!mg_rt_elk_exec("get('missing', 'x');"));
    CHECK(strstr(mg_rt_elk_last_error(), "no element"));
    CHECK(!mg_rt_elk_exec("set('title');"));

    /* a missing handler, or one that fails, doesn't stop the program */
    const char *bad =
        "<mgui><button id=\"b\" onclick=\"missing\">B</button><button id=\"c\" onclick=\"raiser\">C</button>"
        "<script type=\"js\">let raiser = function(id, ev) { set('nothing', 'x', 1); };</script></mgui>";
    mg_rt_doc_t *doc2 = mg_rt_load(mg_screen(), bad, strlen(bad), &err);
    CHECK(doc2 && err.status == MG_RT_OK);
    tap(mg_rt_find(doc2, "b"));
    tap(mg_rt_find(doc2, "c"));
    CHECK(strstr(mg_rt_elk_last_error(), "no element"));
    mg_rt_unload(doc2);

    /* a failing script is reported, and the document still loads */
    const char *fail = "<mgui><label id=\"l\">x</label><script type=\"js\">this is not js</script></mgui>";
    mg_rt_doc_t *doc3 = mg_rt_load(mg_screen(), fail, strlen(fail), &err);
    CHECK(doc3 && err.status == MG_RT_E_SCRIPT);
    mg_rt_unload(doc3);

    /* a script of another type is left for another engine */
    const char *other = "<mgui><script type=\"micropython\">garbage(</script></mgui>";
    mg_rt_doc_t *doc4 = mg_rt_load(mg_screen(), other, strlen(other), &err);
    CHECK(doc4 && err.status == MG_RT_OK);
    mg_rt_unload(doc4);

    /* pages: a handler asks, and the change happens after it returns */
    mg_rt_set_pages(page_source, NULL);
    CHECK(mg_rt_navigate("home"));
    mg_rt_tick(0);
    CHECK(mg_rt_page() != NULL);
    CHECK(mg_rt_find(mg_rt_page(), "go") != NULL);
    mg_rt_doc_t *home = mg_rt_page();
    tap(mg_rt_find(home, "go"));                                   /* its handler calls navigate("about") */
    CHECK(mg_rt_page() == home);                                    /* nothing changed inside the handler */
    mg_rt_tick(0);
    CHECK(mg_rt_page() != home);
    CHECK(mg_rt_find(mg_rt_page(), "back") != NULL && mg_rt_find(mg_rt_page(), "go") == NULL);
    CHECK(mg_rt_elk_exec("if (visits !== 1) { nope(); }"));        /* the page's script ran when it loaded */
    CHECK(mg_rt_back());
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "go") != NULL);                 /* back to home */
    CHECK(mg_rt_elk_exec("let visits = 5;"));                      /* the other page's variable is gone */
    CHECK(!mg_rt_elk_exec("let to_about = 1;"));                   /* and this page's own functions are loaded */
    tap(mg_rt_find(mg_rt_page(), "go"));                           /* home runs its script again, from a clean slate */
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "back") != NULL);
    CHECK(mg_rt_back());
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "go") != NULL);
    CHECK(!mg_rt_back());                                          /* nothing left to go back to */
    CHECK(mg_rt_elk_exec("navigate('missing');"));
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "go") != NULL);                 /* the page stays */
    CHECK(mg_rt_elk_exec("navigate('broken');"));
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "go") != NULL);                 /* so it does for a page that fails */
    tap(mg_rt_find(mg_rt_page(), "go"));                           /* and the old page still works, with its scripts reloaded */
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "back") != NULL);
    CHECK(mg_rt_back());
    mg_rt_tick(0);
    CHECK(!mg_rt_elk_exec("navigate('a_page_name_that_is_much_too_long');"));
    CHECK(mg_rt_elk_exec("every(50, 'tick_nothing'); navigate('about');"));
    mg_rt_tick(0);                                                  /* the timer stops with the old page */
    mg_rt_tick(500);
    mg_rt_unload(mg_rt_page());
    CHECK(mg_rt_page() == NULL);                                    /* unloading it yourself is safe */

    /* an element that is gone can't be reached */
    mg_rt_unload(doc);
    CHECK(!mg_rt_elk_exec("set('title', 'text', 'x');"));

    mg_rt_elk_deinit();
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);

    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    puts("all Elk tests passed");
    return 0;
}
