/* SPDX-License-Identifier: Apache-2.0 */
/* The start of a program: `mui_begin()`, `mui_rt_begin()`, and one `mui_tick()`, with
 * memory in buffers, from an allocator, and from both. The bundle has two pages,
 * fonts, an image, and scripts. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt.h>
#include <mui/mui_rt_sc.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define W 128
#define H 64

extern const uint8_t test_font[], test_image[];
extern const size_t test_font_size, test_image_size;

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static uint8_t flash[65536];
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    (void)ctx;
    memcpy(dst, flash + addr, len);
    mui_storage_read_done();
}
static const mui_storage_t storage = { read_async, NULL, NULL, NULL, 0 };

static int live;                /* blocks from the allocator */
static void *my_alloc(size_t n) { live++; return malloc(n); }
static void my_free(void *p) { if (p) live--; free(p); }

static char logged[1024];
static void on_log(const char *text)
{
    if (strlen(logged) + strlen(text) + 2 < sizeof logged) { strcat(logged, text); strcat(logged, ";"); }
}
static int errors[16];
static void on_error(mui_error_t e, void *user) { (void)user; if ((unsigned)e < 16) errors[e]++; }

/* ---------------------------------------------------------------- the bundle */

static const char home[] =
    "<mui><label id=\"a\" font=\"small\">one</label><label id=\"b\" font=\"small\">two</label>"
    "<label id=\"n\">0</label><image id=\"pic\" src=\"logo\"/><button id=\"next\" goto=\"other\">Next</button>"
    "<button id=\"ok\" onclick=\"on_ok\">OK</button><button id=\"c\" onclick=\"in_c\">C</button></mui>";
static const char other[] = "<mui><label id=\"a\" font=\"small\">other</label><button id=\"back\" back=\"\">Back</button></mui>";
static const char broken[] = "<mui><label id=\"a\" font=\"nobody\">x</label></mui>";
static const char home_script[] =
    "int ticks = 0;\n"
    "void tick(void) { ticks += 1; n.text = \"ticked\"; }\n"
    "void on_ok(void) { print(\"ok\"); every(10, tick); }\n";
static const char root_fixed[] =
    "int fact(int n) { if (n < 2) return 1; return n * fact(n - 1); }\n";
static const char root_grows[] =
    "int fact(int n) { if (n < 2) return 1; return n * fact(n - 1); }\n"
    "int fill(int n) { int v[n]; for (int i = 0; i < n; i++) v[i] = i; return v[n - 1]; }\n";

static uint8_t *file;           /* the bundle, at an address that suits any type */
static uint32_t file_size;

static void make(const char *root)
{
    static const mui_sc_element_t elements[] = { { "n", "label", 1 }, { "ok", "button", 1 } };
    static const struct { const char *name, *text; } screens[] = { { "home", home }, { "other", other }, { "broken", broken } };
    mui_sc_source_t units[2];
    mui_sc_input_t in;
    mui_sc_result_t r;
    mui_bundle_item_t items[8];
    mui_bundle_image_t b;
    uint8_t *compiled[3] = { NULL };
    char why[96];
    size_t n = 0;
    memset(units, 0, sizeof units);
    memset(&in, 0, sizeof in);
    memset(items, 0, sizeof items);
    units[0].name = "global"; units[0].text = root; units[0].len = strlen(root); units[0].first_line = 1;
    units[1].name = "home"; units[1].text = home_script; units[1].len = strlen(home_script); units[1].first_line = 1;
    units[1].screen = 1; units[1].screen_name = "home";
    in.units = units; in.unit_count = 2; in.elements = elements; in.element_count = 2;
    CHECK(mui_sc_compile(&in, &r));
    for (size_t i = 0; i < r.diag_count; i++) printf("%d:%d %s\n", r.diags[i].unit, r.diags[i].line, r.diags[i].message);
    for (int i = 0; i < 3; i++, n++) {
        CHECK(mui_bundle_compile_screen(screens[i].text, strlen(screens[i].text), &compiled[i], &items[n].size, why));
        items[n].name = screens[i].name;
        items[n].kind = MUI_BUNDLE_SCREEN;
        items[n].section = MUI_SECTION_SCREENS;
        items[n].data = compiled[i];
        items[n].screen = i ? 0 : 1;
    }
    for (unsigned i = 0; i < 2; i++, n++) {
        const uint8_t *part;
        CHECK(mui_sc_part(r.image, r.size, i, &part, &items[n].size));
        items[n].name = i ? "@1" : "main";
        items[n].kind = MUI_BUNDLE_SCRIPT;
        items[n].section = MUI_SECTION_SCRIPTS;
        items[n].data = part;
    }
    items[n].name = "small"; items[n].kind = MUI_BUNDLE_FONT; items[n].section = MUI_SECTION_FONTS;
    items[n].data = test_font; items[n++].size = (uint32_t)test_font_size;
    items[n].name = "logo"; items[n].kind = MUI_BUNDLE_IMAGE; items[n].section = MUI_SECTION_IMAGES;
    items[n].data = test_image; items[n++].size = (uint32_t)test_image_size;
    CHECK(mui_bundle_write(items, n, NULL, &b));
    free(file);
    file = (uint8_t *)malloc(b.file_size);
    file_size = b.file_size;
    if (file) memcpy(file, b.file, file_size);
    mui_bundle_free(&b);
    mui_sc_result_free(&r);
    for (int i = 0; i < 3; i++) free(compiled[i]);
}

