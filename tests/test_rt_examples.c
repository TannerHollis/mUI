/* SPDX-License-Identifier: Apache-2.0 */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
/* Runs every example of docs/RUNTIME_EXAMPLES.md: compiles the screen from
 * examples/runtime/snippets, sends it input, and checks what a user would see.
 * The page shows the same files, and the test `examples_doc` keeps them equal. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt_sc.h>

#include "../examples/runtime/bundle.h"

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
    &mui_rt_tag_mui, &mui_rt_tag_dialog, &mui_rt_tag_listbox, &mui_rt_tag_chart, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_toggle,
    &mui_rt_tag_slider, &mui_rt_tag_progress, &mui_rt_tag_column,
};

/* ---------------------------------------------------------------- the firmware */

static uint32_t saved_key[4], saved_value[4];
static int saved;
static bool load(uint32_t key, void *data, uint32_t size, void *user)
{
    (void)user;
    for (int i = 0; i < saved; i++)
        if (saved_key[i] == key && size <= 4) { memcpy(data, &saved_value[i], size); return true; }
    return false;
}
static void save(uint32_t key, const void *data, uint32_t size, void *user)
{
    (void)user;
    int i = 0;
    while (i < saved && saved_key[i] != key) i++;
    if (i == 4 || size > 4) return;
    saved_key[i] = key;
    saved_value[i] = 0;
    memcpy(&saved_value[i], data, size);
    if (i == saved) saved++;
}

static int32_t backlight_level = 50;
static mui_sc_value_t backlight(mui_sc_vm_t *vm, const mui_sc_value_t *args, void *user)
{
    (void)vm; (void)user;
    mui_sc_value_t before = { backlight_level };
    backlight_level = args[0].i;
    return before;
}
static const mui_sc_board_t backlight_board = { "backlight", "ii", backlight };
static const mui_sc_board_t *const boards[] = { &backlight_board };

static char log_text[256];
static void on_log(const char *text)
{
    if (strlen(log_text) + strlen(text) + 2 < sizeof log_text) { strcat(log_text, text); strcat(log_text, ";"); }
}

/* ------------------------------------------------------------------- the pages */

/* Starts an example as the current page, with nothing saved and no log. `next`
 * is the other page that it goes to, or NULL. */
