/* SPDX-License-Identifier: Apache-2.0 */
/* Compiled scripts in the runtime: a bundle with two screens and its script,
 * run from memory and from external storage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt_sc.h>
#include <mui/mui_rt_assets.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint8_t flash[16384];
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx;
    memcpy(dst, flash + addr, len);
    mui_storage_read_done();
}

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static char logged[512];
static void log_line(const char *text)
{
    if (strlen(logged) + strlen(text) + 2 < sizeof logged) { strcat(logged, text); strcat(logged, ";"); }
}

static int32_t beeps;
static mui_sc_value_t board_beep(mui_sc_vm_t *vm, const mui_sc_value_t *args, void *user)
{
    (void)vm; (void)user;
    beeps += args[0].i;
    mui_sc_value_t r = { 0 };
    return r;
}
static const mui_sc_board_t beep = { "beep", "vi", board_beep };
static const mui_sc_board_t *const boards[] = { &beep };

static const char home[] =
    "<mui><label id=\"status\">-</label><button id=\"ok\" onclick=\"on_ok\">OK</button>"
    "<column id=\"list\"></column><button id=\"go\" onclick=\"on_go\">Go</button>"
    "<button id=\"wait\" onclick=\"on_wait\">Wait</button><button id=\"grow\" onclick=\"on_grow\">Grow</button>"
    "<button id=\"next\" goto=\"other\">Next</button><button id=\"bad\" onclick=\"nothing\">Bad</button>"
    "<script type=\"muis\">// compiled into the bundle</script></mui>";
static const char other[] = "<mui><label id=\"total\">-</label><button id=\"back\" back=\"\">Back</button>"
    "<slider id=\"level\"/><label id=\"echo\">-</label><progress id=\"meter\"/>"
    "<button id=\"more\" onclick=\"on_more\">+</button></mui>";

/* real taps: a click goes on to the parents, and `event_source()` says where it started */
static const char taps[] =
    "<mui><column id=\"box\" w=\"60\" h=\"64\" onclick=\"on_box\"><button id=\"in\" w=\"60\" h=\"16\" onclick=\"on_in\">I</button>"
    "<button id=\"quiet\" w=\"60\" h=\"16\" onclick=\"on_quiet\">Q</button><label id=\"cap\" w=\"60\" h=\"16\">cap</label></column>"
    "<column id=\"outer\" x=\"64\" w=\"60\" h=\"32\" goto=\"home\"><button id=\"deep\" w=\"60\" h=\"16\" goto=\"other\">D</button></column></mui>";
static const char taps_script[] =
    "void on_in(void) { print(\"in\"); }\n"
    "void on_quiet(void) { print(\"quiet\"); event_stop(); }\n"
    "void on_box(void) { label *from = (label *)event_source(); if (from == NULL) print(\"-\"); else print(from->text); }\n";

/* a template: its handler reaches the parts of the copy that was tapped */
static const char row[] = "<mui><column w=\"60\" h=\"20\"><label id=\"title\">-</label>"
    "<button id=\"del\" onclick=\"row_del\">x</button></column></mui>";
static const char row_script[] = "void row_del(button *self) { print(title.text); Row.remove(); }\n";

static const char root[] = "int peek() { return asset_u16(asset(\"cal\"), 0); }\n"
    "int clicks = 0;\nvoid seen(void) { clicks += 1; beep(clicks); }\n";
static const char home_script[] =
    "int here = 0;\n"
    "void on_ok(button *self) { seen(); here += 1; self->text = \"Again\"; if (here > 1) status.text = \"twice\"; else status.text = \"once\"; }\n";