/* ----------------------------------------------------------------- the starts */

enum { BUFFERS, ALLOCATOR, BOTH };
static uint32_t room[8192], bands[MUI_BAND_BYTES(W, 8) / 4 + 1], images[512], script[1024];
static const mui_font_t font = MUI_FONT_MEM(test_font);

static bool begin(int how)
{
    mui_config_t c;
    memset(&c, 0, sizeof c);
    c.width = W; c.height = H; c.band_lines = 8; c.flush = flush; c.font = &font; c.storage = &storage; c.error = on_error;
    if (how != ALLOCATOR) {
        const mui_mem_t s = MUI_MEM(room), b = MUI_MEM(bands), i = MUI_MEM(images);
        c.memory.screen = s;
        if (how == BUFFERS) { c.memory.bands = b; c.memory.images = i; }
    }
    if (how != BUFFERS) { c.alloc = my_alloc; c.free = my_free; }
    static uint32_t ahead[128];
    if (how == BUFFERS) { c.memory.storage.ptr = ahead; c.memory.storage.size = sizeof ahead; }
    return mui_begin(&c);
}

static mui_rt_app_t app_of(int how)
{
    mui_rt_app_t a;
    memset(&a, 0, sizeof a);
    a.bundle = file;
    a.start = "home";
    a.log = on_log;
    if (how == BUFFERS) { a.script.ptr = script; a.script.size = sizeof script; }
    return a;
}

static mui_obj_t *el(const char *id) { return mui_rt_find(mui_rt_page(), id); }
static const mui_font_t *font_of(const mui_obj_t *o)
{
    return o ? *(const mui_font_t *const *)((const uint8_t *)o + o->cls->font_offset) : NULL;
}
static void click(const char *id)
{
    mui_obj_t *o = el(id);
    CHECK(o && o->cb);
    if (o && o->cb) o->cb(o, MUI_EV_CLICKED, o->user);
    mui_tick(1);
}
static int c_calls;
static void in_c(mui_obj_t *o, mui_event_t e, void *u) { (void)o; (void)e; (void)u; c_calls++; }
static const mui_rt_handler_entry_t handlers[] = { { "in_c", in_c }, { "on_ok", in_c } };

static void runs(int how)
{
    logged[0] = 0;
    c_calls = 0;
    mui_rt_app_t a = app_of(how);
    a.handlers = handlers;
    a.handler_count = 2;
    CHECK(begin(how));
    CHECK(mui_rt_begin(&a) || (printf("%s\n", logged), 0));
    memset(&a, 0x55, sizeof a);                 /* the structure can go away */
    CHECK(mui_rt_page() && el("n"));
    /* fonts and images from the bundle, and one record for each */
    const mui_font_t *fa = font_of(el("a"));
    CHECK(fa && fa != &font && fa == font_of(el("b")) && !memcmp(fa->asset.mem, test_font, test_font_size));
    CHECK(el("pic") && el("pic")->rect.w > 0);
    mui_refresh();
    /* a script function comes first, and C has the names that it lacks */
    click("ok");
    CHECK(!strcmp(logged, "ok;") && !c_calls);
    /* the same tick runs the timers of scripts */
    for (int i = 0; i < 12; i++) mui_tick(1);
    CHECK(!strcmp(mui_label_text(el("n")), "ticked"));
    click("c");
    CHECK(c_calls == 1);
    CHECK(!strcmp(logged, "ok;") || (printf("%s\n", logged), 0));
    /* and the page changes */
    click("next");
    CHECK(mui_rt_page() && el("back") && !el("n"));
    mui_refresh();
    click("back");
    CHECK(el("n") != NULL);
    /* a page whose font nobody has: the log says which, and the old page stays */
    logged[0] = 0;
    CHECK(!mui_rt_navigate("broken") || (mui_rt_poll(), el("n")));
    CHECK(strstr(logged, "nobody") || (printf("log: %s\n", logged), 0));
    /* start over, without mui_begin() */
    a = app_of(how);
    a.start = "other";
    CHECK(mui_rt_begin(&a) && el("back"));
    /* and with it: the runtime ends with the library, and nothing leaks */
    mui_rt_doc_t *old = mui_rt_page();
    CHECK(begin(how) && !mui_rt_page());
    mui_rt_unload(old);                         /* it isn't live any more: nothing happens */
    mui_tick(1);
    mui_deinit();
    CHECK(live == 0 || (printf("%d blocks\n", live), 0));
}

