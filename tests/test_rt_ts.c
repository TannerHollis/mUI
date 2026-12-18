/* Tests for the script engine: the language changes, scripts, handlers, timers, and pages. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt_ts.h>
#include "load_text.h"
#include <mui/mui_rt_lang.h>

extern const uint8_t test_font[];
static const mui_font_t font_mem = MUI_FONT_MEM(test_font);

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define W 160
#define H 120
static int live;
static void *count_alloc(size_t n, void *c) { (void)c; live++; return malloc(n); }
static void count_free(void *p, void *c) { (void)c; if (p) live--; free(p); }
static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    mui_display_flush_done();
}

static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_checkbox,
    &mui_rt_tag_toggle, &mui_rt_tag_slider, &mui_rt_tag_progress, &mui_rt_tag_textfield, &mui_rt_tag_dialog,
};

/* TinyScript can't return a value to C, so a script reports one through a native */
static int32_t last;
static char seen[32];
static int32_t twice(const char *arg) { return 2 * atoi(arg); }
static int32_t sink(const char *arg) { last = atoi(arg); return 0; }
static const mui_rt_native_t native_twice = { "twice", twice };
static const mui_rt_native_t native_sink = { "sink", sink };
static int32_t shout(const char *arg) { snprintf(seen, sizeof seen, "%s", arg); return (int32_t)strlen(arg); }
static const mui_rt_native_t native_shout = { "shout", shout };
static const mui_rt_native_t *const natives[] = { &native_twice, &native_sink, &native_shout };
static const char *store_key[4];
static int32_t store_val[4];
static int store_used;
static bool store_get(const char *key, int32_t *v)
{
    for (int i = 0; i < store_used; i++) if (!strcmp(store_key[i], key)) { *v = store_val[i]; return true; }
    return false;
}
static bool store_set(const char *key, int32_t v)
{
    static char names[4][16];
    for (int i = 0; i < store_used; i++) if (!strcmp(store_key[i], key)) { store_val[i] = v; return true; }
    if (store_used == 4) return false;
    snprintf(names[store_used], sizeof names[0], "%s", key);
    store_key[store_used] = names[store_used];
    store_val[store_used++] = v;
    return true;
}
static const mui_rt_ts_store_t store = { store_get, store_set };
static char log_text[256];
static void on_log(const char *text)
{
    if (strlen(log_text) + strlen(text) + 2 < sizeof log_text) { strcat(log_text, text); strcat(log_text, ";"); }
}

/* Runs a statement, and returns what `sink` received, or -9999 if it failed */
static int value_of(const char *expr)
{
    char src[96];
    snprintf(src, sizeof src, "call(\"sink\", %s)", expr);
    last = -9999;
    if (!mui_rt_ts_exec(src)) return -9999;
    return last;
}

static const char app[] =
    "<mui>\n"
    "  <label id=\"title\" x=\"5\" y=\"5\">Hello</label>\n"
    "  <button id=\"ok\" x=\"5\" y=\"25\" onclick=\"on_ok\">OK</button>\n"
    "  <checkbox id=\"cb\" x=\"5\" y=\"50\" text=\"x\" onchange=\"on_change\"/>\n"
    "  <slider id=\"vol\" x=\"5\" y=\"70\" w=\"80\" h=\"14\" min=\"0\" max=\"10\" value=\"2\"/>\n"
    "  <panel id=\"box\" x=\"90\" y=\"5\" w=\"60\" h=\"100\"/>\n"
    "  <label id=\"echo\" x=\"5\" y=\"86\">e</label>\n"
    "  <button id=\"b2\" x=\"5\" y=\"100\">B2</button>\n"
    "  <checkbox id=\"cb2\" x=\"40\" y=\"50\" text=\"y\"/>\n"
    "  <script type=\"tinyscript\"><![CDATA[\n"
    "var count = 0\n"
    "var changes = 0\n"
    "var ticks = 0\n"
    "var once = 0\n"
    "set(title, \"text\", \"Loaded\")\n"
    "set(cb, \"checked\", 1)\n"
    "set(vol, \"value\", 7)\n"
    "set(vol, \"x\", 12)\n"
    "func on_ok(w, e) {\n"
    "  count = count + 1\n"
    "  begin()\n"
    "  print \"Clicked \", count\n"
    "  set(title, \"text\", text())\n"
    "  w.y = w.y + 1\n"
    "}\n"
    "func on_change(w, e) {\n"
    "  if e = CHANGE { changes = changes + 1 } else { changes = changes + 100 }\n"
    "}\n"
    "func tick() { ticks = ticks + 1 }\n"
    "func later() { once = once + 1 }\n"
    "]]></script>\n"
    "</mui>\n";

