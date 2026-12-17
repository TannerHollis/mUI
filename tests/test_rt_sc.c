/* Compiled scripts in the runtime: a bundle with two screens and its script,
 * run from memory and from external storage. */
#include <stdio.h>
#include <string.h>

#include <mgui/mg_rt_sc.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint8_t flash[16384];
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx;
    memcpy(dst, flash + addr, len);
    mg_storage_read_done();
}

static void flush(void *ctx, const mg_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mg_display_flush_done();
}

static char logged[512];
static void log_line(const char *text)
{
    if (strlen(logged) + strlen(text) + 2 < sizeof logged) { strcat(logged, text); strcat(logged, ";"); }
}

static int32_t beeps;
static mg_sc_value_t board_beep(mg_sc_vm_t *vm, const mg_sc_value_t *args, void *user)
{
    (void)vm; (void)user;
    beeps += args[0].i;
    mg_sc_value_t r = { 0 };
    return r;
}
static const mg_sc_board_t beep = { "beep", "vi", board_beep };
static const mg_sc_board_t *const boards[] = { &beep };

static const char home[] =
    "<mgui><label id=\"status\">-</label><button id=\"ok\" onclick=\"on_ok\">OK</button>"
    "<column id=\"list\"></column><button id=\"go\" onclick=\"on_go\">Go</button>"
    "<button id=\"wait\" onclick=\"on_wait\">Wait</button><button id=\"grow\" onclick=\"on_grow\">Grow</button>"
    "<button id=\"next\" goto=\"other\">Next</button><button id=\"bad\" onclick=\"nothing\">Bad</button>"
    "<script type=\"mgs\">// compiled into the bundle</script></mgui>";
static const char other[] = "<mgui><label id=\"total\">-</label><button id=\"back\" back=\"\">Back</button>"
    "<slider id=\"level\"/><label id=\"echo\">-</label><progress id=\"meter\"/>"
    "<button id=\"more\" onclick=\"on_more\">+</button></mgui>";

static const char root[] = "int clicks = 0;\nvoid seen(void) { clicks += 1; beep(clicks); }\n";
static const char home_script[] =
    "int here = 0;\n"
    "void on_ok(button *self) { seen(); here += 1; self->text = \"Again\"; if (here > 1) status.text = \"twice\"; else status.text = \"once\"; }\n";
static const char more_script[] =\
    "int ticks = 0;\n"
    "int timer = 0;\n"
    "void tick(void) { ticks += 1; if (ticks == 3) { print(cancel(timer)); status.text = \"ticked\"; } }\n"
    "void later(void) { print(\"later\"); }\n"
    "void on_wait(void) { ticks = 0; timer = every(10, tick); after(5, later); }\n"
    "void on_row(button *self) { print(self.text); self->remove(); print(find(\"row\") == NULL); }\n"
    "void on_grow(void) {\n"
    "  print(find(\"row\") == NULL);\n"
    "  print(list->append(\"<button id='row' onclick='on_row'>R</button>\"));\n"
    "  print(find(\"row\") != NULL);\n"
    "  find(\"row\").text = \"Row\";\n"
    "  print((label *)find(\"row\") != NULL);\n"
    "  print((slider *)find(\"row\") == NULL);\n"
    "  print(list->append(\"<nonsense\"));\n"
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
    mg_obj_t *o = mg_rt_page() ? mg_rt_find(mg_rt_page(), id) : NULL;
    CHECK(o && o->cb);
    if (o && o->cb) o->cb(o, MG_EV_CLICKED, o->user);
    mg_rt_tick(1);
}

static const char *text(const char *id)
{
    mg_obj_t *o = mg_rt_page() ? mg_rt_find(mg_rt_page(), id) : NULL;
    const char *t = "";
    int32_t n;
    if (o) mg_rt_prop_get(o, "text", &n, &t);
    return t;
}