/* The bundle in external storage: the scripts, fonts, and images come from there */
static void external(void)
{
    static mui_bundle_t b;
    const mui_asset_t at = MUI_ASSET_EXT(16);
    CHECK(file_size + 16 < sizeof flash);
    memcpy(flash + 16, file, file_size);
    CHECK(begin(ALLOCATOR) && mui_bundle_open(&b, &at));
    mui_rt_app_t a = app_of(ALLOCATOR);
    a.bundle = NULL;
    a.opened = &b;
    CHECK(mui_rt_begin(&a));
    if (mui_rt_page()) {
        const mui_font_t *f = font_of(el("a"));
        CHECK(f && !f->asset.mem && f == font_of(el("b")));
        mui_refresh();
        click("ok");
        for (int i = 0; i < 12; i++) mui_tick(1);
        CHECK(!strcmp(mui_label_text(el("n")), "ticked"));
    }
    mui_deinit();
    CHECK(live == 0);
}

/* What goes wrong at the start: false, a line in the log, and nothing left behind */
static void fails(void)
{
    CHECK(begin(ALLOCATOR));
    const int base = live;
    mui_rt_app_t a = app_of(ALLOCATOR);
    logged[0] = 0;
    a.start = "nowhere";
    CHECK(!mui_rt_begin(&a) && !mui_rt_page() && logged[0] && live == base);
    logged[0] = 0;
    a.start = "broken";
    CHECK(!mui_rt_begin(&a) && strstr(logged, "nobody") && live == base);
    logged[0] = 0;
    a = app_of(ALLOCATOR);
    file[30] ^= 0xFF;
    file[45] ^= 0xFF;
    CHECK(!mui_rt_begin(&a) && strstr(logged, "damaged") && live == base);
    file[30] ^= 0xFF;
    file[45] ^= 0xFF;
    CHECK(!mui_rt_begin(NULL));
    CHECK(mui_rt_begin(&a));
    mui_deinit();

    /* buffers, and none for the scripts: the log says how much they need */
    CHECK(begin(BUFFERS));
    logged[0] = 0;
    errors[MUI_ERR_NO_MEMORY] = 0;
    a = app_of(ALLOCATOR);
    const uint16_t screen_failures = mui_mem_failures();
    CHECK(!mui_rt_begin(&a) && !mui_rt_sc_vm() && !mui_rt_page());
    CHECK(mui_mem_failures() == screen_failures);       /* it counts the screen's memory only */
    CHECK((strstr(logged, "bytes") && errors[MUI_ERR_NO_MEMORY]) || (printf("%s\n", logged), 0));
    mui_deinit();
    CHECK(live == 0);
}

/* With `mui_rt_sc_memory_size()` bytes, no call runs out of stack before it reaches
 * the limit of depth */
static void sizes(void)
{
    static mui_bundle_t b;
    const mui_asset_t at = MUI_ASSET_MEM(file);
    CHECK(begin(BUFFERS) && mui_bundle_open(&b, &at));
    const uint32_t need = mui_rt_sc_memory_size(&b, 0), more = mui_rt_sc_memory_size(&b, 1024);
    CHECK(need > 0 && need <= sizeof script && need == more);       /* no array of a run-time size */
    mui_rt_app_t a = app_of(BUFFERS);
    a.script.size = need;
    logged[0] = 0;
    CHECK(mui_rt_begin(&a) && !logged[0]);
    mui_sc_value_t arg = { 0 }, got = { 0 };
    arg.i = 10;
    CHECK(mui_sc_call(mui_rt_sc_vm(), "fact", "ii", &arg, &got) == MUI_SC_OK && got.i == 3628800);
    arg.i = MUI_MAX_CALL_DEPTH;
    CHECK(mui_sc_call(mui_rt_sc_vm(), "fact", "ii", &arg, &got) == MUI_SC_OK);
    arg.i = 100;
    CHECK(mui_sc_call(mui_rt_sc_vm(), "fact", "ii", &arg, &got) == MUI_SC_E_STACK);
    mui_deinit();

    /* arrays whose size only the run knows: `script_extra` is the room for them */
    make(root_grows);
    const mui_asset_t again = MUI_ASSET_MEM(file);
    CHECK(begin(ALLOCATOR) && mui_bundle_open(&b, &again));
    CHECK(mui_rt_sc_memory_size(&b, 1024) == mui_rt_sc_memory_size(&b, 0) + 1024 - 256);
    a = app_of(ALLOCATOR);
    CHECK(mui_rt_begin(&a));
    arg.i = 50;
    CHECK(mui_sc_call(mui_rt_sc_vm(), "fill", "ii", &arg, &got) == MUI_SC_OK && got.i == 49);
    arg.i = 200;
    CHECK(mui_sc_call(mui_rt_sc_vm(), "fill", "ii", &arg, &got) != MUI_SC_OK);
    a.script_extra = 1024;
    CHECK(mui_rt_begin(&a));
    CHECK(mui_sc_call(mui_rt_sc_vm(), "fill", "ii", &arg, &got) == MUI_SC_OK && got.i == 199);
    mui_deinit();
    CHECK(live == 0);
}