/* The templates, compiled as a build does. The copies are reached through variables. */
static void load_templates(void)
{
    static const char *const names[] = { "Card", "One", "Seven" };
    static const char *const text[] = {
        "<mui><panel w=\"40\" h=\"20\"><label id=\"title\">-</label><button id=\"del\" onclick=\"drop\">x</button></panel></mui>",
        "<mui><label x=\"1\">t</label></mui>",
        "<mui><label x=\"7\">t</label></mui>",
    };
    static mui_rt_template_t list[3];
    for (int i = 0; i < 3; i++) {
        uint8_t *screen;
        uint32_t size = 0;
        char why[96];
        CHECK(mui_bundle_compile_screen(text[i], strlen(text[i]), &screen, &size, why));
        list[i].name = names[i];
        list[i].data = screen;              /* kept until the program ends */
        list[i].size = size;
    }
    mui_rt_set_templates(list, 3);
}

static const char *page_text(const char *name, size_t *len, void *user)
{
    static const char home[] =
        "<mui><button id=\"go\" goto=\"about\">Go</button>"
        "<script type=\"tinyscript\">var home_var = 1</script></mui>";
    static const char about[] =
        "<mui><button id=\"back\" back>Back</button>"
        "<script type=\"tinyscript\">var about_var = 2</script></mui>";
    static const char broken[] = "<mui><nonsense/></mui>";
    (void)user;
    if (!strcmp(name, "home")) { *len = sizeof home - 1; return home; }
    if (!strcmp(name, "about")) { *len = sizeof about - 1; return about; }
    if (!strcmp(name, "broken")) { *len = sizeof broken - 1; return broken; }
    return NULL;
}

/* The pages as a device gets them: compiled screens */
static const void *page_source(const char *name, size_t *len, void *user)
{
    static uint8_t *screen;             /* valid until the next page */
    uint32_t size = 0;
    char why[96];
    size_t n = 0;
    const char *text = page_text(name, &n, user);
    if (!text) return NULL;
    free(screen);
    screen = NULL;
    if (!mui_bundle_compile_screen(text, n, &screen, &size, why)) return NULL;
    *len = size;
    return screen;
}

static void tap(mui_obj_t *o)
{
    mui_rect_t r = mui_obj_screen_rect(o);
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
}

/* ---------------------------------------------------- the language table */
#if MUI_RT_LANG
static char *slurp(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", MUI_ROOT, name);
    FILE *f = fopen(path, "rb");
    char *buf;
    long n;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (char *)malloc((size_t)n + 1);
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); buf = NULL; }
    if (buf) buf[n] = 0;
    fclose(f);
    return buf;
}

/* Collects the names in `text` that sit between `before` and `after`, for
 * example `strcmp(m, "` and `")`. A name ends at the closing quote. */
static int names_in(const char *text, const char *end, const char *before, char out[][16], int max)
{
    int n = 0;
    size_t bl = strlen(before);
    for (const char *p = text; (p = strstr(p, before)) && (!end || p < end); p += bl) {
        const char *q = strchr(p + bl, '"');
        if (q && q - (p + bl) < 16 && n < max) {
            memcpy(out[n], p + bl, (size_t)(q - (p + bl)));
            out[n][q - (p + bl)] = 0;
            n++;
        }
    }
    return n;
}

static bool in_list(char names[][16], int n, const char *name)
{
    for (int i = 0; i < n; i++) if (!strcmp(names[i], name)) return true;
    return false;
}