static void start(const char *name, const char *next)
{
    static uint8_t *file;
    static mui_bundle_t bundle;
    static uint32_t memory[2048];
    static const char *const templates[] = { "row" }, *const names[] = { "Row" };
    const bool rows = !strcmp(name, "rows");
    const char *screens[2] = { name, next };
    char dir[512];
    uint32_t size = 0;

    if (mui_rt_page()) mui_rt_unload(mui_rt_page());
    mui_rt_sc_stop();
    free(file);
    saved = 0;
    log_text[0] = 0;
    snprintf(dir, sizeof dir, "%s/examples/runtime/snippets", MUI_ROOT);
    file = example_bundle(dir, screens, next ? 2 : 1, templates, names, rows ? 1 : 0,
                          !strcmp(name, "call-native") ? "board int backlight(int percent);" : NULL, &size);
    CHECK(file != NULL);
    if (!file) exit(1);
    const mui_asset_t asset = MUI_ASSET_MEM(file);
    CHECK(mui_bundle_open(&bundle, &asset) && mui_rt_set_bundle(&bundle));
    mui_rt_sc_config_t config;
    memset(&config, 0, sizeof config);
    config.memory = memory;
    config.memory_size = sizeof memory;
    config.boards = boards;
    config.board_count = 1;
    config.load = load;
    config.save = save;
    CHECK(mui_rt_sc_start(&bundle, &config) == MUI_SC_OK);
    CHECK(mui_rt_navigate(name));
    mui_rt_tick(0);
    CHECK(mui_rt_page() != NULL);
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

/* ----------------------------------------------------------------- the examples */

static void example_label_button(void)
{
    start("label-button", NULL);
    CHECK(label_is("status", "Ready"));
    tap(el("status")->next);                                              /* the button has no id */
    CHECK(label_is("status", "Started"));
    CHECK(el("status")->next->flags & MUI_F_DISABLED);                                  /* the button turned itself off */
}

static void example_store_counter(void)
{
    start("store-counter", "store-counter-other");
    tap(el("count"));
    mui_rt_tick(0);
    CHECK(mui_progress_value(el("shown")) == 10 && saved == 1);
    tap(el("next"));                                                      /* goto the other page */
    mui_rt_tick(0);
    CHECK(el("shown") == NULL && el("return") != NULL);
    tap(el("return"));                                                    /* back */
    mui_rt_tick(0);
    CHECK(mui_progress_value(el("shown")) == 10);                         /* the count was saved */
}

static void example_slider_bind(void)
{
    mui_obj_t *level;
    mui_rect_t r;
    start("slider-bind", NULL);
    level = el("level");
    CHECK(level != NULL);
    r = mui_obj_screen_rect(level);
    mui_input_pointer((int16_t)(r.x + r.w * 3 / 4), (int16_t)(r.y + r.h / 2), true);
    mui_input_pointer((int16_t)(r.x + r.w * 3 / 4), (int16_t)(r.y + r.h / 2), false);
    mui_rt_tick(0);
    CHECK(mui_slider_value(level) > 60);
    CHECK(mui_progress_value(el("bar")) == mui_slider_value(level));
    {
        char want[16];
        snprintf(want, sizeof want, "%d", (int)mui_slider_value(level));
        CHECK(label_is("percent", want));
    }
}

static void example_timers(void)
{
    start("timers", NULL);
    tap(el("start"));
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
    start("rows", NULL);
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
}

static void example_toggle_details(void)
{
    start("toggle-details", NULL);
    CHECK(el("details")->flags & MUI_F_HIDDEN);
    tap(el("sw"));
    CHECK(!(el("details")->flags & MUI_F_HIDDEN));
    tap(el("sw"));
    CHECK(el("details")->flags & MUI_F_HIDDEN);
}

static void example_animate_pages(void)
{
    start("animate-pages", "animate-pages-next");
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
    start("call-native", NULL);
    backlight_level = 50;
    tap(el("apply"));
    CHECK(backlight_level == 80);                                         /* the slider's value went to C */
    CHECK(label_is("was", "50"));                                         /* and the old level came back */
}

static void example_arrays_loops(void)
{
    start("arrays-loops", NULL);
    tap(el("run"));
    CHECK(label_is("sum", "60"));
    CHECK(label_is("verdict", "high"));
}

static void example_open_close(void)
{
    start("open-close", "open-close-next");
    CHECK(label_is("note", "Visit 1, left 0"));                          /* `on_open` ran */
    tap(el("note")->next);                                                /* a button with no id */
    mui_rt_tick(0);
    tap(el("return"));
    mui_rt_tick(0);
    CHECK(label_is("note", "Visit 2, left 1"));                          /* and `on_close` */
}

static void example_attach(void)
{
    start("attach", NULL);
    tap(el("a"));
    tap(el("a"));
    CHECK(label_is("out", "2"));
    tap(el("stop"));
    tap(el("a"));
    CHECK(label_is("out", "2"));                                          /* detached */
    CHECK(mui_slider_value(el("level")) == 32);                           /* set by a built name */
}

static void example_lists(void)
{
    start("lists", NULL);
    tap(el("load"));
    tap(el("load"));                                                      /* the rows are replaced */
    CHECK(mui_listbox_selected(el("pumps")) == 2);
    CHECK(label_is("out", "70"));
    CHECK(mui_focused() == el("pumps"));
}

static void example_dialog_choice(void)
{
    start("dialog-choice", NULL);
    CHECK(label_is("seen", "-1"));                                        /* before an answer */
    mui_obj_t *who = el("out")->next;
    tap(el("ask")->child->next->next);                                    /* "Yes", after the title and "No" */
    mui_rt_tick(0);
    CHECK(label_is("out", "1"));
    tap(who);
    CHECK(label_is("out", "no id"));                                       /* event_source() was NULL */
}

static void example_errors(void)
{
    start("errors", NULL);
    log_text[0] = 0;
    tap(el("ok"));
    CHECK(label_is("status", "no such element"));                         /* find() gave 0, and the script tested it */
    CHECK(strstr(log_text, "on_ok"));                                     /* why the handler stopped */
    CHECK(!label_is("status", "never runs either"));
}

/* `muis` is the only script language: a build refuses any other <script> */
static void example_script_type(void)
{
    static const char *const bad[] = { "<mui><script>x</script></mui>",
        "<mui><script type=\"lua\">x</script></mui>" };
    for (int i = 0; i < 2; i++) {
        uint8_t *screen = NULL;
        uint32_t size = 0;
        char why[96];
        CHECK(!mui_bundle_compile_screen(bad[i], strlen(bad[i]), &screen, &size, why));
        CHECK(strstr(why, "<script> needs type=\"muis\"") != NULL);
        free(screen);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    mui_display_t d = { 0 };

    d.width = 160; d.height = 120; d.band_lines = 16; d.flush = flush;
    CHECK(mui_init(&d));
    mui_style()->font = &font_mem;
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_set_log(on_log);

    example_label_button();
    example_store_counter();
    example_slider_bind();
    example_timers();
    example_rows();
    example_toggle_details();
    example_animate_pages();
    example_call_native();
    example_arrays_loops();
    example_errors();
    example_dialog_choice();
    example_lists();
    example_attach();
    example_open_close();
    example_script_type();

    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    puts("all example tests passed");
    return 0;
}