static const char more_script[] =\
    "int ticks = 0;\n"
    "int timer = 0;\n"
    "void tick(void) { ticks += 1; if (ticks == 3) { print(cancel(timer)); status.text = \"ticked\"; } }\n"
    "void later(void) { print(\"later\"); }\n"
    "void on_wait(void) { ticks = 0; timer = every(10, tick); after(5, later); }\n"
    "void on_grow(void) {\n"
    "  Row *r = template(\"Row\", list);\n"
    "  print(r != NULL); r.title.text = \"Row\"; print(r.title.text);\n  r->remove();\n"
    "  Row *kept = template(\"Row\", list); r = template(\"Row\", list); r = kept; print(r != NULL);\n  r.title.text = \"Kept\"; print(kept.title.text);\n"
    "  Row *top = template(\"Row\"); top.x = 7; top->y = 9; print(top.x + top.y); top.remove();\n"
    "  list->animate(\"x\", 4, 0);\n"
    "}\n"
    "void on_go(void) { print(back()); print(navigate(\"other\")); }\n";
static const char other_script[] =
    "int count = 1;\n"
    "bind echo->text = level->value > 50 ? \"high\" : \"low\";\n"
    "bind meter->value = level->value / 2 + count;\n"
    "void on_more(void) { count += 1; }\n"
    "void on_back(void) { beep(100); }\n";

static void click(const char *id)
{
    mui_obj_t *o = mui_rt_page() ? mui_rt_find(mui_rt_page(), id) : NULL;
    CHECK(o && o->cb);
    if (o && o->cb) o->cb(o, MUI_EV_CLICKED, o->user);
    mui_rt_tick(1);
}

static const char *text(const char *id)
{
    mui_obj_t *o = mui_rt_page() ? mui_rt_find(mui_rt_page(), id) : NULL;
    const char *t = "";
    int32_t n;
    if (o) mui_rt_prop_get(o, "text", &n, &t);
    return t;
}

static void tap(const char *id)
{
    mui_obj_t *o = mui_rt_page() ? mui_rt_find(mui_rt_page(), id) : NULL;
    CHECK(o);
    if (!o) return;
    mui_rect_t r = mui_obj_screen_rect(o);
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), true);
    mui_input_pointer((int16_t)(r.x + 2), (int16_t)(r.y + 2), false);
    mui_rt_tick(1);
}

static void play(const mui_bundle_t *bundle)
{
    static uint32_t memory[1024];
    mui_rt_sc_config_t config;
    memset(&config, 0, sizeof config);
    config.memory = memory;
    config.memory_size = sizeof memory;

    beeps = 0;
    logged[0] = 0;
    CHECK(mui_rt_set_bundle(bundle));
    CHECK(mui_rt_sc_start(bundle, &config) == MUI_SC_E_BOARD && !mui_rt_sc_vm());  /* the firmware lacks `beep` */
    config.boards = boards;
    config.board_count = 1;
    CHECK(mui_rt_sc_start(bundle, &config) == MUI_SC_OK && mui_rt_sc_vm());
    mui_sc_value_t got = { 0 };
    CHECK(mui_rt_asset_verify(mui_rt_asset("cal")));       /* the engine gave the bundle */
    CHECK(mui_sc_call(mui_rt_sc_vm(), "peek", "i", NULL, &got) == MUI_SC_OK && got.i == 0x1234);

    CHECK(mui_rt_navigate("home"));
    mui_rt_tick(1);
    click("ok");
    CHECK(!strcmp(text("status"), "once") && beeps == 1);
    click("ok");
    CHECK(!strcmp(text("status"), "twice") && beeps == 3);
    click("bad");                                           /* logged, and nothing else */
    CHECK(strstr(logged, "nothing: no such function"));
    click("next");
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "total"));
    click("back");
    click("ok");                                            /* the screen starts again, the root doesn't */
    CHECK(!strcmp(text("status"), "once") && beeps == 6);

    logged[0] = 0;
    click("grow");
    CHECK(!strcmp(logged, "1;Row;1;Kept;16;") || (printf("%s\n", logged), 0));
    mui_obj_t *list = mui_rt_find(mui_rt_page(), "list");
    mui_obj_t *first = list ? list->child : NULL, *del = mui_rt_part(first, "del");
    CHECK(first && first->next && del && del->cb);
    logged[0] = 0;
    if (del && del->cb) del->cb(del, MUI_EV_CLICKED, del->user);      /* the copy's own button */
    mui_rt_tick(1);
    CHECK(!strcmp(logged, "Kept;") || (printf("%s\n", logged), 0));
    CHECK(list && list->child && !list->child->next);          /* one of two is left */

    logged[0] = 0;
    click("wait");
    for (int i = 0; i < 60; i++) mui_rt_tick(1);
    CHECK(!strcmp(logged, "later;1;") || (printf("%s\n", logged), 0));
    CHECK(!strcmp(text("status"), "ticked"));

    logged[0] = 0;
    click("go");
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "total"));
    CHECK(strstr(logged, ";1;") && !strstr(logged, "no such"));

    int32_t n = 0;
    const char *s;
    mui_obj_t *level = mui_rt_find(mui_rt_page(), "level"), *meter = mui_rt_find(mui_rt_page(), "meter");
    CHECK(level && meter);
    mui_rt_tick(1);
    mui_rt_prop_get(meter, "value", &n, &s);
    CHECK(!strcmp(text("echo"), "low") && n == 1);
    mui_rt_prop_set_num(level, "value", 80);
    mui_rt_changed(level);                                 /* as the runtime says when the user drags it */
    mui_rt_tick(1);
    mui_rt_prop_get(meter, "value", &n, &s);
    CHECK(!strcmp(text("echo"), "high") && n == 41);
    click("more");
    mui_rt_prop_get(meter, "value", &n, &s);
    CHECK(n == 42);

    /* a binding doesn't make an element that only shows something block touches */
    CHECK(!meter->cb);