static void play(const mg_bundle_t *bundle)
{
    static uint32_t memory[1024];
    mg_rt_sc_config_t config;
    memset(&config, 0, sizeof config);
    config.memory = memory;
    config.memory_size = sizeof memory;

    beeps = 0;
    logged[0] = 0;
    CHECK(mg_rt_set_bundle(bundle));
    CHECK(mg_rt_sc_start(bundle, &config) == MG_SC_E_BOARD && !mg_rt_sc_vm());     /* the firmware lacks `beep` */
    config.boards = boards;
    config.board_count = 1;
    CHECK(mg_rt_sc_start(bundle, &config) == MG_SC_OK && mg_rt_sc_vm());

    CHECK(mg_rt_navigate("home"));
    mg_rt_tick(1);
    click("ok");
    CHECK(!strcmp(text("status"), "once") && beeps == 1);
    click("ok");
    CHECK(!strcmp(text("status"), "twice") && beeps == 3);
    click("bad");                                           /* logged, and nothing else */
    CHECK(strstr(logged, "nothing: no such function"));
    click("next");
    CHECK(mg_rt_page() && mg_rt_find(mg_rt_page(), "total"));
    click("back");
    click("ok");                                            /* the screen starts again, the root doesn't */
    CHECK(!strcmp(text("status"), "once") && beeps == 6);

    logged[0] = 0;
    click("grow");
    CHECK(!strcmp(logged, "1;1;1;1;1;0;") || (printf("%s\n", logged), 0));
    logged[0] = 0;
    click("row");                                           /* an element that a script added */
    CHECK(!strcmp(logged, "Row;1;") || (printf("%s\n", logged), 0));
    CHECK(!mg_rt_find(mg_rt_page(), "row"));

    logged[0] = 0;
    click("wait");
    for (int i = 0; i < 60; i++) mg_rt_tick(1);
    CHECK(!strcmp(logged, "later;1;") || (printf("%s\n", logged), 0));
    CHECK(!strcmp(text("status"), "ticked"));

    logged[0] = 0;
    click("go");
    CHECK(mg_rt_page() && mg_rt_find(mg_rt_page(), "total"));
    CHECK(strstr(logged, ";1;") && !strstr(logged, "no such"));

    int32_t n = 0;
    const char *s;
    mg_obj_t *level = mg_rt_find(mg_rt_page(), "level"), *meter = mg_rt_find(mg_rt_page(), "meter");
    CHECK(level && meter);
    mg_rt_tick(1);
    mg_rt_prop_get(meter, "value", &n, &s);
    CHECK(!strcmp(text("echo"), "low") && n == 1);
    mg_rt_prop_set_num(level, "value", 80);
    mg_rt_changed(level);                                  /* as the runtime says when the user drags it */
    mg_rt_tick(1);
    mg_rt_prop_get(meter, "value", &n, &s);
    CHECK(!strcmp(text("echo"), "high") && n == 41);
    click("more");
    mg_rt_prop_get(meter, "value", &n, &s);
    CHECK(n == 42);

    mg_rt_unload(mg_rt_page());
    mg_rt_sc_stop();
    CHECK(!mg_rt_sc_vm());
}

int main(void)
{
    mg_display_t d = { 0 };
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    CHECK(mg_init(&d));
    static const mg_rt_tag_t *const tags[] = { &mg_rt_tag_mgui, &mg_rt_tag_label, &mg_rt_tag_button, &mg_rt_tag_column,
        &mg_rt_tag_slider, &mg_rt_tag_progress };
    mg_rt_register(tags, 6);
    mg_rt_set_log(log_line);

    static const mg_sc_element_t elements[] = {
        { "status", "label", 1 }, { "ok", "button", 1 }, { "next", "button", 1 }, { "bad", "button", 1 },
        { "total", "label", 2 }, { "back", "button", 2 },
        { "level", "slider", 2 }, { "echo", "label", 2 }, { "meter", "progress", 2 }, { "more", "button", 2 },
        { "list", "column", 1 }, { "go", "button", 1 }, { "wait", "button", 1 }, { "grow", "button", 1 },
    };
    const mg_sc_source_t units[] = {
        { "global", root, sizeof root - 1, 1, 0, NULL },
        { "home", home_script, sizeof home_script - 1, 1, 1, "home" },
        { "other", other_script, sizeof other_script - 1, 1, 2, "other" },
        { "more", more_script, sizeof more_script - 1, 1, 1, "home" },
    };
    static const char decl[] = "board void beep(int times);";
    const mg_sc_source_t board = { "board", decl, sizeof decl - 1, 1, 0, NULL };
    mg_sc_input_t in = { 0 };
    in.units = units;
    in.unit_count = 4;
    in.board = &board;
    in.elements = elements;
    in.element_count = sizeof elements / sizeof elements[0];
    mg_sc_result_t r;
    CHECK(mg_sc_compile(&in, &r));
    for (size_t i = 0; i < r.diag_count; i++) printf("%d:%d %s\n", r.diags[i].line, r.diags[i].column, r.diags[i].message);
    if (!r.image) return 1;

    const mg_bundle_item_t items[] = {
        { "home", MG_BUNDLE_XML, MG_SECTION_SCREENS, home, sizeof home - 1, 1 },
        { "other", MG_BUNDLE_XML, MG_SECTION_SCREENS, other, sizeof other - 1, 2 },
        { "main", MG_BUNDLE_SCRIPT, MG_SECTION_SCRIPTS, r.image, (uint32_t)r.size, 0 },
    };
    mg_bundle_image_t img;
    CHECK(mg_bundle_write(items, 3, NULL, &img) && img.file_size <= sizeof flash);
    mg_sc_result_free(&r);
    if (!img.file || img.file_size > sizeof flash) return 1;
    memcpy(flash, img.file, img.file_size);

    static mg_bundle_t memory_bundle, external_bundle;
    static uint32_t mapped[4096];                           /* aligned, as flash is */
    memcpy(mapped, img.file, img.file_size);
    mg_asset_t file = MG_ASSET_MEM((const uint8_t *)mapped);
    CHECK(mg_bundle_open(&memory_bundle, &file));
    CHECK(mg_bundle_screen(&memory_bundle, "other") == 2 && mg_bundle_screen(&memory_bundle, "absent") == 0);
    play(&memory_bundle);

    static const mg_storage_t storage = { read_async, NULL, NULL, NULL, 0 };
    CHECK(mg_storage_init(&storage, 512));
    mg_asset_t external = MG_ASSET_EXT(0);
    CHECK(mg_bundle_open(&external_bundle, &external));
    play(&external_bundle);

    mg_bundle_free(&img);
    printf(failures ? "rt_sc: %d failures\n" : "rt_sc: all passed\n", failures);
    return failures != 0;
}