static void test_language_table(void)
{
    char names[64][16];
    char *engine = slurp("rt/ts/mui_rt_ts.c"), *core = slurp("rt/ts/tinyscript.c");
    CHECK(engine && core);
    if (!engine || !core) { free(engine); free(core); return; }

    /* functions: the engine's table is `{ "name", CFUNC` */
    int n = 0;
    {
        const char *p = engine;
        while ((p = strstr(p, "\", CFUNC"))) {           /* and `CFUNC_OPT(` */
            const char *q = p;
            while (q > engine && q[-1] != '"') q--;
            if (n < 64 && p - q < 16) { memcpy(names[n], q, (size_t)(p - q)); names[n][p - q] = 0; n++; }
            p += 3;
        }
    }
    CHECK(n > 10);
    for (int i = 0; i < n; i++) {                                         /* the engine's, in the table */
        bool found = false;
        for (size_t j = 0; j < mui_rt_lang_function_count(); j++)
            if (!strcmp(mui_rt_lang_function(j)->name, names[i])) found = true;
        if (!found) printf("function missing from the language table: %s\n", names[i]);
        CHECK(found);
    }
    for (size_t j = 0; j < mui_rt_lang_function_count(); j++) {           /* the table's, in the engine */
        if (!in_list(names, n, mui_rt_lang_function(j)->name))
            printf("function in the table, not in the engine: %s\n", mui_rt_lang_function(j)->name);
        CHECK(in_list(names, n, mui_rt_lang_function(j)->name));
    }

    /* methods: `strcmp(m, "name")` */
    n = names_in(engine, NULL, "strcmp(m, \"", names, 64);
    for (int i = 0; i < n; i++) {
        bool found = false;
        for (size_t j = 0; j < mui_rt_lang_method_count(); j++)
            if (!strcmp(mui_rt_lang_method(j)->name, names[i])) found = true;
        if (!found) printf("method missing from the language table: %s\n", names[i]);
        CHECK(found);
    }
    for (size_t j = 0; j < mui_rt_lang_method_count(); j++) {
        if (!in_list(names, n, mui_rt_lang_method(j)->name))
            printf("method in the table, not in the engine: %s\n", mui_rt_lang_method(j)->name);
        CHECK(in_list(names, n, mui_rt_lang_method(j)->name));
    }

    /* keywords: the entries between "// keywords" and "// operators" */
    {
        const char *from = strstr(core, "// keywords"), *to = from ? strstr(from, "// operators") : NULL;
        CHECK(from && to);
        n = from && to ? names_in(from, to, "{ \"", names, 64) : 0;
        CHECK(n >= 9);
        for (int i = 0; i < n; i++) {
            bool found = false;
            for (size_t j = 0; j < mui_rt_lang_keyword_count(); j++)
                if (!strcmp(mui_rt_lang_keyword(j)->name, names[i])) found = true;
            if (!found) printf("keyword missing from the language table: %s\n", names[i]);
            CHECK(found);
        }
        for (size_t j = 0; j < mui_rt_lang_keyword_count(); j++) {
            if (!in_list(names, n, mui_rt_lang_keyword(j)->name))
                printf("keyword in the table, not in the engine: %s\n", mui_rt_lang_keyword(j)->name);
            CHECK(in_list(names, n, mui_rt_lang_keyword(j)->name));
        }
    }

    /* the events' constants exist in the engine */
    for (size_t j = 0; j < mui_rt_lang_event_count(); j++) {
        const mui_rt_lang_event_t *e = mui_rt_lang_event(j);
        if (e->constant) CHECK(strstr(engine, e->constant) != NULL);
        CHECK(strstr(engine, e->name) != NULL || !strcmp(e->name, "choice"));
    }
    CHECK(!mui_rt_lang_keyword(mui_rt_lang_keyword_count()) && !mui_rt_lang_function(mui_rt_lang_function_count()));
    free(engine);
    free(core);
}
#endif

