#define _CRT_SECURE_NO_WARNINGS
/* Runs every example of docs/RUNTIME_EXAMPLES.md: loads the document from
 * examples/runtime/snippets, sends it input, and checks what a user would see.
 * The page shows the same files, and the test `examples_doc` keeps them equal. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mgui/mg_rt_ts.h>

extern const uint8_t test_font[];
static const mg_font_t font_mem = MG_FONT_MEM(test_font);

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void flush(void *c, const mg_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    mg_display_flush_done();
}

static const mg_rt_tag_t *const tags[] = {
    &mg_rt_tag_mgui, &mg_rt_tag_panel, &mg_rt_tag_label, &mg_rt_tag_button, &mg_rt_tag_toggle,
    &mg_rt_tag_slider, &mg_rt_tag_progress, &mg_rt_tag_column,
};

/* ---------------------------------------------------------------- the firmware */

static const char *store_key[4];
static int32_t store_val[4];
static int store_used;
static char store_names[4][16];
static bool store_get(const char *key, int32_t *v)
{
    for (int i = 0; i < store_used; i++) if (!strcmp(store_key[i], key)) { *v = store_val[i]; return true; }
    return false;
}
static bool store_set(const char *key, int32_t v)
{
    for (int i = 0; i < store_used; i++) if (!strcmp(store_key[i], key)) { store_val[i] = v; return true; }
    if (store_used == 4) return false;
    snprintf(store_names[store_used], sizeof store_names[0], "%s", key);
    store_key[store_used] = store_names[store_used];
    store_val[store_used++] = v;
    return true;
}
static const mg_rt_ts_store_t store = { store_get, store_set };

static int32_t backlight_level = 50;
static int32_t backlight(const char *arg)
{
    int32_t before = backlight_level;
    backlight_level = atoi(arg);
    return before;
}
static const mg_rt_native_t native_backlight = { "backlight", backlight };

static char log_text[256];
static void on_log(const char *text)
{
    if (strlen(log_text) + strlen(text) + 2 < sizeof log_text) { strcat(log_text, text); strcat(log_text, ";"); }
}

/* ------------------------------------------------------------------- the pages */

static char page_text[4096];
static const char *pages(const char *name, size_t *len, void *user)
{
    char path[512];
    FILE *f;
    (void)user;
    snprintf(path, sizeof path, "%s/examples/runtime/snippets/%s.xml", MGUI_ROOT, name);
    f = fopen(path, "rb");
    if (!f) return NULL;
    *len = fread(page_text, 1, sizeof page_text - 1, f);
    fclose(f);
    page_text[*len] = 0;
    return page_text;
}

/* Starts an example as the current page, with an empty store and no log */
static mg_rt_doc_t *start(const char *name)
{
    store_used = 0;
    log_text[0] = 0;
    CHECK(mg_rt_navigate(name));
    mg_rt_tick(0);
    CHECK(mg_rt_page() != NULL);
    return mg_rt_page();
}

static mg_obj_t *el(const char *id) { return mg_rt_find(mg_rt_page(), id); }

static void tap(mg_obj_t *o)
{
    mg_rect_t r = mg_obj_screen_rect(o);
    mg_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mg_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
}

static bool label_is(const char *id, const char *text)
{
    mg_obj_t *o = el(id);
    return o && !strcmp(mg_label_text(o), text);
}

/* A number that a script reads, through `call` */
static int32_t sunk;
static int32_t sink(const char *arg) { sunk = atoi(arg); return 0; }
static const mg_rt_native_t native_sink = { "sink", sink };
static const mg_rt_native_t *const natives2[] = { &native_backlight, &native_sink };
static int value_of(const char *expr)
{
    char src[96];
    snprintf(src, sizeof src, "call(\"sink\", %s)", expr);
    sunk = -9999;
    if (!mg_rt_ts_exec(src)) return -9999;
    return sunk;
}

/* ----------------------------------------------------------------- the examples */

static void example_label_button(void)
{
    start("label-button");
    CHECK(label_is("status", "Ready"));
    tap(el("go"));
    CHECK(label_is("status", "Started"));
    CHECK(value_of("get(find(\"go\"), \"enabled\")") == 0);               /* the button turned itself off */
}

static void example_store_counter(void)
{
    start("store-counter");
    CHECK(label_is("shown", "1"));
    tap(el("next"));                                                      /* goto the other page */
    mg_rt_tick(0);
    CHECK(el("shown") == NULL && el("return") != NULL);
    tap(el("return"));                                                    /* back */
    mg_rt_tick(0);
    CHECK(label_is("shown", "2"));                                        /* the store kept the count */
}

