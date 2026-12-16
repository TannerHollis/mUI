/* Out-of-memory test. It builds a screen with every widget, sets the widgets
 * up, sends input, draws, and deletes, while one allocation fails: the first,
 * then the second, and so on until a run needs fewer allocations than that. A
 * second pass fails that allocation and every later one.
 *
 * In each run the test checks that:
 *   - a constructor that returns NULL leaves no memory behind,
 *   - a label or a button keeps its old text when the new text can't be copied,
 *   - every failure reaches the error handler,
 *   - mg_deinit() frees everything.
 * Build it with ASan and UBSan to also catch a use of freed or missing memory. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mgui/mgui.h>

extern const uint8_t test_font[], test_image[], test_rle[], test_alpha[], test_pal4[], test_argb[], test_mask[];
extern const size_t test_pal4_size;

#define W 160
#define H 120
static uint8_t ext[64 * 1024];

/* ------------------------------------------------------------- the allocator */

static long live;               /* blocks that are allocated now */
static long count;              /* allocations asked for in this run */
static long fail_at;            /* the allocation that fails, counted from 1; 0 for none */
static bool fail_rest;          /* also fail every allocation after it */
static long failed, reported;

static void *test_alloc(size_t n, void *c)
{
    (void)c;
    count++;
    if (fail_at && (count == fail_at || (fail_rest && count > fail_at))) { failed++; return NULL; }
    live++;
    return malloc(n ? n : 1);
}
static void test_free(void *p, void *c) { (void)c; live--; free(p); }
static void on_error(mg_error_t e, void *u) { (void)u; if (e == MG_ERR_NO_MEMORY) reported++; }

static void die(const char *what)
{
    printf("FAILED: %s (allocation %ld%s)\n", what, fail_at, fail_rest ? " and later" : "");
    exit(1);
}

/* --------------------------------------------------------------- the drivers */

static struct { bool on; } tx;
static struct { bool on; uint32_t addr, len; void *dst; } rx;

static void flush(void *c, const mg_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    tx.on = true;
}
static void idle(void *c)
{
    (void)c;
    if (tx.on) { tx.on = false; mg_display_flush_done(); }
    if (rx.on) {
        if (rx.addr + rx.len > sizeof ext) die("read beyond storage");
        memcpy(rx.dst, ext + rx.addr, rx.len);
        rx.on = false;
        mg_storage_read_done();
    }
}
static void read_async(void *c, uint32_t addr, void *dst, uint32_t len)
{
    (void)c;
    rx.on = true; rx.addr = addr; rx.dst = dst; rx.len = len;
}

/* --------------------------------------------------------------- the screen */

static const mg_font_t font = MG_FONT_MEM(test_font);
static const mg_image_t images[] = { MG_IMAGE_MEM(test_image), MG_IMAGE_MEM(test_rle), MG_IMAGE_MEM(test_alpha),
                                     MG_IMAGE_MEM(test_pal4), MG_IMAGE_MEM(test_argb), MG_IMAGE_MEM(test_mask),
                                     MG_IMAGE_EXT(0) };
#define IMAGES ((int)(sizeof images / sizeof images[0]))
static const char *const items[] = { "alpha", "beta", "gamma", "delta", "epsilon" };
static const char *const buttons[] = { "OK", "Cancel", "Retry" };
static const int16_t rows[] = { 20, MG_FR(1) }, cols[] = { MG_FR(1), 30 };

static int placed, clicks;
static void on_event(mg_obj_t *o, mg_event_t ev, void *u) { (void)o; (void)ev; (void)u; clicks++; }

/* Checks one constructor: if it returns NULL, it left no memory behind. It
 * also gives each new object a place on the screen and a callback. */
static mg_obj_t *made(mg_obj_t *o, long live_before, const char *name)
{
    if (!o) {
        if (live != live_before) die(name);
        return NULL;
    }
    if (o->parent == mg_screen() && !mg_is_dialog(o) && !mg_is_tooltip(o)) {
        mg_obj_set_pos(o, (int16_t)(placed % 4 * 40), (int16_t)(placed / 4 % 4 * 30));
        placed++;
    }
    mg_obj_set_callback(o, on_event, NULL);
    return o;
}
#define MAKE(var, call) do { long before_ = live; var = made(call, before_, #call " left memory behind"); } while (0)

/* Checks that a text is the new one, or the old one if the copy failed. */
static void same_or_old(const char *now, const char *fresh, const char *old, bool had_object, const char *what)
{
    if (had_object && strcmp(now, fresh) != 0 && strcmp(now, old) != 0) die(what);
}