/* The runtime's part of `mui_tick()`, which core calls through `mui_rt_hook` */
static void (*real_hook)(uint32_t ms, bool end);
static int ticks, ends;
static void spy(uint32_t ms, bool end)
{
    CHECK(!end || !mui_rt_hook);                /* cleared before the call */
    if (end) ends++; else ticks++;
    real_hook(ms, end);
}
static void watch(void)
{
    real_hook = mui_rt_hook;
    CHECK(real_hook != NULL);
    mui_rt_hook = spy;
    ticks = ends = 0;
}

static int stopped;
static void stop_all(mui_obj_t *o, mui_event_t e, void *u)
{
    (void)o; (void)u;
#if MUI_USE_GESTURES
    if (e != MUI_EV_LONG_PRESS) return;
#endif
    (void)e;
    stopped++;
    mui_deinit();
}

static void restarts(void)
{
    /* begin, deinit, begin: the runtime ends once, and a start without it doesn't tick it */
    mui_rt_app_t a = app_of(ALLOCATOR);
    CHECK(begin(ALLOCATOR) && !mui_rt_hook);
    CHECK(mui_rt_begin(&a));
    watch();
    mui_tick(1);
    CHECK(ticks == 1 && ends == 0);
    mui_deinit();
    CHECK(ends == 1 && !mui_rt_hook && live == 0);
    CHECK(begin(ALLOCATOR) && !mui_rt_hook);
    mui_tick(1);
    CHECK(ticks == 1 && ends == 1);

    /* the runtime again, and `mui_begin()` with no `mui_deinit()` between */
    CHECK(mui_rt_begin(&a));
    watch();
    CHECK(begin(ALLOCATOR) && ends == 1 && !mui_rt_hook);
    mui_tick(1);
    CHECK(ticks == 0);

    /* a start that fails leaves nothing that the next ticks could run */
    a.start = "broken";
    CHECK(!mui_rt_begin(&a) && !mui_rt_page() && !mui_rt_sc_vm());
    for (int i = 0; i < 20; i++) mui_tick(1);
    mui_deinit();
    CHECK(!mui_rt_hook && live == 0);
    CHECK(begin(ALLOCATOR) && !mui_rt_hook);
    a.start = "home";
    CHECK(mui_rt_begin(&a) && el("n"));

#if MUI_USE_GESTURES
    /* a callback that ends the library from inside `mui_tick()`: the tick doesn't go on to the runtime */
    mui_obj_t *b = mui_button_create(mui_screen(), "stop");
    mui_obj_set_size(b, W, H);
    mui_obj_set_callback(b, stop_all, NULL);
    CHECK(b != NULL);
    watch();
    mui_input_pointer(W / 2, H / 2, true);
    for (int i = 0; i < 5000 && !stopped; i++) mui_tick(1);
    CHECK(stopped == 1 && ends == 1 && !mui_rt_hook && !mui_rt_page());
    const int before = ticks;
    mui_tick(1);
    CHECK(ticks == before);
    CHECK(live == 0 || (printf("%d blocks\n", live), 0));
#endif
    mui_deinit();
}

/* A callback of a page that ends the library while its event runs */
static void end_now(mui_obj_t *o, mui_event_t e, void *u) { (void)o; (void)e; (void)u; mui_deinit(); }
static void ends_in_handler(void)
{
    static const mui_rt_handler_entry_t table[] = { { "in_c", end_now } };
    mui_rt_app_t a = app_of(ALLOCATOR);
    a.handlers = table;
    a.handler_count = 1;
    CHECK(begin(ALLOCATOR) && mui_rt_begin(&a));
    mui_obj_t *o = el("c");
    CHECK(o && o->cb);
    if (o && o->cb) o->cb(o, MUI_EV_CLICKED, o->user);
    CHECK(!mui_rt_hook && !mui_rt_page() && live == 0);
    mui_tick(1);
}

int main(void)
{
    make(root_fixed);
    if (!file) return 1;
    runs(BUFFERS);
    runs(ALLOCATOR);
    runs(BOTH);
    external();
    fails();
    restarts();
    ends_in_handler();
    sizes();
    free(file);
    if (failures) printf("%d failures\n", failures);
    else puts("rt_begin: all tests passed");
    return failures != 0;
}
