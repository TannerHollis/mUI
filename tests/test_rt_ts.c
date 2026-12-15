/* Tests for the script engine: the language changes, scripts, handlers, timers, and pages. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mgui/mg_rt_ts.h>
#include <mgui/mg_rt_lang.h>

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
    &mg_rt_tag_toggle, &mg_rt_tag_slider, &mg_rt_tag_progress, &mg_rt_tag_textfield, &mg_rt_tag_dialog,
};

/* TinyScript can't return a value to C, so a script reports one through a native */
static int32_t last;
static char seen[32];
static int32_t twice(const char *arg) { return 2 * atoi(arg); }
static int32_t sink(const char *arg) { last = atoi(arg); return 0; }
static const mg_rt_native_t native_twice = { "twice", twice };
static const mg_rt_native_t native_sink = { "sink", sink };
static int32_t shout(const char *arg) { snprintf(seen, sizeof seen, "%s", arg); return (int32_t)strlen(arg); }
static const mg_rt_native_t native_shout = { "shout", shout };
static const mg_rt_native_t *const natives[] = { &native_twice, &native_sink, &native_shout };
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
static const mg_rt_ts_store_t store = { store_get, store_set };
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
    if (!mg_rt_ts_exec(src)) return -9999;
    return last;
}

static const char app[] =
    "<mgui>\n"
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
    "</mgui>\n";