int main(void)
{
    static char memory[8 * 1024];
    mui_display_t d = { 0 };
    mui_rt_error_t err;

    mui_set_allocator(count_alloc, count_free, NULL);
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    CHECK(mui_init(&d));
    mui_style()->font = &font_mem;
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_set_natives(natives, 3);
    mui_rt_set_log(on_log);
    load_templates();
    CHECK(mui_rt_ts_init(memory, sizeof memory));

    /* a script runs after the load, and every id is a variable that holds a handle */
    mui_rt_doc_t *doc = load_text(mui_screen(), app, sizeof app - 1, &err);
    CHECK(doc && err.status == MUI_RT_OK);
    if (!doc) { printf("load: %s (%s)\n", mui_rt_error_text(&err), log_text); return 1; }
    mui_obj_t *title = mui_rt_find(doc, "title");
    CHECK(!strcmp(mui_label_text(title), "Loaded"));
    CHECK(mui_checkbox_checked(mui_rt_find(doc, "cb")));
    CHECK(mui_slider_value(mui_rt_find(doc, "vol")) == 7);
    CHECK(mui_rt_find(doc, "vol")->rect.x == 12);
    mui_refresh();

    /* a click calls the function that onclick names, with the element and the event */
    tap(mui_rt_find(doc, "ok"));
    CHECK(!strcmp(mui_label_text(title), "Clicked 1"));
    tap(mui_rt_find(doc, "ok"));
    CHECK(!strcmp(mui_label_text(title), "Clicked 2"));
    CHECK(mui_rt_find(doc, "ok")->rect.y == 27);                          /* the handler's w.y = w.y + 1 */
    tap(mui_rt_find(doc, "cb"));
    CHECK(!mui_checkbox_checked(mui_rt_find(doc, "cb")));
    CHECK(value_of("changes") == 1);
    CHECK(value_of("get(vol, \"value\")") == 7);
    CHECK(value_of("get(title, \"x\")") == 5);
    CHECK(value_of("get(find(\"cb\"), \"checked\")") == 0);
    CHECK(value_of("find(\"nothing\")") == 0);

    /* string values: a literal is a value, and equal literals are equal */
    CHECK(value_of("\"abc\" = \"abc\"") == 1);
    CHECK(value_of("\"abc\" = \"abd\"") == 0);
    CHECK(value_of("{abc} = \"abc\"") == 1);
    CHECK(value_of("call(\"shout\", \"hello\")") == 5 && !strcmp(seen, "hello"));
    CHECK(value_of("call(\"shout\", 123)") == 3 && !strcmp(seen, "123"));
    CHECK(value_of("call(\"twice\", 21)") == 42);
    CHECK(mui_rt_ts_exec("begin()\nprint \"a\", 1, \"b\"\nvar s = text()"));
    CHECK(value_of("call(\"shout\", s)") == 3 && !strcmp(seen, "a1b"));
    CHECK(value_of("call(\"shout\", 5555555)") == 7);                   /* a number is not a string */
    CHECK(value_of("set(title, \"text\", 7)") == 1);                    /* a number written to text is its digits */
    CHECK(!strcmp(mui_label_text(title), "7"));
    CHECK(mui_rt_ts_exec("title.text = 42 + 1"));
    CHECK(!strcmp(mui_label_text(title), "43"));
    CHECK(mui_rt_ts_exec("bind echo.text = 5 * 5"));
    CHECK(!strcmp(mui_label_text(mui_rt_find(doc, "echo")), "25"));

    /* a function that doesn't return gives back 0, not the last result */
    CHECK(mui_rt_ts_exec("func seven() { return 7 }\nfunc fallsoff() { var q = 1 }\nfunc early(x) { if x > 0 { return 5 } }"));
    CHECK(value_of("seven()") == 7);
    CHECK(value_of("fallsoff()") == 0);                                    /* after a call that returned 7 */
    CHECK(value_of("early(1)") == 5);
    CHECK(value_of("early(0)") == 0);                                     /* the branch that falls off the end */
    CHECK(value_of("seven() + fallsoff()") == 7);

    /* a script can't crash the device */
    CHECK(value_of("7 / 0") == 0 && value_of("7 % 0") == 0);
    CHECK(value_of("1 << 99") == 0 && value_of("5 - 8 / -1 - 8 % -1") == 13);

    /* a loop that never ends is stopped, not left to freeze the device */
    CHECK(mui_rt_ts_exec("var spin = 1\nwhile spin > 0 { spin = spin + 1 }") == false);
    CHECK(value_of("1 + 1") == 2);                                        /* the engine still works */

    /* arrays use brackets, as in C */
    CHECK(mui_rt_ts_exec("array a[4] = 10, 20, 30\nvar t = 0"));
    CHECK(value_of("a[0] + a[1] + a[2]") == 60);
    CHECK(value_of("a[3]") == 0);
    CHECK(value_of("a[-1]") == 4);
    CHECK(mui_rt_ts_exec("a[3] = 7\na[1] = a[1] + 1"));
    CHECK(value_of("a[3] * 100 + a[1]") == 721);
    CHECK(!mui_rt_ts_exec("var z = a[4]"));                               /* out of bounds */
    CHECK(strstr(mui_rt_ts_last_error(), "bounds"));
    CHECK(!mui_rt_ts_exec("array b[2]\nb(1) = 3"));                      /* the old form is gone */
    CHECK(!mui_rt_ts_exec("array n[-14]"));                              /* a negative length writes nothing */
    CHECK(!mui_rt_ts_exec("array h[2000000000]"));
    CHECK(mui_rt_ts_exec("func sum(v) { array v\nreturn v[0] + v[1] }"));
    CHECK(value_of("sum(a)") == 31);

    /* members: an element has properties, and a bare id names the element */
    mui_obj_t *vol = mui_rt_find(doc, "vol");
    CHECK(mui_rt_ts_exec("title.text = \"Member\""));
    CHECK(!strcmp(mui_label_text(title), "Member"));
    CHECK(value_of("title.x") == 5);
    CHECK(mui_rt_ts_exec("vol.value = 4\nvol.x = vol.x + 8"));
    CHECK(mui_slider_value(vol) == 4 && vol->rect.x == 20);
    CHECK(value_of("vol.value * 10 + vol.x") == 60);
    CHECK(mui_rt_ts_exec("var p = find(\"title\")\np.y = 33"));
    CHECK(title->rect.y == 33);
    CHECK(value_of("call(\"shout\", title.text)") == 6 && !strcmp(seen, "Member"));
    CHECK(value_of("title.w > 0") == 1);
    CHECK(!mui_rt_ts_exec("title.bogus = 1"));
    CHECK(strstr(mui_rt_ts_last_error(), "member"));
    CHECK(!mui_rt_ts_exec("var q = title.bogus"));
    CHECK(!mui_rt_ts_exec("var r = nothing.x"));                          /* no such name */
    CHECK(strstr(mui_rt_ts_last_error(), "unknown"));
    CHECK(!mui_rt_ts_exec("var k = 5\nk.x = 1"));                         /* a number is not an element */
    CHECK(!mui_rt_ts_exec("var f = title + 4\nf.x = 1"));                 /* a made-up pointer is refused */
    CHECK(title->rect.x == 5);
    CHECK(mui_rt_ts_exec("title.y = 5"));

    /* methods, and copies of templates */
    mui_obj_t *box = mui_rt_find(doc, "box");
    CHECK(mui_rt_ts_exec("var a = template(\"Card\", box)\nvar b = template(\"Card\", box)"));
    mui_obj_t *first = box->child, *second = first ? first->next : NULL;
    CHECK(first && second && !second->next);
    CHECK(mui_rt_ts_exec("a.title.text = \"A\"\nb.title.text = a.title.text\nb.title.x = 3"));   /* two levels */
    CHECK(!strcmp(mui_label_text(mui_rt_part(first, "title")), "A"));
    CHECK(!strcmp(mui_label_text(mui_rt_part(second, "title")), "A") && mui_rt_part(second, "title")->rect.x == 3);
    CHECK(value_of("a.del.copy.title.x") == 0);                          /* `copy` is the copy that an element is in */
    CHECK(!mui_rt_ts_exec("a.nothing.text = \"x\""));                     /* no such part */
    CHECK(!mui_rt_ts_exec("var q = title.copy"));                        /* not in a copy */
    CHECK(value_of("template(\"Absent\")") == 0);                       /* no such template */
    CHECK(value_of("template(\"Card\", 5)") == 0);                      /* not an element */
    CHECK(!mui_rt_ts_exec("var n = template()"));
    CHECK(!mui_rt_ts_exec("box.add(\"Card\")"));                         /* the old form is gone */

    /* without a parent, the copy goes into the screen, and a script moves it */
    CHECK(mui_rt_ts_exec("var free = template(\"Card\")\nfree.x = 20\nfree.y = 30"));
    mui_obj_t *screen = mui_rt_root(mui_rt_page() ? mui_rt_page() : doc)->child, *top = screen->child;
    while (top && top->next) top = top->next;
    CHECK(top && top->rect.x == 20 && top->rect.y == 30 && top->rect.w == 40);
    CHECK(value_of("free.x + free.y") == 50);
    CHECK(mui_rt_ts_exec("free.remove()"));

    /* a copy's button removes its own copy */
    CHECK(mui_rt_ts_exec("func drop(who, e) { who.copy.remove() }"));
    mui_obj_t *del = mui_rt_part(second, "del");
    CHECK(del && del->cb);
    if (del && del->cb) del->cb(del, MUI_EV_CLICKED, del->user);
    mui_rt_tick(0);
    CHECK(box->child == first && !first->next);

    CHECK(mui_rt_ts_exec("a.hide()"));
    CHECK(first->flags & MUI_F_HIDDEN);
    CHECK(mui_rt_ts_exec("a.show()"));
    CHECK(!(first->flags & MUI_F_HIDDEN));
    CHECK(mui_rt_ts_exec("a.disable()"));
    CHECK(first->flags & MUI_F_DISABLED);
    CHECK(mui_rt_ts_exec("a.enable()"));
    CHECK(!(first->flags & MUI_F_DISABLED));
    CHECK(mui_rt_ts_exec("vol.animate(\"x\", 70, 100)"));
    mui_tick(100);
    CHECK(vol->rect.x == 70);
    CHECK(mui_rt_ts_exec("a.remove()\ntemplate(\"Card\", box)"));
    CHECK(mui_rt_ts_exec("box.clear()"));
    mui_refresh();
    CHECK(box->child == NULL);
    CHECK(!mui_rt_ts_exec("title.nothing()"));                            /* no such method */
    CHECK(!mui_rt_ts_exec("var four = 4\nfour.hide()"));                  /* not an element */
    CHECK(mui_rt_ts_exec("vol.x = 12"));

    /* bind: a member follows an expression, and the engine runs it when something that it reads changes */
    CHECK(mui_rt_ts_exec("vol.value = 4\nbind box.w = vol.value * 10"));
    CHECK(box->rect.w == 40);                                             /* it runs at once */
    CHECK(mui_rt_ts_exec("vol.value = 6"));
    CHECK(box->rect.w == 40);                                             /* not before the tick */
    mui_rt_tick(0);
    CHECK(box->rect.w == 60);                                             /* no time needs to pass */
    CHECK(mui_rt_ts_exec("bind echo.text = title.text\ntitle.text = \"Bound\""));
    mui_rt_tick(0);
    CHECK(!strcmp(mui_label_text(mui_rt_find(doc, "echo")), "Bound"));    /* text follows too */
    CHECK(mui_rt_ts_exec("bind box.w = 99"));                             /* bind again: the new rule wins */
    CHECK(box->rect.w == 99);
    mui_rt_tick(60);
    CHECK(box->rect.w == 99);
    CHECK(!mui_rt_ts_exec("bind box.h = nosuch.x"));                      /* a bad expression is refused */
    CHECK(mui_rt_ts_exec("bind b2.x = 41"));
    log_text[0] = 0;
    CHECK(mui_rt_ts_exec("b2.remove()"));                                 /* a binding to a gone element drops at once */
    CHECK(strstr(log_text, "bind: dropped"));
    mui_rt_tick(60);
    log_text[0] = 0;
    CHECK(mui_rt_ts_exec("bind box.w = 60"));
    mui_rt_find(doc, "b2");

    /* the triggers: a user change, a variable, and C code that changes a value quietly */
    CHECK(mui_rt_ts_exec("bind box.h = cb2.checked * 5 + 20"));
    CHECK(box->rect.h == 20);
    tap(mui_rt_find(doc, "cb2"));                                         /* the user checks the box: a change event */
    mui_rt_tick(0);
    CHECK(box->rect.h == 25);
    CHECK(mui_rt_ts_exec("var n = 3\nbind box.y = n * 2"));
    CHECK(box->rect.y == 6);
    CHECK(mui_rt_ts_exec("n = 5"));                                       /* a variable counts as changed after a script runs */
    mui_rt_tick(0);
    CHECK(box->rect.y == 10);
    CHECK(mui_rt_ts_exec("bind box.x = vol.value * 3"));
    mui_slider_set(vol, 4);                                               /* quiet: the core sends no event */
    mui_rt_tick(0);
    CHECK(box->rect.x == 18);                                             /* 6 * 3: the binding has not seen the change */
    mui_rt_changed(vol);
    mui_rt_tick(0);
    CHECK(box->rect.x == 12);                                             /* 4 * 3 */

    /* a chain runs in one tick, and a cycle that settles stops */
    CHECK(mui_rt_ts_exec("bind box.w = vol.value * 2\nbind box.h = box.w + 1"));
    CHECK(mui_rt_ts_exec("vol.value = 5"));
    mui_rt_tick(0);
    CHECK(box->rect.w == 10 && box->rect.h == 11);
    CHECK(mui_rt_ts_exec("bind box.x = box.y\nbind box.y = box.x"));      /* a cycle with one answer */
    log_text[0] = 0;
    mui_rt_tick(0);
    CHECK(box->rect.x == box->rect.y && !strstr(log_text, "bind: loop"));

    /* a cycle that never settles is cut at the pass limit, and its bindings are dropped */
    CHECK(mui_rt_ts_exec("bind box.x = box.y + 1\nbind box.y = box.x + 1"));
    log_text[0] = 0;
    mui_rt_tick(0);
    CHECK(strstr(log_text, "bind: loop dropped"));
    {
        int16_t x = box->rect.x;
        mui_rt_tick(0);
        CHECK(box->rect.x == x);                                          /* nothing runs any more */
    }

    /* an expression that reads more elements than MUI_RT_TS_BIND_DEPS is refused */
    log_text[0] = 0;
    CHECK(!mui_rt_ts_exec("bind box.w = title.x + vol.x + cb2.x + echo.x"));
    CHECK(strstr(log_text, "bind: too many sources"));

    /* the store counts as a variable, and C code that changes it calls mui_rt_changed(NULL) */
    mui_rt_ts_set_store(&store);
    CHECK(mui_rt_ts_exec("store.level = 11\nbind box.x = store.level"));
    CHECK(box->rect.x == 11);
    CHECK(mui_rt_ts_exec("store.level = 12"));
    mui_rt_tick(0);
    CHECK(box->rect.x == 12);                                             /* a script wrote it */
    store_set("level", 13);                                               /* C wrote it */
    mui_rt_tick(0);
    CHECK(box->rect.x == 12);
    mui_rt_changed(NULL);
    mui_rt_tick(0);
    CHECK(box->rect.x == 13);
    mui_rt_ts_set_store(NULL);                                            /* the later tests start without a store */

    /* an element that a script removes ends the bindings that read it, and a new element with the same id doesn't inherit them */
    CHECK(mui_rt_ts_exec("var tmp = template(\"One\", box)\nbind box.y = tmp.x + 50"));
    CHECK(box->rect.y == 51);
    log_text[0] = 0;
    CHECK(mui_rt_ts_exec("tmp.remove()\ntmp = template(\"Seven\", box)"));
    CHECK(strstr(log_text, "bind: dropped"));                             /* at once, not at the next tick */
    mui_rt_tick(0);
    CHECK(box->rect.y == 51);                                             /* the new element's x is 7, and the binding is gone */
    CHECK(mui_rt_ts_exec("tmp.remove()"));

    /* an element that a script removes ends the bindings that read it */
    CHECK(mui_rt_ts_exec("bind box.h = echo.x + 30"));
    log_text[0] = 0;
    CHECK(mui_rt_ts_exec("echo.remove()"));
    mui_rt_tick(0);
    CHECK(strstr(log_text, "bind: dropped"));

    /* on: a handler written next to the code, and the store */
    CHECK(mui_rt_ts_exec("var hits = 0\non cb2.change { hits = hits + 10 * event }"));
    tap(mui_rt_find(doc, "cb2"));
    CHECK(value_of("hits") == 10);                                        /* event is CHANGE, which is 1 */
    CHECK(!mui_rt_ts_exec("on cb2.nothing { hits = 0 }"));

    /* on works inside a function, an if, and a while, and a later on replaces an earlier one */
    CHECK(mui_rt_ts_exec("var armed = 0\nfunc arm() { on cb2.change { armed = armed + 1 } }\narm()"));
    tap(mui_rt_find(doc, "cb2"));
    CHECK(value_of("armed") == 1 && value_of("hits") == 10);              /* the new handler replaced the old one */
    CHECK(mui_rt_ts_exec("arm()"));                                       /* again: still one handler */
    tap(mui_rt_find(doc, "cb2"));
    CHECK(value_of("armed") == 2);
    CHECK(mui_rt_ts_exec("if 1 { on cb2.change { armed = armed + 100 } }"));
    tap(mui_rt_find(doc, "cb2"));
    CHECK(value_of("armed") == 102);
    CHECK(mui_rt_ts_exec("var i = 0\nwhile i < 2 {\non cb2.change { armed = armed + 1000 * (i + 1) }\ni = i + 1\n}"));
    tap(mui_rt_find(doc, "cb2"));
    CHECK(value_of("armed") == 3102);                                     /* i is 2 when the handler runs: a handler sees globals */
    CHECK(mui_rt_ts_exec("on cb2.change { hits = hits + 10 * event }"));  /* back to the first handler for the tests below */
    CHECK(!mui_rt_ts_exec("var z = store.volume"));                        /* no store, no name */
    mui_rt_ts_set_store(&store);
    CHECK(mui_rt_ts_exec("store.volume = 30"));
    CHECK(value_of("store.volume") == 30);
    CHECK(value_of("store.missing") == 0);
    CHECK(value_of("store.get(\"missing\", 77)") == 77);
    CHECK(value_of("store.get(\"volume\", 77)") == 30);
    CHECK(!mui_rt_ts_exec("store.name = \"text\""));                     /* numbers only */
    CHECK(mui_rt_ts_exec("vol.value = store.volume / 10"));
    CHECK(mui_slider_value(vol) == 3);

    /* timers call a function by name */
    CHECK(mui_rt_ts_exec("var t1 = every(100, \"tick\")\nvar u = after(250, \"later\")"));
    mui_rt_tick(99);  CHECK(value_of("ticks") == 0);
    mui_rt_tick(1);   CHECK(value_of("ticks") == 1);
    mui_rt_tick(150); CHECK(value_of("once") == 1 && value_of("ticks") == 2);
    CHECK(mui_rt_ts_exec("cancel(t1)"));
    mui_rt_tick(1000);
    CHECK(value_of("ticks") == 2 && value_of("once") == 1);

    /* animation, creating elements, and removing them */
    CHECK(mui_rt_ts_exec("animate(vol, \"x\", 50, 100)"));
    mui_tick(100);
    CHECK(mui_rt_find(doc, "vol")->rect.x == 50);
    CHECK(mui_rt_ts_exec("var made = template(\"Card\", box)\nbegin()\nprint \"item \", 1\nmade.title.text = text()"));
    mui_obj_t *item = box->child;
    while (item && item->next) item = item->next;
    CHECK(item && !strcmp(mui_label_text(mui_rt_part(item, "title")), "item 1"));
    CHECK(value_of("get(made, \"w\") > 0") == 1);
    CHECK(mui_rt_ts_exec("set(made.title, \"text\", \"changed\")"));
    CHECK(!strcmp(mui_label_text(mui_rt_part(item, "title")), "changed"));
    CHECK(mui_rt_ts_exec("remove(made)"));
    mui_refresh();
    CHECK(mui_rt_ts_exec("var gone = 0"));
    CHECK(!mui_rt_ts_exec("made.hide()"));                                /* the handle of a removed copy */
    CHECK(value_of("set(title, \"hidden\", 1)") == 1);
    CHECK(mui_rt_find(doc, "title")->flags & MUI_F_HIDDEN);
    CHECK(value_of("set(title, \"checked\", 1)") == 0);                 /* a label has no such property */
    CHECK(strstr(log_text, "no such element or property"));
    CHECK(mui_rt_ts_exec("remove(vol)"));
    CHECK(mui_rt_find(doc, "vol") == NULL);
    mui_refresh();

    /* errors are reported, not fatal */
    CHECK(!mui_rt_ts_exec("nope()"));
    CHECK(strstr(mui_rt_ts_last_error(), "unknown"));
    CHECK(!mui_rt_ts_exec("var = ="));
    const char *bad = "<mui><label id=\"l\">x</label><script type=\"tinyscript\">this is not valid</script></mui>";
    mui_rt_doc_t *doc2 = load_text(mui_screen(), bad, strlen(bad), &err);
    CHECK(doc2 && err.status == MUI_RT_E_SCRIPT);
    mui_rt_unload(doc2);
    const char *other = "<mui><script type=\"javascript\">garbage(</script></mui>";
    mui_rt_doc_t *doc3 = load_text(mui_screen(), other, strlen(other), &err);
    CHECK(doc3 && err.status == MUI_RT_OK);                               /* left for another engine */
    mui_rt_unload(doc3);

    /* a handle that outlives its element is refused */
    CHECK(mui_rt_ts_exec("var keep = find(\"title\")"));
    mui_rt_unload(doc);
    CHECK(value_of("set(keep, \"x\", 1)") == 0);
    CHECK(!mui_rt_ts_exec("keep.x = 1"));
    CHECK(value_of("find(\"title\")") == 0);

    /* a dialog deletes itself when answered, and its id finds nothing after that */
    {
        static const char dlg[] = "<mui><dialog id=\"ask\" open=\"true\" buttons=\"A,B\"/></mui>";
        mui_rt_doc_t *dd = load_text(mui_screen(), dlg, sizeof dlg - 1, &err);
        CHECK(dd && mui_rt_find(dd, "ask") != NULL && value_of("find(\"ask\")") != 0);
        CHECK(mui_rt_ts_exec("var dh = find(\"ask\")"));
        mui_input_key(MUI_KEY_ENTER);                                     /* the first button has the focus */
        mui_tick(10);
        mui_refresh();
        CHECK(dd && mui_rt_find(dd, "ask") == NULL);                      /* the id finds nothing */
        CHECK(value_of("find(\"ask\")") == 0);                            /* and a script's find gives 0 */
        log_text[0] = 0;
        last = -9999;
        CHECK(mui_rt_ts_exec("call(\"sink\", get(dh, \"choice\"))"));    /* a kept handle gives 0... */
        CHECK(last == 0 && strstr(log_text, "get: no such element"));     /* ...and a line in the log */
        if (dd) mui_rt_unload(dd);
        mui_refresh();
    }

    /* pages: goto and back are attributes, and each page starts clean */
    mui_rt_set_pages(page_source, NULL);
    CHECK(mui_rt_navigate("home"));
    mui_rt_tick(0);
    CHECK(mui_rt_page() != NULL && mui_rt_find(mui_rt_page(), "go") != NULL);
    CHECK(value_of("home_var") == 1);
    tap(mui_rt_find(mui_rt_page(), "go"));
    mui_rt_tick(0);
    CHECK(mui_rt_find(mui_rt_page(), "back") != NULL && mui_rt_find(mui_rt_page(), "go") == NULL);
    CHECK(value_of("about_var") == 2);
    CHECK(value_of("home_var") == -9999);                                 /* the old page's variable is gone */
    tap(mui_rt_find(mui_rt_page(), "back"));
    mui_rt_tick(0);
    CHECK(mui_rt_find(mui_rt_page(), "go") != NULL);
    CHECK(value_of("home_var") == 1);
    CHECK(mui_rt_navigate("broken"));
    mui_rt_tick(0);
    CHECK(mui_rt_find(mui_rt_page(), "go") != NULL);                      /* a broken page leaves this one */
    CHECK(value_of("home_var") == 1);                                     /* with its script running again */
    mui_rt_unload(mui_rt_page());

    mui_rt_ts_deinit();
    mui_refresh();
    mui_deinit();
    CHECK(live == 0);

#if MUI_RT_LANG
    test_language_table();
#endif
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    puts("all TinyScript tests passed");
    return 0;
}
