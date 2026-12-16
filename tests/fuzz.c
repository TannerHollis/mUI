/* Random API use under ASan + UBSan, with allocations that fail and a check
 * that nothing leaks. Callbacks never delete (a known limit). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mgui/mgui.h>

extern const uint8_t test_font[];
extern const uint8_t test_image[];
extern const size_t test_image_size;

#define W 130
#define H 90
static uint8_t panel[MG_STRIDE(W) * H];
static uint8_t ext[128 * 1024];
static uint32_t rng;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static int pick(int n) { return (int)(rnd() % (uint32_t)n); }
static int range(int lo, int hi) { return lo + pick(hi - lo + 1); }

static struct { bool on; mg_rect_t a; const uint8_t *p; } tx;
static struct { bool on; uint32_t addr, len; void *dst; } rx;
static int alloc_budget = -1;
static int alloc_every;         /* when not 0, every allocation with this period fails */
static long alloc_count, alloc_live;
static int n_flush, n_created, n_rounds, n_deleted, n_peak;

static void flush(void *c, const mg_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)len;
    if (tx.on) { puts("overlapping flush"); abort(); }
    if (a->x < 0 || a->y < 0 || a->x + a->w > W || a->y + a->h > H || a->w <= 0 || a->h <= 0) { puts("bad flush area"); abort(); }
    tx.on = true; tx.a = *a; tx.p = p; n_flush++;
}
static void irq(void *c)
{
    (void)c;
    if (tx.on) {
        for (int y = 0; y < tx.a.h; y++)
            memcpy(panel + (tx.a.y + y) * MG_STRIDE(W) + (uint32_t)tx.a.x * MG_BPP / 8,
                   tx.p + y * MG_STRIDE(tx.a.w), MG_STRIDE(tx.a.w));
        tx.on = false;
        mg_display_flush_done();
    }
    if (rx.on) {
        if (rx.addr + rx.len > sizeof ext) { puts("read beyond storage"); abort(); }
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

static void *fuzz_alloc(size_t n, void *c)
{
    (void)c;
    if (alloc_budget == 0) return NULL;
    if (alloc_budget > 0) alloc_budget--;
    if (alloc_every && ++alloc_count % alloc_every == 0) return NULL;
    alloc_live++;
    return malloc(n);
}
static void fuzz_free(void *p, void *c) { (void)c; if (p) alloc_live--; free(p); }

static const mg_font_t font_mem = MG_FONT_MEM(test_font);
static const mg_image_t image_mem = MG_IMAGE_MEM(test_image);
static const mg_image_t image_ext = MG_IMAGE_EXT(0);
static const int16_t rows[] = { 20, MG_FR(1), MG_FR(2), 7, MG_FR(1) };
static const int16_t cols[] = { MG_FR(3), 30, MG_FR(1) };
static const char *const items[] = { "alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta", "theta" };
static const char *const texts[] = { "", "x", "Hello, world", "a much longer string that cannot possibly fit anywhere", "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80", "\xFF\xFE" };

enum { K_LABEL, K_BUTTON, K_IMAGE, K_PANEL, K_SLIDER, K_TOGGLE, K_CHECK, K_RADIO, K_TEXT, K_LIST, K_COMBO,
       K_BAR, K_VIEW, K_GRID, K_TIP, K_PROGRESS, K_COUNT };
#define MAXO 80
static mg_obj_t *objs[MAXO];
static int kinds[MAXO], nobj, cur_kind;

static bool alive_in(mg_obj_t *p, const mg_obj_t *o)
{
    for (mg_obj_t *c = p->child; c; c = c->next)
        if (c == o || alive_in(c, o)) return true;
    return false;
}
static mg_obj_t *any(void)
{
    for (int tries = 0; tries < 8 && nobj; tries++) {
        int i = pick(nobj);
        if (alive_in(mg_screen(), objs[i])) { cur_kind = kinds[i]; return objs[i]; }
        objs[i] = objs[nobj - 1]; kinds[i] = kinds[nobj - 1]; nobj--;
    }
    return NULL;
}
static mg_obj_t *note(mg_obj_t *o, int k) { if (o) n_created++; if (nobj > n_peak) n_peak = nobj; if (o && nobj < MAXO) { kinds[nobj] = k; objs[nobj++] = o; } return o; }
static void cb(mg_obj_t *o, mg_event_t ev, void *u) { (void)o; (void)ev; (void)u; }

static void step(void)
{
    mg_obj_t *o = any(), *parent = o ? o : mg_screen();
    int k = o ? cur_kind : -1;
    switch (pick(49)) {
    case 0: note(mg_label_create(parent, texts[pick(6)]), K_LABEL); break;
    case 1: note(mg_button_create(parent, texts[pick(6)]), K_BUTTON); break;
    case 2: note(mg_image_create(parent, pick(2) ? &image_mem : &image_ext), K_IMAGE); break;
    case 3:
        if (pick(2)) {
            mg_obj_t *p = note(mg_panel_create(parent), K_PANEL);
#if MG_CFG_PANEL_NONE
            mg_panel_set_box(p, pick(2));
#endif
            (void)p;
        } else note(mg_progress_create(parent), K_PROGRESS);
        break;
    case 4: note(mg_slider_create(parent, (int16_t)range(-50, 50), (int16_t)range(-50, 50)), K_SLIDER); break;
    case 5: note(mg_toggle_create(parent), K_TOGGLE); break;
    case 6: note(mg_checkbox_create(parent, texts[pick(6)]), K_CHECK); break;
    case 7: note(mg_radio_create(parent, texts[pick(6)], (uint8_t)pick(3)), K_RADIO); break;
    case 8: note(mg_textfield_create(parent, (uint16_t)range(0, 20)), K_TEXT); break;
    case 9: { mg_obj_t *l = note(mg_listbox_create(parent), K_LIST); mg_listbox_set_items(l, items, (uint16_t)pick(9)); break; }
    case 10: { mg_obj_t *c = note(mg_combobox_create(parent), K_COMBO); mg_combobox_set_items(c, items, (uint16_t)pick(9)); break; }
    case 11: note(mg_scrollbar_create(parent), K_BAR); break;
    case 12: note(mg_scrollview_create(parent), K_VIEW); break;
    case 13: note(mg_grid_create(parent, rows, (uint8_t)range(1, 5), cols, (uint8_t)range(1, 3)), K_GRID); break;
    case 14: if (o) note(mg_tooltip_create(o, texts[pick(6)], (uint16_t)pick(300)), K_TIP); break;
    case 15: if (o) mg_grid_place_span(o, (uint8_t)pick(8), (uint8_t)pick(8), (uint8_t)pick(4), (uint8_t)pick(4), (mg_align_t)pick(10)); break;
    case 16: if (o) mg_obj_set_pos(o, (int16_t)range(-300, 300), (int16_t)range(-300, 300)); break;
    case 17: if (o) mg_obj_set_size(o, (int16_t)range(-5, 400), (int16_t)range(-5, 300)); break;
    case 18: if (o) { mg_obj_delete(o); n_deleted++; } break;
    case 19: if (o) { mg_obj_set_hidden(o, pick(2)); mg_obj_set_enabled(o, pick(2)); } break;
    case 20: if (o) mg_obj_set_callback(o, cb, NULL); break;
    case 21: mg_input_pointer((int16_t)range(-20, W + 20), (int16_t)range(-20, H + 20), pick(2)); break;
    case 22: mg_input_wheel((int16_t)range(-20, W + 20), (int16_t)range(-20, H + 20), (int16_t)range(-30000, 30000)); break;
    case 23: { static const uint32_t keys[] = { 8, 13, 27, 'a', 'Z', 0xE9, 0x20AC, 0x1F600, 0x110000, 0x110001, 0x110002, 0x110003, 0x110004, 0x110005, 0x7FFFFFFF, 0xFFFFFFFF, 0, 9, 127 };
               mg_input_key(keys[pick((int)(sizeof keys / sizeof keys[0]))]); break; }
    case 24: mg_input_encoder((int16_t)range(-5, 5), pick(2)); break;
    case 25: mg_tick((uint32_t)pick(pick(2) ? 30 : 100000)); break;
    case 26: mg_invalidate((mg_rect_t){ (int16_t)range(-50, 200), (int16_t)range(-50, 150), (int16_t)range(-10, 300), (int16_t)range(-10, 300) }); break;
    case 27: if (pick(2)) mg_refresh(); else for (int i = 0; i < 3; i++) mg_refresh_step(); break;
    case 28: if (k == K_BAR) { mg_scrollbar_set_range(o, (int16_t)range(-5, 300), (int16_t)range(-5, 300)); mg_scrollbar_set(o, (int16_t)range(-100, 400)); } break;
    case 29: if (k == K_LABEL) mg_label_set_text(o, texts[pick(6)]);
             if (k == K_BUTTON) mg_button_set_text(o, texts[pick(6)]);
             if (k == K_TEXT) mg_textfield_set(o, texts[pick(6)]); break;
    case 30: if (k == K_SLIDER) mg_slider_set(o, (int16_t)range(-100, 100));
             if (k == K_PROGRESS) mg_progress_set(o, (int16_t)range(-100, 300));
             if (k == K_LIST) mg_listbox_select(o, (int16_t)range(-3, 12));
             if (k == K_COMBO) mg_combobox_select(o, (int16_t)range(-3, 12));
             if (k == K_VIEW) mg_scrollview_set_offset(o, (int16_t)range(-100, 400), (int16_t)range(-100, 400));
             if (k == K_RADIO) mg_radio_select(o);
             if (k == K_TOGGLE) mg_toggle_set(o, pick(2));
             if (k == K_CHECK) mg_checkbox_set(o, pick(2)); break;
    case 47: {
        static const char *const btns[] = { "OK", "Cancel", "Retry" };
        switch (pick(3)) {
#if MG_USE_DIALOG
        case 0: note(mg_dialog_create(pick(2) ? "Title" : NULL, pick(2) ? "A message to wrap in the box" : NULL, btns, (uint8_t)pick(4)), K_PANEL); break;
#endif
#if MG_USE_TABVIEW
        case 1: note(mg_tabview_create(parent), K_PANEL); break;
#endif
#if MG_USE_KEYBOARD
        case 2: note(mg_keyboard_create(parent), K_PANEL); break;
#endif
        default: break;
        }
        break;
    }
    case 48:
#if MG_USE_TABVIEW
        if (o) {
            mg_obj_t *page = mg_tabview_add(o, "tab");
            if (page) note(page, K_PANEL);
            mg_tabview_select(o, (uint8_t)pick(8));
        }
#endif
        break;
    case 45: {
        static const char *const names[] = { "a", "bb", "ccc", "dddd" };
        switch (pick(4)) {
#if MG_USE_ARC
        case 0: note(mg_arc_create(parent, (int16_t)-pick(50), (int16_t)pick(200)), K_PANEL); break;
#endif
#if MG_USE_SPINNER
        case 1: note(mg_spinner_create(parent), K_PANEL); break;
#endif
#if MG_USE_ROLLER
        case 2: {
            mg_obj_t *r = mg_roller_create(parent);
            note(r, K_PANEL);
            if (r && pick(4)) mg_roller_set_items(r, names, (uint16_t)(1 + pick(4)));
            break;
        }
#endif
#if MG_USE_CHART
        case 3: note(mg_chart_create(parent, (uint16_t)pick(40), (uint8_t)pick(5)), K_PANEL); break;
#endif
        default: break;
        }
        break;
    }
    case 46:
        if (o) {
#if MG_USE_ARC
            mg_arc_set(o, (int16_t)(pick(300) - 50));
            mg_arc_set_angles(o, (int16_t)(pick(800) - 200), (int16_t)(pick(500) - 50));
            mg_arc_set_width(o, (uint8_t)pick(40));
            mg_arc_set_readonly(o, pick(2) != 0);
#endif
#if MG_USE_SPINNER
            mg_spinner_set_period(o, (uint16_t)pick(2000));
#endif
#if MG_USE_ROLLER
            mg_roller_select(o, (int16_t)(pick(10) - 3));
#endif
#if MG_USE_CHART
            mg_chart_push(o, (uint8_t)pick(4), (int16_t)(pick(400) - 150));
            mg_chart_set(o, (uint8_t)pick(4), (uint16_t)pick(45), (int16_t)pick(200));
            mg_chart_set_type(o, (mg_chart_type_t)pick(2));
            mg_chart_set_grid(o, (uint8_t)pick(6));
            mg_chart_set_range(o, (int16_t)(pick(100) - 50), (int16_t)(pick(300) - 50));
#endif
        }
        break;
    case 43:
#if MG_CFG_MULTITOUCH
        mg_input_pointer2((int16_t)pick(W), (int16_t)pick(H), pick(3) != 0);
#endif
        break;
    case 44:
        mg_tick((uint32_t)pick(700));
        mg_input_pointer((int16_t)pick(W), (int16_t)pick(H), pick(3) != 0);
        break;
    case 42:
        if (o) {
#if MG_CFG_IMG_SCALE
            mg_image_set_scale(o, (uint8_t)pick(5));
#endif
#if MG_CFG_IMG_NINE
            mg_image_set_nine(o, (mg_insets_t){ (uint8_t)pick(40), (uint8_t)pick(40), (uint8_t)pick(40), (uint8_t)pick(40) });
            if (pick(2)) mg_obj_set_size(o, (int16_t)pick(100), (int16_t)pick(100));
#endif
        }
        break;
    case 39:
#if MG_USE_TEXTAREA
        note(mg_textarea_create(parent, (uint16_t)(1 + pick(64))), K_PANEL);
#endif
        break;
    case 40:
#if MG_USE_TEXTAREA
        if (o) {
            static const uint32_t keys[] = { MG_KEY_LEFT, MG_KEY_RIGHT, MG_KEY_UP, MG_KEY_DOWN, MG_KEY_HOME, MG_KEY_END,
                                             MG_KEY_DELETE, MG_KEY_BACKSPACE, MG_KEY_ENTER, 32, 0xE9, 0x20AC };
            mg_focus(o);
            for (int i = 0, n = 1 + pick(8); i < n; i++) mg_input_key(pick(3) ? keys[pick(12)] : (uint32_t)(33 + pick(90)));
            if (!alive_in(mg_screen(), o)) break;               /* the keys may have closed a dialog */
            mg_textarea_set_caret(o, (uint16_t)pick(80));
            mg_textarea_set_placeholder(o, pick(2) ? "hint" : NULL);
        }
#endif
        break;
    case 41:
#if MG_CFG_TEXT_SPACING
        mg_style()->letter_spacing = (int8_t)(pick(9) - 3);
        mg_style()->line_spacing = (int8_t)(pick(9) - 3);
        if (o) { mg_label_set_spacing(o, (int8_t)(pick(5) - 2), (int8_t)(pick(5) - 2)); mg_textarea_set_spacing(o, (int8_t)(pick(5) - 2), 0); }
#endif
        break;
    case 36:
#if MG_USE_FLEX
        note(mg_flex_create(parent, (mg_flex_dir_t)pick(2)), K_PANEL);
#endif
        break;
    case 37:
#if MG_USE_FLEX
        if (o) {
            mg_flex_set_gap(o, (uint8_t)pick(12)); mg_flex_set_padding(o, (uint8_t)pick(12));
            mg_flex_set_justify(o, (mg_flex_justify_t)pick(5)); mg_flex_set_align(o, (mg_flex_align_t)pick(4));
#if MG_CFG_FLEX_WRAP
            mg_flex_set_wrap(o, pick(2) != 0);
#endif
#if MG_CFG_FLEX_AUTOSIZE
            mg_flex_set_autosize(o, pick(3) == 0);
#endif
        }
#endif
        break;
    case 38:
#if MG_USE_FLEX
        if (o) mg_flex_item(o, (uint8_t)pick(6), (uint8_t)pick(10), (uint8_t)(pick(4) ? pick(4) : MG_FLEX_SELF_AUTO));
#endif
        break;
    case 32:
#if MG_CFG_ANIM
        if (o) mg_obj_animate(o, (mg_prop_t)pick(5), range(-200, 300), (uint16_t)pick(300), (mg_ease_t)pick(MG_CFG_EASING_EXTRA ? 6 : 4));
#endif
        break;
    case 33:
#if MG_CFG_OPACITY
        if (o) mg_obj_set_opacity(o, (uint8_t)pick(256));
#endif
        break;
    case 34:
#if MG_CFG_OBJ_STYLE
        if (o) { static mg_style_t st; st = *mg_style(); st.radius = (uint8_t)pick(40); st.border = (uint8_t)pick(6); st.shadow = (uint8_t)pick(10); st.shadow_dx = (int8_t)range(-9, 9); st.gradient = pick(2) != 0; st.corners = (uint8_t)pick(16); mg_obj_set_style(o, pick(5) ? &st : NULL); }
#endif
        break;
    case 35:        /* a flick: the pointer moves while time passes */
        { int x = range(0, W), y = range(0, H); mg_input_pointer((int16_t)x, (int16_t)y, true); for (int i = 0; i < 6; i++) { mg_tick(16); y += range(-12, 12); mg_input_pointer((int16_t)x, (int16_t)y, true); } mg_input_pointer((int16_t)x, (int16_t)y, false); mg_tick((uint32_t)pick(500)); }
        break;
    case 31: if (o) { mg_focus(o); if (k == K_LIST || k == K_PANEL) mg_popup_set(pick(3) ? NULL : o); } break;
    }
}

int main(int argc, char **argv)
{
    uint32_t seed = argc > 1 ? (uint32_t)atoi(argv[1]) : 1;
    int iters = argc > 2 ? atoi(argv[2]) : 20000;
    rng = seed * 2654435761u + 12345u;
    memcpy(ext, test_image, test_image_size);
    mg_set_allocator(fuzz_alloc, fuzz_free, NULL);

    for (int round = 0; round < 6; round++) {
        mg_display_t d = { 0 };
        mg_storage_t s = { .read_async = read_async, .idle = irq };
        d.width = W; d.height = H; d.band_lines = (uint16_t)range(1, 20);
        d.double_buffer = pick(2); d.shared_bus = pick(2); d.flush = flush; d.idle = irq;
        alloc_budget = pick(3) ? -1 : range(5, 400);       /* sometimes run out of memory */
        if (!mg_init(&d)) {
            mg_deinit();
            if (alloc_live) { puts("a failed mg_init leaked memory"); return 1; }
            continue;
        }
        n_rounds++;
        if (!mg_storage_init(&s, (uint32_t)range(64, 600))) { alloc_budget = -1; }
        mg_style()->font = &font_mem;
        alloc_every = pick(3) ? 0 : range(2, 60);           /* sometimes fail single allocations */
        nobj = 0;
        for (int i = 0; i < iters; i++) step();
        alloc_budget = -1;
        alloc_every = 0;
        mg_refresh();
        if (mg_refresh_step()) { puts("refresh left work pending"); return 1; }
        mg_deinit();
        if (alloc_live) { printf("%ld blocks leaked\n", alloc_live); return 1; }
        memset(&tx, 0, sizeof tx);
        memset(&rx, 0, sizeof rx);
    }
    if (argc > 3) printf("rounds=%d flushes=%d created=%d deleted=%d peak_objects=%d\n", n_rounds, n_flush, n_created, n_deleted, n_peak);
    return 0;
}