static void example_slider_bind(void)
{
    mg_obj_t *level;
    mg_rect_t r;
    start("slider-bind");
    level = el("level");
    CHECK(level != NULL);
    r = mg_obj_screen_rect(level);
    mg_input_pointer((int16_t)(r.x + r.w * 3 / 4), (int16_t)(r.y + r.h / 2), true);
    mg_input_pointer((int16_t)(r.x + r.w * 3 / 4), (int16_t)(r.y + r.h / 2), false);
    mg_rt_tick(0);
    CHECK(mg_slider_value(level) > 60);
    CHECK(value_of("get(find(\"bar\"), \"value\")") == mg_slider_value(level));
    {
        char want[16];
        snprintf(want, sizeof want, "%d", (int)mg_slider_value(level));
        CHECK(label_is("percent", want));
    }
}

static void example_timers(void)
{
    start("timers");
    mg_rt_tick(1000);
    CHECK(label_is("clock", "1"));
    mg_rt_tick(1000);
    mg_rt_tick(1000);
    CHECK(label_is("clock", "3"));
    CHECK(label_is("note", ""));
    mg_rt_tick(500);                                                      /* 3,500 ms: after() fired */
    CHECK(label_is("note", "Done"));
    CHECK(label_is("clock", "3"));
}

static void example_rows(void)
{
    start("rows");
    tap(el("add"));
    tap(el("add"));
    mg_rt_tick(0);
    CHECK(el("r1") != NULL && el("r2") != NULL);
    mg_refresh();
    tap(el("r1"));
    mg_refresh();
    CHECK(el("r1") == NULL && el("r2") != NULL);
}

static void example_on_handlers(void)
{
    start("on-handlers");
    tap(el("a"));
    CHECK(label_is("out", "1"));
    tap(el("a"));
    CHECK(label_is("out", "2"));
    tap(el("b"));
    CHECK(label_is("out", "B"));
}

static void example_toggle_details(void)
{
    start("toggle-details");
    CHECK(el("details")->flags & MG_F_HIDDEN);
    tap(el("sw"));
    CHECK(!(el("details")->flags & MG_F_HIDDEN));
    tap(el("sw"));
    CHECK(el("details")->flags & MG_F_HIDDEN);
}

static void example_animate_pages(void)
{
    start("animate-pages");
    CHECK(el("box")->rect.x == 10);
    tap(el("slide"));
    mg_tick(150);
    CHECK(el("box")->rect.x > 10 && el("box")->rect.x < 100);            /* on its way */
    mg_tick(200);
    CHECK(el("box")->rect.x == 100);
    tap(el("next"));
    mg_rt_tick(0);
    CHECK(el("box") == NULL && el("return") != NULL);                     /* the other page */
    tap(el("return"));
    mg_rt_tick(0);
    CHECK(el("box") != NULL && el("box")->rect.x == 10);                  /* a page starts again */
}

static void example_call_native(void)
{
    start("call-native");
    backlight_level = 50;
    tap(el("apply"));
    CHECK(backlight_level == 80);                                         /* the slider's value went to C */
    CHECK(label_is("was", "50"));                                         /* and the old level came back */
}

static void example_arrays_loops(void)
{
    start("arrays-loops");
    CHECK(label_is("sum", "60"));
    CHECK(label_is("verdict", "high"));
}

static void example_errors(void)
{
    start("errors");
    log_text[0] = 0;
    tap(el("ok"));
    CHECK(label_is("status", "no such element"));                         /* find() gave 0, and the script tested it */
    CHECK(strstr(log_text, "set: no such element or property"));          /* set() on 0 logs, and the script goes on */
    CHECK(strstr(log_text, "unknown"));                                   /* an unknown name stops the handler */
    CHECK(!label_is("status", "never runs either"));
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    static char memory[8 * 1024];
    mg_display_t d = { 0 };

    d.width = 160; d.height = 120; d.band_lines = 16; d.flush = flush;
    CHECK(mg_init(&d));
    mg_style()->font = &font_mem;
    mg_rt_register(tags, sizeof tags / sizeof tags[0]);
    mg_rt_set_natives(natives2, 2);
    mg_rt_set_log(on_log);
    mg_rt_set_pages(pages, NULL);
    CHECK(mg_rt_ts_init(memory, sizeof memory));
    mg_rt_ts_set_store(&store);

    example_label_button();
    example_store_counter();
    example_slider_bind();
    example_timers();
    example_rows();
    example_on_handlers();
    example_toggle_details();
    example_animate_pages();
    example_call_native();
    example_arrays_loops();
    example_errors();

    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    puts("all example tests passed");
    return 0;
}