static const char *page_source(const char *name, size_t *len, void *user)
{
    static const char home[] =
        "<mgui><button id=\"go\" goto=\"about\">Go</button>"
        "<script type=\"tinyscript\">var home_var = 1</script></mgui>";
    static const char about[] =
        "<mgui><button id=\"back\" back>Back</button>"
        "<script type=\"tinyscript\">var about_var = 2</script></mgui>";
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

/* ---------------------------------------------------- the language table */
#if MG_RT_LANG
static char *slurp(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", MGUI_ROOT, name);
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
    char *engine = slurp("rt/ts/mg_rt_ts.c"), *core = slurp("rt/ts/tinyscript.c");
    CHECK(engine && core);
    if (!engine || !core) { free(engine); free(core); return; }

    /* functions: the engine's table is `{ "name", CFUNC(` */
    int n = 0;
    {
        const char *p = engine;
        while ((p = strstr(p, "\", CFUNC("))) {
            const char *q = p;
            while (q > engine && q[-1] != '"') q--;
            if (n < 64 && p - q < 16) { memcpy(names[n], q, (size_t)(p - q)); names[n][p - q] = 0; n++; }
            p += 3;
        }
    }
    CHECK(n > 10);
    for (int i = 0; i < n; i++) {                                         /* the engine's, in the table */
        bool found = false;
        for (size_t j = 0; j < mg_rt_lang_function_count(); j++)
            if (!strcmp(mg_rt_lang_function(j)->name, names[i])) found = true;
        if (!found) printf("function missing from the language table: %s\n", names[i]);
        CHECK(found);
    }
    for (size_t j = 0; j < mg_rt_lang_function_count(); j++) {            /* the table's, in the engine */
        if (!in_list(names, n, mg_rt_lang_function(j)->name))
            printf("function in the table, not in the engine: %s\n", mg_rt_lang_function(j)->name);
        CHECK(in_list(names, n, mg_rt_lang_function(j)->name));
    }

    /* methods: `strcmp(m, "name")` */
    n = names_in(engine, NULL, "strcmp(m, \"", names, 64);
    for (int i = 0; i < n; i++) {
        bool found = false;
        for (size_t j = 0; j < mg_rt_lang_method_count(); j++)
            if (!strcmp(mg_rt_lang_method(j)->name, names[i])) found = true;
        if (!found) printf("method missing from the language table: %s\n", names[i]);
        CHECK(found);
    }
    for (size_t j = 0; j < mg_rt_lang_method_count(); j++) {
        if (!in_list(names, n, mg_rt_lang_method(j)->name))
            printf("method in the table, not in the engine: %s\n", mg_rt_lang_method(j)->name);
        CHECK(in_list(names, n, mg_rt_lang_method(j)->name));
    }

    /* keywords: the entries between "// keywords" and "// operators" */
    {
        const char *from = strstr(core, "// keywords"), *to = from ? strstr(from, "// operators") : NULL;
        CHECK(from && to);
        n = from && to ? names_in(from, to, "{ \"", names, 64) : 0;
        CHECK(n >= 9);
        for (int i = 0; i < n; i++) {
            bool found = false;
            for (size_t j = 0; j < mg_rt_lang_keyword_count(); j++)
                if (!strcmp(mg_rt_lang_keyword(j)->name, names[i])) found = true;
            if (!found) printf("keyword missing from the language table: %s\n", names[i]);
            CHECK(found);
        }
        for (size_t j = 0; j < mg_rt_lang_keyword_count(); j++) {
            if (!in_list(names, n, mg_rt_lang_keyword(j)->name))
                printf("keyword in the table, not in the engine: %s\n", mg_rt_lang_keyword(j)->name);
            CHECK(in_list(names, n, mg_rt_lang_keyword(j)->name));
        }
    }

    /* the events' constants exist in the engine */
    for (size_t j = 0; j < mg_rt_lang_event_count(); j++) {
        const mg_rt_lang_event_t *e = mg_rt_lang_event(j);
        if (e->constant) CHECK(strstr(engine, e->constant) != NULL);
        CHECK(strstr(engine, e->name) != NULL || !strcmp(e->name, "choice"));
    }
    CHECK(!mg_rt_lang_keyword(mg_rt_lang_keyword_count()) && !mg_rt_lang_function(mg_rt_lang_function_count()));
    free(engine);
    free(core);
}
#endif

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
    mg_rt_set_natives(natives, 3);
    mg_rt_set_log(on_log);
    CHECK(mg_rt_ts_init(memory, sizeof memory));

    /* a script runs after the load, and every id is a variable that holds a handle */
    mg_rt_doc_t *doc = mg_rt_load(mg_screen(), app, sizeof app - 1, &err);
    CHECK(doc && err.status == MG_RT_OK);
    if (!doc) { printf("load: %s (%s)\n", mg_rt_error_text(&err), log_text); return 1; }
    mg_obj_t *title = mg_rt_find(doc, "title");
    CHECK(!strcmp(mg_label_text(title), "Loaded"));
    CHECK(mg_checkbox_checked(mg_rt_find(doc, "cb")));
    CHECK(mg_slider_value(mg_rt_find(doc, "vol")) == 7);
    CHECK(mg_rt_find(doc, "vol")->rect.x == 12);
    mg_refresh();

    /* a click calls the function that onclick names, with the element and the event */
    tap(mg_rt_find(doc, "ok"));
    CHECK(!strcmp(mg_label_text(title), "Clicked 1"));
    tap(mg_rt_find(doc, "ok"));
    CHECK(!strcmp(mg_label_text(title), "Clicked 2"));
    CHECK(mg_rt_find(doc, "ok")->rect.y == 27);                           /* the handler's w.y = w.y + 1 */
    tap(mg_rt_find(doc, "cb"));
    CHECK(!mg_checkbox_checked(mg_rt_find(doc, "cb")));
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
    CHECK(mg_rt_ts_exec("begin()\nprint \"a\", 1, \"b\"\nvar s = text()"));
    CHECK(value_of("call(\"shout\", s)") == 3 && !strcmp(seen, "a1b"));
    CHECK(value_of("call(\"shout\", 5555555)") == 7);                   /* a number is not a string */
    CHECK(value_of("set(title, \"text\", 7)") == 1);                    /* a number written to text is its digits */
    CHECK(!strcmp(mg_label_text(title), "7"));
    CHECK(mg_rt_ts_exec("title.text = 42 + 1"));
    CHECK(!strcmp(mg_label_text(title), "43"));
    CHECK(mg_rt_ts_exec("bind echo.text = 5 * 5"));
    CHECK(!strcmp(mg_label_text(mg_rt_find(doc, "echo")), "25"));

    /* a function that doesn't return gives back 0, not the last result */
    CHECK(mg_rt_ts_exec("func seven() { return 7 }\nfunc fallsoff() { var q = 1 }\nfunc early(x) { if x > 0 { return 5 } }"));
    CHECK(value_of("seven()") == 7);
    CHECK(value_of("fallsoff()") == 0);                                    /* after a call that returned 7 */
    CHECK(value_of("early(1)") == 5);
    CHECK(value_of("early(0)") == 0);                                     /* the branch that falls off the end */
    CHECK(value_of("seven() + fallsoff()") == 7);

    /* a script can't crash the device */
    CHECK(value_of("7 / 0") == 0 && value_of("7 % 0") == 0);
    CHECK(value_of("1 << 99") == 0 && value_of("5 - 8 / -1 - 8 % -1") == 13);

    /* a loop that never ends is stopped, not left to freeze the device */
    CHECK(mg_rt_ts_exec("var spin = 1\nwhile spin > 0 { spin = spin + 1 }") == false);
    CHECK(value_of("1 + 1") == 2);                                        /* the engine still works */

    /* arrays use brackets, as in C */
    CHECK(mg_rt_ts_exec("array a[4] = 10, 20, 30\nvar t = 0"));
    CHECK(value_of("a[0] + a[1] + a[2]") == 60);
    CHECK(value_of("a[3]") == 0);
    CHECK(value_of("a[-1]") == 4);
    CHECK(mg_rt_ts_exec("a[3] = 7\na[1] = a[1] + 1"));
    CHECK(value_of("a[3] * 100 + a[1]") == 721);
    CHECK(!mg_rt_ts_exec("var z = a[4]"));                                /* out of bounds */
    CHECK(strstr(mg_rt_ts_last_error(), "bounds"));
    CHECK(!mg_rt_ts_exec("array b[2]\nb(1) = 3"));                       /* the old form is gone */
    CHECK(mg_rt_ts_exec("func sum(v) { array v\nreturn v[0] + v[1] }"));
    CHECK(value_of("sum(a)") == 31);

    /* members: an element has properties, and a bare id names the element */
    mg_obj_t *vol = mg_rt_find(doc, "vol");
    CHECK(mg_rt_ts_exec("title.text = \"Member\""));
    CHECK(!strcmp(mg_label_text(title), "Member"));
    CHECK(value_of("title.x") == 5);
    CHECK(mg_rt_ts_exec("vol.value = 4\nvol.x = vol.x + 8"));
    CHECK(mg_slider_value(vol) == 4 && vol->rect.x == 20);
    CHECK(value_of("vol.value * 10 + vol.x") == 60);
    CHECK(mg_rt_ts_exec("var p = find(\"title\")\np.y = 33"));
    CHECK(title->rect.y == 33);
    CHECK(value_of("call(\"shout\", title.text)") == 6 && !strcmp(seen, "Member"));
    CHECK(value_of("title.w > 0") == 1);
    CHECK(!mg_rt_ts_exec("title.bogus = 1"));
    CHECK(strstr(mg_rt_ts_last_error(), "member"));
    CHECK(!mg_rt_ts_exec("var q = title.bogus"));
    CHECK(!mg_rt_ts_exec("var r = nothing.x"));                           /* no such name */
    CHECK(strstr(mg_rt_ts_last_error(), "unknown"));
    CHECK(!mg_rt_ts_exec("var k = 5\nk.x = 1"));                          /* a number is not an element */
    CHECK(!mg_rt_ts_exec("var f = title + 4\nf.x = 1"));                  /* a made-up pointer is refused */
    CHECK(title->rect.x == 5);
    CHECK(mg_rt_ts_exec("title.y = 5"));

    /* methods, and templates that fill in $1 to $9 */
    mg_obj_t *box = mg_rt_find(doc, "box");
    CHECK(mg_rt_ts_exec("var row = {<label id=\"r$1\">Row $1: $2</label>}"));
    CHECK(mg_rt_ts_exec("box.add(row, 7, \"seven\")"));
    CHECK(mg_rt_find(doc, "r7") && !strcmp(mg_label_text(mg_rt_find(doc, "r7")), "Row 7: seven"));
    CHECK(value_of("box.add(row, 8, 9)") == 1);
    CHECK(mg_rt_find(doc, "r8") && !strcmp(mg_label_text(mg_rt_find(doc, "r8")), "Row 8: 9"));
    CHECK(mg_rt_ts_exec("var cost = {<label id=\"c1\">Cost $$$1</label>}\nbox.add(cost, 5)"));
    CHECK(!strcmp(mg_label_text(mg_rt_find(doc, "c1")), "Cost $5"));       /* $$ is a dollar */
    CHECK(value_of("box.add({<bogus/>})") == 0);                          /* a bad fragment adds nothing */
    CHECK(mg_rt_ts_exec("r7.hide()"));
    CHECK(mg_rt_find(doc, "r7")->flags & MG_F_HIDDEN);
    CHECK(mg_rt_ts_exec("r7.show()"));
    CHECK(!(mg_rt_find(doc, "r7")->flags & MG_F_HIDDEN));
    CHECK(mg_rt_ts_exec("r8.disable()"));
    CHECK(mg_rt_find(doc, "r8")->flags & MG_F_DISABLED);
    CHECK(mg_rt_ts_exec("r8.enable()"));
    CHECK(!(mg_rt_find(doc, "r8")->flags & MG_F_DISABLED));
    CHECK(mg_rt_ts_exec("vol.animate(\"x\", 70, 100)"));
    mg_tick(100);
    CHECK(vol->rect.x == 70);
    CHECK(mg_rt_ts_exec("r8.remove()"));
    CHECK(mg_rt_find(doc, "r8") == NULL && mg_rt_find(doc, "r7") != NULL);
    CHECK(mg_rt_ts_exec("box.clear()"));
    CHECK(mg_rt_find(doc, "r7") == NULL && mg_rt_find(doc, "c1") == NULL);
    mg_refresh();
    CHECK(box->child == NULL);
    CHECK(!mg_rt_ts_exec("title.nothing()"));                             /* no such method */
    CHECK(!mg_rt_ts_exec("var four = 4\nfour.hide()"));                   /* not an element */
    CHECK(mg_rt_ts_exec("vol.x = 12"));

    /* bind: a member follows an expression, and the engine runs it when something that it reads changes */
    CHECK(mg_rt_ts_exec("vol.value = 4\nbind box.w = vol.value * 10"));
    CHECK(box->rect.w == 40);                                             /* it runs at once */
    CHECK(mg_rt_ts_exec("vol.value = 6"));
    CHECK(box->rect.w == 40);                                             /* not before the tick */
    mg_rt_tick(0);
    CHECK(box->rect.w == 60);                                             /* no time needs to pass */
    CHECK(mg_rt_ts_exec("bind echo.text = title.text\ntitle.text = \"Bound\""));
    mg_rt_tick(0);
    CHECK(!strcmp(mg_label_text(mg_rt_find(doc, "echo")), "Bound"));      /* text follows too */
    CHECK(mg_rt_ts_exec("bind box.w = 99"));                              /* bind again: the new rule wins */
    CHECK(box->rect.w == 99);
    mg_rt_tick(60);
    CHECK(box->rect.w == 99);
    CHECK(!mg_rt_ts_exec("bind box.h = nosuch.x"));                       /* a bad expression is refused */
    CHECK(mg_rt_ts_exec("bind b2.x = 41"));
    log_text[0] = 0;
    CHECK(mg_rt_ts_exec("b2.remove()"));                                  /* a binding to a gone element drops at once */
    CHECK(strstr(log_text, "bind: dropped"));
    mg_rt_tick(60);
    log_text[0] = 0;
    CHECK(mg_rt_ts_exec("bind box.w = 60"));
    mg_rt_find(doc, "b2");

    /* the triggers: a user change, a variable, and C code that changes a value quietly */
    CHECK(mg_rt_ts_exec("bind box.h = cb2.checked * 5 + 20"));
    CHECK(box->rect.h == 20);
    tap(mg_rt_find(doc, "cb2"));                                          /* the user checks the box: a change event */
    mg_rt_tick(0);
    CHECK(box->rect.h == 25);
    CHECK(mg_rt_ts_exec("var n = 3\nbind box.y = n * 2"));
    CHECK(box->rect.y == 6);
    CHECK(mg_rt_ts_exec("n = 5"));                                        /* a variable counts as changed after a script runs */
    mg_rt_tick(0);
    CHECK(box->rect.y == 10);
    CHECK(mg_rt_ts_exec("bind box.x = vol.value * 3"));
    mg_slider_set(vol, 4);                                                /* quiet: the core sends no event */
    mg_rt_tick(0);
    CHECK(box->rect.x == 18);                                             /* 6 * 3: the binding has not seen the change */
    mg_rt_changed(vol);
    mg_rt_tick(0);
    CHECK(box->rect.x == 12);                                             /* 4 * 3 */

    /* a chain runs in one tick, and a cycle that settles stops */
    CHECK(mg_rt_ts_exec("bind box.w = vol.value * 2\nbind box.h = box.w + 1"));
    CHECK(mg_rt_ts_exec("vol.value = 5"));
    mg_rt_tick(0);
    CHECK(box->rect.w == 10 && box->rect.h == 11);
    CHECK(mg_rt_ts_exec("bind box.x = box.y\nbind box.y = box.x"));       /* a cycle with one answer */
    log_text[0] = 0;
    mg_rt_tick(0);
    CHECK(box->rect.x == box->rect.y && !strstr(log_text, "bind: loop"));

    /* a cycle that never settles is cut at the pass limit, and its bindings are dropped */
    CHECK(mg_rt_ts_exec("bind box.x = box.y + 1\nbind box.y = box.x + 1"));
    log_text[0] = 0;
    mg_rt_tick(0);
    CHECK(strstr(log_text, "bind: loop dropped"));
    {
        int16_t x = box->rect.x;
        mg_rt_tick(0);
        CHECK(box->rect.x == x);                                          /* nothing runs any more */
    }

    /* an expression that reads more elements than MG_RT_TS_BIND_DEPS is refused */
    log_text[0] = 0;
    CHECK(!mg_rt_ts_exec("bind box.w = title.x + vol.x + cb2.x + echo.x"));
    CHECK(strstr(log_text, "bind: too many sources"));

    /* the store counts as a variable, and C code that changes it calls mg_rt_changed(NULL) */
    mg_rt_ts_set_store(&store);
    CHECK(mg_rt_ts_exec("store.level = 11\nbind box.x = store.level"));
    CHECK(box->rect.x == 11);
    CHECK(mg_rt_ts_exec("store.level = 12"));
    mg_rt_tick(0);
    CHECK(box->rect.x == 12);                                             /* a script wrote it */
    store_set("level", 13);                                               /* C wrote it */
    mg_rt_tick(0);
    CHECK(box->rect.x == 12);
    mg_rt_changed(NULL);
    mg_rt_tick(0);
    CHECK(box->rect.x == 13);
    mg_rt_ts_set_store(NULL);                                             /* the later tests start without a store */

    /* an element that a script removes ends the bindings that read it, and a new element with the same id doesn't inherit them */
    CHECK(mg_rt_ts_exec("append(\"\", {<label id=\"tmp\" x=\"1\">t</label>})\nbind box.y = tmp.x + 50"));
    CHECK(box->rect.y == 51);
    log_text[0] = 0;
    CHECK(mg_rt_ts_exec("tmp.remove()\nappend(\"\", {<label id=\"tmp\" x=\"7\">t</label>})"));
    CHECK(strstr(log_text, "bind: dropped"));                             /* at once, not at the next tick */
    mg_rt_tick(0);
    CHECK(box->rect.y == 51);                                             /* the new element's x is 7, and the binding is gone */
    CHECK(mg_rt_ts_exec("tmp.remove()"));

    /* an element that a script removes ends the bindings that read it */
    CHECK(mg_rt_ts_exec("bind box.h = echo.x + 30"));
    log_text[0] = 0;
    CHECK(mg_rt_ts_exec("echo.remove()"));
    mg_rt_tick(0);
    CHECK(strstr(log_text, "bind: dropped"));

    /* on: a handler written next to the code, and the store */
    CHECK(mg_rt_ts_exec("var hits = 0\non cb2.change { hits = hits + 10 * event }"));
    tap(mg_rt_find(doc, "cb2"));
    CHECK(value_of("hits") == 10);                                        /* event is CHANGE, which is 1 */
    CHECK(!mg_rt_ts_exec("on cb2.nothing { hits = 0 }"));

    /* on works inside a function, an if, and a while, and a later on replaces an earlier one */
    CHECK(mg_rt_ts_exec("var armed = 0\nfunc arm() { on cb2.change { armed = armed + 1 } }\narm()"));
    tap(mg_rt_find(doc, "cb2"));
    CHECK(value_of("armed") == 1 && value_of("hits") == 10);              /* the new handler replaced the old one */
    CHECK(mg_rt_ts_exec("arm()"));                                        /* again: still one handler */
    tap(mg_rt_find(doc, "cb2"));
    CHECK(value_of("armed") == 2);
    CHECK(mg_rt_ts_exec("if 1 { on cb2.change { armed = armed + 100 } }"));
    tap(mg_rt_find(doc, "cb2"));
    CHECK(value_of("armed") == 102);
    CHECK(mg_rt_ts_exec("var i = 0\nwhile i < 2 {\non cb2.change { armed = armed + 1000 * (i + 1) }\ni = i + 1\n}"));
    tap(mg_rt_find(doc, "cb2"));
    CHECK(value_of("armed") == 3102);                                     /* i is 2 when the handler runs: a handler sees globals */
    CHECK(mg_rt_ts_exec("on cb2.change { hits = hits + 10 * event }"));   /* back to the first handler for the tests below */
    CHECK(!mg_rt_ts_exec("var z = store.volume"));                         /* no store, no name */
    mg_rt_ts_set_store(&store);
    CHECK(mg_rt_ts_exec("store.volume = 30"));
    CHECK(value_of("store.volume") == 30);
    CHECK(value_of("store.missing") == 0);
    CHECK(value_of("store.get(\"missing\", 77)") == 77);
    CHECK(value_of("store.get(\"volume\", 77)") == 30);
    CHECK(!mg_rt_ts_exec("store.name = \"text\""));                      /* numbers only */
    CHECK(mg_rt_ts_exec("vol.value = store.volume / 10"));
    CHECK(mg_slider_value(vol) == 3);

    /* timers call a function by name */
    CHECK(mg_rt_ts_exec("var t1 = every(100, \"tick\")\nvar u = after(250, \"later\")"));
    mg_rt_tick(99);  CHECK(value_of("ticks") == 0);
    mg_rt_tick(1);   CHECK(value_of("ticks") == 1);
    mg_rt_tick(150); CHECK(value_of("once") == 1 && value_of("ticks") == 2);
    CHECK(mg_rt_ts_exec("cancel(t1)"));
    mg_rt_tick(1000);
    CHECK(value_of("ticks") == 2 && value_of("once") == 1);

    /* animation, creating elements, and removing them */
    CHECK(mg_rt_ts_exec("animate(vol, \"x\", 50, 100)"));
    mg_tick(100);
    CHECK(mg_rt_find(doc, "vol")->rect.x == 50);
    CHECK(mg_rt_ts_exec("begin()\nprint {<label id=\"n}, 1, {\">item }, 1, {</label>}\nvar made = append(\"box\", text())"));
    CHECK(value_of("made") == 1);
    mg_obj_t *item = mg_rt_find(doc, "n1");
    CHECK(item && !strcmp(mg_label_text(item), "item 1"));
    CHECK(value_of("get(find(\"n1\"), \"w\") > 0") == 1);
    CHECK(mg_rt_ts_exec("set(find(\"n1\"), \"text\", \"changed\")"));
    CHECK(!strcmp(mg_label_text(mg_rt_find(doc, "n1")), "changed"));
    CHECK(mg_rt_ts_exec("remove(find(\"n1\"))"));
    CHECK(mg_rt_find(doc, "n1") == NULL);
    CHECK(value_of("append(\"nowhere\", \"<label/>\")") == 0);
    CHECK(value_of("set(title, \"hidden\", 1)") == 1);
    CHECK(mg_rt_find(doc, "title")->flags & MG_F_HIDDEN);
    CHECK(value_of("set(title, \"checked\", 1)") == 0);                 /* a label has no such property */
    CHECK(strstr(log_text, "no such element or property"));
    CHECK(mg_rt_ts_exec("remove(vol)"));
    CHECK(mg_rt_find(doc, "vol") == NULL);
    mg_refresh();

    /* errors are reported, not fatal */
    CHECK(!mg_rt_ts_exec("nope()"));
    CHECK(strstr(mg_rt_ts_last_error(), "unknown"));
    CHECK(!mg_rt_ts_exec("var = ="));
    const char *bad = "<mgui><label id=\"l\">x</label><script type=\"tinyscript\">this is not valid</script></mgui>";
    mg_rt_doc_t *doc2 = mg_rt_load(mg_screen(), bad, strlen(bad), &err);
    CHECK(doc2 && err.status == MG_RT_E_SCRIPT);
    mg_rt_unload(doc2);
    const char *other = "<mgui><script type=\"javascript\">garbage(</script></mgui>";
    mg_rt_doc_t *doc3 = mg_rt_load(mg_screen(), other, strlen(other), &err);
    CHECK(doc3 && err.status == MG_RT_OK);                                /* left for another engine */
    mg_rt_unload(doc3);

    /* a handle that outlives its element is refused */
    CHECK(mg_rt_ts_exec("var keep = find(\"title\")"));
    mg_rt_unload(doc);
    CHECK(value_of("set(keep, \"x\", 1)") == 0);
    CHECK(!mg_rt_ts_exec("keep.x = 1"));
    CHECK(value_of("find(\"title\")") == 0);

    /* a dialog deletes itself when answered, and its id finds nothing after that */
    {
        static const char dlg[] = "<mgui><dialog id=\"ask\" open=\"true\" buttons=\"A,B\"/></mgui>";
        mg_rt_doc_t *dd = mg_rt_load(mg_screen(), dlg, sizeof dlg - 1, &err);
        CHECK(dd && mg_rt_find(dd, "ask") != NULL && value_of("find(\"ask\")") != 0);
        CHECK(mg_rt_ts_exec("var dh = find(\"ask\")"));
        mg_input_key(MG_KEY_ENTER);                                       /* the first button has the focus */
        mg_tick(10);
        mg_refresh();
        CHECK(dd && mg_rt_find(dd, "ask") == NULL);                       /* the id finds nothing */
        CHECK(value_of("find(\"ask\")") == 0);                            /* and a script's find gives 0 */
        log_text[0] = 0;
        last = -9999;
        CHECK(mg_rt_ts_exec("call(\"sink\", get(dh, \"choice\"))"));     /* a kept handle gives 0... */
        CHECK(last == 0 && strstr(log_text, "get: no such element"));     /* ...and a line in the log */
        if (dd) mg_rt_unload(dd);
        mg_refresh();
    }

    /* pages: goto and back are attributes, and each page starts clean */
    mg_rt_set_pages(page_source, NULL);
    CHECK(mg_rt_navigate("home"));
    mg_rt_tick(0);
    CHECK(mg_rt_page() != NULL && mg_rt_find(mg_rt_page(), "go") != NULL);
    CHECK(value_of("home_var") == 1);
    tap(mg_rt_find(mg_rt_page(), "go"));
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "back") != NULL && mg_rt_find(mg_rt_page(), "go") == NULL);
    CHECK(value_of("about_var") == 2);
    CHECK(value_of("home_var") == -9999);                                 /* the old page's variable is gone */
    tap(mg_rt_find(mg_rt_page(), "back"));
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "go") != NULL);
    CHECK(value_of("home_var") == 1);
    CHECK(mg_rt_navigate("broken"));
    mg_rt_tick(0);
    CHECK(mg_rt_find(mg_rt_page(), "go") != NULL);                        /* a broken page leaves this one */
    CHECK(value_of("home_var") == 1);                                     /* with its script running again */
    mg_rt_unload(mg_rt_page());

    mg_rt_ts_deinit();
    mg_refresh();
    mg_deinit();
    CHECK(live == 0);

#if MG_RT_LANG
    test_language_table();
#endif
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    puts("all TinyScript tests passed");
    return 0;
}