static void draw(void)
{
    mg_tick(16);
    mg_refresh();
    if (mg_refresh_step()) die("refresh left work pending");
}

static void scenario(void)
{
    mg_display_t d = { 0 };
    mg_storage_t s = { .read_async = read_async, .idle = idle };
    mg_obj_t *o, *scr, *child, *label, *button, *text, *area, *combo, *bar, *tabs, *view;
    d.width = W; d.height = H; d.band_lines = 8; d.double_buffer = true; d.flush = flush; d.idle = idle;
    placed = 0;
    if (!mg_init(&d)) return;
    mg_storage_init(&s, 256);
    mg_style()->font = &font;
    scr = mg_screen();

    /* All 26 widgets, each with its setters. Setters accept NULL, so a widget
     * that could not be created needs no special case. */
    MAKE(label, mg_label_create(scr, "A label"));
    mg_label_set_wrap(label, MG_WRAP_WORDS);
    mg_label_set_align(label, MG_TEXT_CENTER);
    mg_label_set_color(label, MG_RGB(200, 30, 30));
    mg_label_set_font(label, &font);
    mg_label_set_text(label, "Some longer text that wraps onto a second line");
    same_or_old(mg_label_text(label), "Some longer text that wraps onto a second line", "A label", label != NULL,
                "a label lost its text");
    MAKE(o, mg_label_create(scr, NULL));
    mg_label_set_text_static(o, "static");
    mg_label_set_text(o, "copied");
    same_or_old(mg_label_text(o), "copied", "static", o != NULL, "a static label lost its text");

    MAKE(button, mg_button_create(scr, "Button"));
    mg_button_set_text(button, "Pressed");
    same_or_old(mg_button_text(button), "Pressed", "Button", button != NULL, "a button lost its text");

    for (int i = 0; i < IMAGES; i++) {
        MAKE(o, mg_image_create(scr, &images[i]));
        mg_image_set_tint(o, MG_RGB(10, 200, 90));
#if MG_CFG_IMG_SCALE
        if (i & 1) mg_image_set_scale(o, 2);
#endif
    }
    MAKE(o, mg_panel_create(scr));
    mg_panel_set_color(o, MG_RGB(40, 40, 90));
#if MG_CFG_PANEL_NONE
    mg_panel_set_box(o, false);
    mg_panel_set_box(o, true);
#endif
    MAKE(child, mg_label_create(o, "in a panel"));
    MAKE(o, mg_separator_create(scr));
    MAKE(o, mg_progress_create(scr));
    mg_progress_set(o, 40);
    MAKE(o, mg_slider_create(scr, 0, 100));
    mg_slider_set(o, 30);
    MAKE(o, mg_toggle_create(scr));
    mg_toggle_set(o, true);
    MAKE(o, mg_checkbox_create(scr, "Check"));
    mg_checkbox_set(o, true);
    MAKE(o, mg_radio_create(scr, "One", 1));
    MAKE(o, mg_radio_create(scr, "Two", 1));
    mg_radio_select(o);
    MAKE(text, mg_textfield_create(scr, 16));
    mg_textfield_set(text, "field");
    MAKE(area, mg_textarea_create(scr, 48));
    mg_textarea_set(area, "two\nlines");
    mg_textarea_set_placeholder(area, "hint");
    mg_textarea_set_caret(area, 2);
    MAKE(o, mg_listbox_create(scr));
    mg_listbox_set_items(o, items, 5);
    mg_listbox_select(o, 3);
    MAKE(combo, mg_combobox_create(scr));
    mg_combobox_set_items(combo, items, 5);
    mg_combobox_select(combo, 1);
    MAKE(bar, mg_scrollbar_create(scr));
    mg_scrollbar_set_range(bar, 300, 60);
    mg_scrollbar_set(bar, 20);
    MAKE(o, mg_tooltip_create(button, "A tip", 100));
    MAKE(o, mg_grid_create(scr, rows, 2, cols, 2));
    mg_grid_set_gap(o, 2);
    MAKE(child, mg_button_create(o, "cell"));
    mg_grid_place(child, 1, 0, MG_ALIGN_CENTER);
    MAKE(o, mg_flex_create(scr, MG_FLEX_ROW));
    mg_flex_set_gap(o, 3);
    MAKE(child, mg_label_create(o, "flex"));
    mg_flex_item(child, 1, 2, MG_FLEX_SELF_AUTO);
    MAKE(child, mg_toggle_create(o));
    MAKE(o, mg_arc_create(scr, 0, 100));
    mg_arc_set(o, 70);
    mg_arc_set_width(o, 5);
    MAKE(o, mg_spinner_create(scr));
    mg_spinner_set_period(o, 400);
    MAKE(o, mg_roller_create(scr));
    mg_roller_set_items(o, items, 5);
    mg_roller_select(o, 2);
    MAKE(o, mg_chart_create(scr, 12, 2));
    for (int i = 0; i < 16; i++) mg_chart_push(o, (uint8_t)(i & 1), (int16_t)(i * 7));
    mg_chart_set_color(o, 1, MG_RGB(0, 90, 200));
    mg_chart_set_grid(o, 3);
    MAKE(tabs, mg_tabview_create(scr));
    for (int i = 0; i < 3; i++) {
        MAKE(o, mg_tabview_add(tabs, items[i]));
        MAKE(child, mg_label_create(o, items[i]));
        MAKE(child, mg_button_create(o, "tab button"));
    }
    mg_tabview_select(tabs, 2);
    MAKE(o, mg_keyboard_create(scr));
    MAKE(view, mg_scrollview_create(scr));
    mg_scrollview_set_bar(view, bar);
    for (int i = 0; i < 4; i++) {
        MAKE(child, mg_label_create(view, "scrolled"));
        mg_obj_set_pos(child, 0, (int16_t)(i * 40));
    }
    mg_scrollview_set_offset(view, 0, 30);
    draw();

    /* Input: open the combo box's popup list, pick from it, type, and drag. */
    mg_focus(combo);
    mg_input_key(MG_KEY_ENTER);
    draw();
    mg_input_key(MG_KEY_DOWN);
    mg_input_key(MG_KEY_ENTER);
    mg_focus(text);
    mg_input_key('a');
    mg_focus(area);
    mg_input_key('b');
    mg_input_key(MG_KEY_ENTER);
    for (int y = 5; y < H; y += 30)
        for (int x = 5; x < W; x += 20) {
            mg_input_pointer((int16_t)x, (int16_t)y, false);    /* hover, for the tooltip */
            mg_tick(150);
            mg_input_pointer((int16_t)x, (int16_t)y, true);
            mg_input_pointer((int16_t)(x + 6), (int16_t)(y + 4), true);
            mg_input_pointer((int16_t)(x + 6), (int16_t)(y + 4), false);
        }
    mg_input_wheel(80, 60, 2);
    mg_input_encoder(1, true);
#if MG_CFG_ANIM
    mg_obj_animate(button, MG_PROP_X, 50, 100, MG_EASE_LINEAR);
#endif
#if MG_CFG_OPACITY
    mg_obj_set_opacity(label, 120);
#endif
    draw();

    /* A dialog on top, and then deletes, some of them while an animation runs. */
    MAKE(o, mg_dialog_create("Title", "A message that wraps in the box", buttons, 3));
    draw();
    mg_input_key(MG_KEY_ENTER);                                 /* presses the first button, which deletes the dialog */
    draw();
    MAKE(o, mg_dialog_create(NULL, "Second", buttons, 1));
    mg_obj_delete(button);
    mg_obj_delete(tabs);
    mg_obj_delete(combo);
    mg_obj_delete(view);
    draw();
    mg_deinit();
    memset(&tx, 0, sizeof tx);
    memset(&rx, 0, sizeof rx);
}

int main(void)
{
    long runs = 0, most = 0;
    memcpy(ext, test_pal4, test_pal4_size);
    mg_set_allocator(test_alloc, test_free, NULL);
    mg_set_error_handler(on_error, NULL);

    /* With no failure, to learn how many allocations a whole run makes. */
    scenario();
    if (live != 0) { fail_at = 0; die("a run with enough memory leaked"); }
    if (failed || reported) die("a run with enough memory reported an error");
    most = count;

    for (int pass = 0; pass < 2; pass++) {
        fail_rest = pass == 1;
        for (fail_at = 1; ; fail_at++) {
            count = failed = reported = 0;
            scenario();
            runs++;
            if (live != 0) die("memory leaked");
            if (failed && !reported) die("a failed allocation was not reported");
            if (!failed) break;                 /* the run needed fewer allocations than fail_at */
        }
    }
    printf("test_alloc: %ld runs, up to %ld allocations in a run, no leaks\n", runs, most);
    return 0;
}