#if MUI_USE_TOUCH_EXTRAS
    CHECK(mui_rt_navigate("taps"));
    mui_rt_tick(1);
    mui_refresh();
    logged[0] = 0;
    tap("in");
    CHECK(!strcmp(logged, "in;I;") || (printf("%s\n", logged), 0));
    logged[0] = 0;
    tap("quiet");
    CHECK(!strcmp(logged, "quiet;") || (printf("%s\n", logged), 0));
    logged[0] = 0;
    tap("cap");
    CHECK(!strcmp(logged, "cap;") || (printf("%s\n", logged), 0));
    tap("deep");                        /* the button's page, not its column's */
    CHECK(mui_rt_page() && mui_rt_find(mui_rt_page(), "total"));
#endif

    mui_rt_unload(mui_rt_page());
    mui_rt_sc_stop();
    CHECK(!mui_rt_sc_vm());
}

int main(void)
{
    mui_display_t d = { 0 };
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    CHECK(mui_init(&d));
    static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_column,
        &mui_rt_tag_slider, &mui_rt_tag_progress };
    mui_rt_register(tags, 6);
    mui_rt_set_log(log_line);

    static const mui_sc_element_t elements[] = {
        { "status", "label", 1 }, { "ok", "button", 1 }, { "next", "button", 1 }, { "bad", "button", 1 },
        { "total", "label", 2 }, { "back", "button", 2 },
        { "level", "slider", 2 }, { "echo", "label", 2 }, { "meter", "progress", 2 }, { "more", "button", 2 },
        { "list", "column", 1 }, { "go", "button", 1 }, { "wait", "button", 1 }, { "grow", "button", 1 },
        { "box", "column", 3 }, { "in", "button", 3 }, { "quiet", "button", 3 }, { "cap", "label", 3 },
        { "outer", "column", 3 }, { "deep", "button", 3 },
    };
    const mui_sc_source_t units[] = {
        { "global", root, sizeof root - 1, 1, 0, NULL },
        { "home", home_script, sizeof home_script - 1, 1, 1, "home" },
        { "other", other_script, sizeof other_script - 1, 1, 2, "other" },
        { "more", more_script, sizeof more_script - 1, 1, 1, "home" },
        { "taps", taps_script, sizeof taps_script - 1, 1, 3, "taps" },
        { "Row", row_script, sizeof row_script - 1, 1, 0, NULL, "Row" },
    };
    static const char decl[] = "board void beep(int times);";
    static const uint8_t cal[] = { 0x34, 0x12 };
    const mui_sc_source_t board = { "board", decl, sizeof decl - 1, 1, 0, NULL };
    mui_sc_input_t in = { 0 };
    in.units = units;
    in.unit_count = 6;
    static const mui_sc_element_t parts[] = { { "title", "label", 0 }, { "del", "button", 0 } };
    static const mui_sc_template_t templates[] = { { "Row", "column", parts, 2 } };
    in.templates = templates;
    in.template_count = 1;
    in.board = &board;
    in.elements = elements;
    in.element_count = sizeof elements / sizeof elements[0];
    mui_sc_result_t r;
    CHECK(mui_sc_compile(&in, &r));
    for (size_t i = 0; i < r.diag_count; i++) printf("%d:%d %s\n", r.diags[i].line, r.diags[i].column, r.diags[i].message);
    if (!r.image) return 1;

    uint8_t *screens[3];
    uint32_t sizes[3];
    char why[96];
    CHECK(mui_bundle_compile_screen(home, sizeof home - 1, &screens[0], &sizes[0], why));
    CHECK(mui_bundle_compile_screen(other, sizeof other - 1, &screens[1], &sizes[1], why));
    CHECK(mui_bundle_compile_screen(taps, sizeof taps - 1, &screens[2], &sizes[2], why));

    uint8_t *row_screen;
    uint32_t row_size;
    CHECK(mui_bundle_compile_screen(row, sizeof row - 1, &row_screen, &row_size, why));
    mui_bundle_item_t items[] = {
        { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, screens[0], sizes[0], 1 },
        { "other", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, screens[1], sizes[1], 2 },
        { "taps", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, screens[2], sizes[2], 3 },
        { "main", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS },
        { "cal", MUI_BUNDLE_DATA, MUI_SECTION_DATA, cal, sizeof cal, 0 },
        { "@1", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS }, { "@2", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS },
        { "@3", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS },
        { "Row", MUI_BUNDLE_TEMPLATE, MUI_SECTION_SCREENS, row_screen, row_size, 0 },
    };
    /* the image in parts: "main" is the first, and each screen's is its own entry */
    for (unsigned i = 0; i < 4; i++) {
        mui_bundle_item_t *it = &items[i ? 4 + i : 3];
        const uint8_t *part = NULL;
        uint32_t len = 0;
        CHECK(mui_sc_part(r.image, r.size, i, &part, &len));
        it->data = part;
        it->size = len;
    }
    const uint8_t *none;
    uint32_t len;
    CHECK(!mui_sc_part(r.image, r.size, 9, &none, &len));
    mui_bundle_image_t img;
    CHECK(mui_bundle_write(items, 9, NULL, &img) && img.file_size <= sizeof flash);
    mui_sc_result_free(&r);
    if (!img.file || img.file_size > sizeof flash) return 1;
    memcpy(flash, img.file, img.file_size);
    for (int i = 0; i < 3; i++) free(screens[i]);
    free(row_screen);

    static mui_bundle_t memory_bundle, external_bundle;
    static uint32_t mapped[4096];                           /* aligned, as flash is */
    memcpy(mapped, img.file, img.file_size);
    mui_asset_t file = MUI_ASSET_MEM((const uint8_t *)mapped);
    CHECK(mui_bundle_open(&memory_bundle, &file));
    CHECK(mui_bundle_screen(&memory_bundle, "other") == 2 && mui_bundle_screen(&memory_bundle, "absent") == 0);
    play(&memory_bundle);

    static const mui_storage_t storage = { read_async, NULL, NULL, NULL, 0 };
    CHECK(mui_storage_init(&storage, NULL, 512));
    mui_asset_t external = MUI_ASSET_EXT(0);
    CHECK(mui_bundle_open(&external_bundle, &external));
    play(&external_bundle);

    mui_bundle_free(&img);
    printf(failures ? "rt_sc: %d failures\n" : "rt_sc: all passed\n", failures);
    return failures != 0;
}
