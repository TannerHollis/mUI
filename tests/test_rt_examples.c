#define _CRT_SECURE_NO_WARNINGS
/* Runs every example of docs/RUNTIME_EXAMPLES.md: compiles the screen from
 * examples/runtime/snippets, sends it input, and checks what a user would see.
 * The page shows the same files, and the test `examples_doc` keeps them equal. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>
#include <mui/mui_rt_ts.h>

extern const uint8_t test_font[];
static const mui_font_t font_mem = MUI_FONT_MEM(test_font);

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    mui_display_flush_done();
}

static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_toggle,
    &mui_rt_tag_slider, &mui_rt_tag_progress, &mui_rt_tag_column,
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
static const mui_rt_ts_store_t store = { store_get, store_set };

static int32_t backlight_level = 50;
static int32_t backlight(const char *arg)
{
    int32_t before = backlight_level;
    backlight_level = atoi(arg);
    return before;
}
static const mui_rt_native_t native_backlight = { "backlight", backlight };

static char log_text[256];
static void on_log(const char *text)
{
    if (strlen(log_text) + strlen(text) + 2 < sizeof log_text) { strcat(log_text, text); strcat(log_text, ";"); }
}

/* ------------------------------------------------------------------- the pages */

static const void *pages(const char *name, size_t *len, void *user)
{
    static char text[4096];
    static uint8_t *screen;             /* valid until the next page */
    char path[512], why[96];
    uint32_t size = 0;
    FILE *f;
    (void)user;
    snprintf(path, sizeof path, "%s/examples/runtime/snippets/%s.screen", MUI_ROOT, name);
    f = fopen(path, "rb");
    if (!f) return NULL;
    size_t n = fread(text, 1, sizeof text, f);
    fclose(f);
    free(screen);
    screen = NULL;
    if (!mui_bundle_compile_screen(text, n, &screen, &size, why)) { printf("%s: %s\n", path, why); return NULL; }
    *len = size;
    return screen;
}

/* Starts an example as the current page, with an empty store and no log */
static mui_rt_doc_t *start(const char *name)
{
    store_used = 0;
    log_text[0] = 0;
    CHECK(mui_rt_navigate(name));
    mui_rt_tick(0);
    CHECK(mui_rt_page() != NULL);
    return mui_rt_page();
}

static mui_obj_t *el(const char *id) { return mui_rt_find(mui_rt_page(), id); }

static void tap(mui_obj_t *o)
{
    mui_rect_t r = mui_obj_screen_rect(o);
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
}

static bool label_is(const char *id, const char *text)
{
    mui_obj_t *o = el(id);
    return o && !strcmp(mui_label_text(o), text);
}

/* A number that a script reads, through `call` */
static int32_t sunk;
static int32_t sink(const char *arg) { sunk = atoi(arg); return 0; }
static const mui_rt_native_t native_sink = { "sink", sink };
static const mui_rt_native_t *const natives2[] = { &native_backlight, &native_sink };
static int value_of(const char *expr)
{
    char src[96];
    snprintf(src, sizeof src, "call(\"sink\", %s)", expr);
    sunk = -9999;
    if (!mui_rt_ts_exec(src)) return -9999;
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
    mui_rt_tick(0);
    CHECK(el("shown") == NULL && el("return") != NULL);
    tap(el("return"));                                                    /* back */
    mui_rt_tick(0);
    CHECK(label_is("shown", "2"));                                        /* the store kept the count */
}

static void example_slider_bind(void)
{
    mui_obj_t *level;
    mui_rect_t r;
    start("slider-bind");
    level = el("level");
    CHECK(level != NULL);
    r = mui_obj_screen_rect(level);
    mui_input_pointer((int16_t)(r.x + r.w * 3 / 4), (int16_t)(r.y + r.h / 2), true);
    mui_input_pointer((int16_t)(r.x + r.w * 3 / 4), (int16_t)(r.y + r.h / 2), false);
    mui_rt_tick(0);
    CHECK(mui_slider_value(level) > 60);
    CHECK(value_of("get(find(\"bar\"), \"value\")") == mui_slider_value(level));
    {
        char want[16];
        snprintf(want, sizeof want, "%d", (int)mui_slider_value(level));
        CHECK(label_is("percent", want));
    }
}

static void example_timers(void)
{
    start("timers");
    mui_rt_tick(1000);
    CHECK(label_is("clock", "1"));
    mui_rt_tick(1000);
    mui_rt_tick(1000);
    CHECK(label_is("clock", "3"));
    CHECK(label_is("note", ""));
    mui_rt_tick(500);                                                     /* 3,500 ms: after() fired */
    CHECK(label_is("note", "Done"));
    CHECK(label_is("clock", "3"));
}

static void example_rows(void)
{
    size_t len;
    static uint8_t row[512];
    const void *data = pages("row", &len, NULL);
    CHECK(data && len <= sizeof row);
    if (!data || len > sizeof row) return;
    memcpy(row, data, len);                     /* `pages()` reuses its buffer */
    static mui_rt_template_t templates[] = { { "Row", row, 0 } };
    templates[0].size = (uint32_t)len;
    mui_rt_set_templates(templates, 1);

    start("rows");
    tap(el("add"));
    tap(el("add"));
    mui_rt_tick(0);
    mui_obj_t *list = el("list"), *first = list ? list->child : NULL;
    CHECK(first && first->next && !strcmp(mui_button_text(first->next), "Row 2 (tap to delete)"));
    if (!first || !first->next) return;
    mui_refresh();
    tap(first);
    mui_refresh();
    CHECK(list->child && !list->child->next && !strcmp(mui_button_text(list->child), "Row 2 (tap to delete)"));
    mui_rt_set_templates(NULL, 0);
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
    CHECK(el("details")->flags & MUI_F_HIDDEN);
    tap(el("sw"));
    CHECK(!(el("details")->flags & MUI_F_HIDDEN));
    tap(el("sw"));
    CHECK(el("details")->flags & MUI_F_HIDDEN);
}

static void example_animate_pages(void)
{
    start("animate-pages");
    CHECK(el("box")->rect.x == 10);
    tap(el("slide"));
    mui_tick(150);
    CHECK(el("box")->rect.x > 10 && el("box")->rect.x < 100);            /* on its way */
    mui_tick(200);
    CHECK(el("box")->rect.x == 100);
    tap(el("next"));
    mui_rt_tick(0);
    CHECK(el("box") == NULL && el("return") != NULL);                     /* the other page */
    tap(el("return"));
    mui_rt_tick(0);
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
    mui_display_t d = { 0 };

    d.width = 160; d.height = 120; d.band_lines = 16; d.flush = flush;
    CHECK(mui_init(&d));
    mui_style()->font = &font_mem;
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_set_natives(natives2, 2);
    mui_rt_set_log(on_log);
    mui_rt_set_pages(pages, NULL);
    CHECK(mui_rt_ts_init(memory, sizeof memory));
    mui_rt_ts_set_store(&store);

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
