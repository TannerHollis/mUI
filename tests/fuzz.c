/* SPDX-License-Identifier: Apache-2.0 */
/* Random API use under ASan + UBSan, with allocations that fail and a check
 * that nothing leaks. Callbacks never delete (a known limit).
 *
 *     fuzz <seed> <steps> [<check every>]
 *     fuzz <seed> <steps> <print every> compare              prints checksums of the pictures
 *     fuzz <seed> <steps> <print every> compare-no-memory    also with allocations that fail
 *
 * Without `compare`, it checks every 5 steps, or every <check every> (0: never), that the
 * picture is the same as after a redraw of the whole screen. That finds an area that a
 * widget forgets to draw.
 *
 * The build also makes this program with an older library, and tests/compare compares
 * the checksums of the two. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui_internal.h"

extern const uint8_t test_font[];
extern const uint8_t test_image[];
extern const size_t test_image_size;

#define W 130
#define H 90
static uint8_t panel[MUI_STRIDE(W) * H];
static uint8_t ext[128 * 1024];
static uint32_t rng;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static int pick(int n) { return (int)(rnd() % (uint32_t)n); }
static int range(int lo, int hi) { return lo + pick(hi - lo + 1); }

static struct { bool on; mui_rect_t a; const uint8_t *p; } tx;
static struct { bool on; uint32_t addr, len; void *dst; } rx;
static int alloc_budget = -1;
static int alloc_every;         /* when not 0, every allocation with this period fails */
static long alloc_count, alloc_live;
static int n_flush, n_created, n_rounds, n_deleted, n_peak;

static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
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
            memcpy(panel + (tx.a.y + y) * MUI_STRIDE(W) + (uint32_t)tx.a.x * MUI_BPP / 8,
                   tx.p + y * MUI_STRIDE(tx.a.w), MUI_STRIDE(tx.a.w));
        tx.on = false;
        mui_display_flush_done();
    }
    if (rx.on) {
        if (rx.addr + rx.len > sizeof ext) { puts("read beyond storage"); abort(); }
        memcpy(rx.dst, ext + rx.addr, rx.len);
        rx.on = false;
        mui_storage_read_done();
    }
}
static void read_async(void *c, uint32_t addr, void *dst, uint32_t len)
{
    (void)c;
    rx.on = true; rx.addr = addr; rx.dst = dst; rx.len = len;
}

/* When it compares two libraries, objects are never freed. Otherwise a new object could
 * get the address of a deleted one, which `objs` may still hold, in one of them only. */
static bool compare;
typedef union kept { union kept *next; long long align; double align2; } kept_t;
static kept_t *kept;
static void *keep(size_t n)
{
    kept_t *k = (kept_t *)malloc(sizeof *k * 2 + n);
    if (!k) return NULL;
    k->next = kept;
    kept = k;
    return k + 2;
}

static void *fuzz_alloc(size_t n, uint8_t kind, void *c)
{
    (void)c;
    if (alloc_budget == 0) return NULL;
    if (alloc_budget > 0) alloc_budget--;
    if (alloc_every && ++alloc_count % alloc_every == 0) return NULL;
    alloc_live++;
    return compare && kind == MUI_MEM_SCREEN ? keep(n) : malloc(n);
}
static void fuzz_free(void *p, uint8_t kind, void *c)
{
    (void)c;
    if (p) alloc_live--;
    if (!compare || kind != MUI_MEM_SCREEN) free(p);
}

/* A byte of a picture. The last byte of a row can hold pixels beyond the screen, which nothing draws. */
static uint8_t seen(const uint8_t *picture, size_t i)
{
    const bool last = i % MUI_STRIDE(W) == MUI_STRIDE(W) - 1u;
    return last && W * MUI_BPP % 8 ? picture[i] & (0xFFu << (8 - W * MUI_BPP % 8)) : picture[i];
}

static uint64_t sum = 14695981039346656037ull;
static void add(uint32_t v) { sum = (sum ^ v) * 1099511628211ull; }
static void on_error(mui_error_t e, void *u) { (void)u; add((uint32_t)e + 1000u); }
static void add_picture(void)
{
    for (size_t i = 0; i < sizeof panel; i++) add(seen(panel, i));
}

/* Draws what is pending, keeps the picture, draws the whole screen again, and compares.
 * No allocation fails meanwhile, because a failure could draw the two pictures differently. */
static bool same_as_full_redraw(void)
{
    static uint8_t before[sizeof panel];
    const int budget = alloc_budget, every = alloc_every;
    alloc_budget = -1;
    alloc_every = 0;
    mui_refresh();
    irq(NULL);
    memcpy(before, panel, sizeof panel);
    mui_invalidate_all();
    mui_refresh();
    irq(NULL);
    alloc_budget = budget;
    alloc_every = every;
    for (size_t i = 0; i < sizeof panel; i++)
        if (seen(before, i) != seen(panel, i)) {
            printf("row %u differs from a full redraw\n", (unsigned)(i / MUI_STRIDE(W)));
            return false;
        }
    return true;
}

static const mui_font_t font_mem = MUI_FONT_MEM(test_font);
static const mui_image_t image_mem = MUI_IMAGE_MEM(test_image);
static const mui_image_t image_ext = MUI_IMAGE_EXT(0);
static const int16_t rows[] = { 20, MUI_FR(1), MUI_FR(2), 7, MUI_FR(1) };
static const int16_t cols[] = { MUI_FR(3), 30, MUI_FR(1) };
static const char *const items[] = { "alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta", "theta" };
static const char *const texts[] = { "", "x", "Hello, world", "a much longer string that cannot possibly fit anywhere", "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80", "\xFF\xFE" };

enum { K_LABEL, K_BUTTON, K_IMAGE, K_PANEL, K_SLIDER, K_TOGGLE, K_CHECK, K_RADIO, K_TEXT, K_LIST, K_COMBO,
       K_BAR, K_VIEW, K_GRID, K_TIP, K_PROGRESS, K_COUNT };
#define MAXO 80
static mui_obj_t *objs[MAXO];
static int kinds[MAXO], nobj, cur_kind;

static bool alive_in(mui_obj_t *p, const mui_obj_t *o)
{
    for (mui_obj_t *c = p->child; c; c = c->next)
        if (c == o || alive_in(c, o)) return true;
    return false;
}
/* Forgets the objects that were deleted. It runs before each step, before a new object can get
 * the memory of a deleted one: with a stale address in `objs`, the steps would depend on where
 * the allocator puts objects, and so differ between builds and between runs. */
static void forget_deleted(void)
{
    for (int i = 0; i < nobj;)
        if (alive_in(mui_screen(), objs[i])) i++;
        else { nobj--; objs[i] = objs[nobj]; kinds[i] = kinds[nobj]; }
}
static mui_obj_t *any(void)
{
    if (!nobj) return NULL;
    const int i = pick(nobj);
    cur_kind = kinds[i];
    return objs[i];
}
static mui_obj_t *note(mui_obj_t *o, int k) { if (o) n_created++; if (nobj > n_peak) n_peak = nobj; if (o && nobj < MAXO) { kinds[nobj] = k; objs[nobj++] = o; } return o; }
/* Sometimes stops a click, and sometimes deletes the object where it started */
static void cb(mui_obj_t *o, mui_event_t ev, void *u)
{
    (void)o; (void)ev; (void)u;
    if (pick(8) == 0) mui_event_stop();
    if (pick(16) == 0 && mui_event_source()) { mui_obj_delete(mui_event_source()); n_deleted++; }
}

static void step(void)
{
    forget_deleted();
    mui_obj_t *o = any(), *parent = o ? o : mui_screen();
    int k = o ? cur_kind : -1;
    int a, b, c, d, e;      /* the random arguments, drawn in a fixed order: C leaves the order of a call's arguments open */
    switch (pick(49)) {
    case 0: note(mui_label_create(parent, texts[pick(6)]), K_LABEL); break;
    case 1: note(mui_button_create(parent, texts[pick(6)]), K_BUTTON); break;
    case 2: note(mui_image_create(parent, pick(2) ? &image_mem : &image_ext), K_IMAGE); break;
    case 3:
        if (pick(2)) {
            mui_obj_t *p = note(mui_panel_create(parent), K_PANEL);
            mui_panel_set_box(p, pick(2));
            (void)p;
        } else note(mui_progress_create(parent), K_PROGRESS);
        break;
    case 4: a = range(-50, 50); b = range(-50, 50); note(mui_slider_create(parent, (int16_t)a, (int16_t)b), K_SLIDER); break;
    case 5: note(mui_toggle_create(parent), K_TOGGLE); break;
    case 6: note(mui_checkbox_create(parent, texts[pick(6)]), K_CHECK); break;
    case 7: a = pick(6); b = pick(3); note(mui_radio_create(parent, texts[a], (uint8_t)b), K_RADIO); break;
    case 8: note(mui_textfield_create(parent, (uint16_t)range(0, 20)), K_TEXT); break;
    case 9: { mui_obj_t *l = note(mui_listbox_create(parent), K_LIST); mui_listbox_set_items(l, items, (uint16_t)pick(9)); break; }
    case 10: { mui_obj_t *c = note(mui_combobox_create(parent), K_COMBO); mui_combobox_set_items(c, items, (uint16_t)pick(9)); break; }
    case 11: note(mui_scrollbar_create(parent), K_BAR); break;
    case 12: note(mui_scrollview_create(parent), K_VIEW); break;
    case 13: a = range(1, 5); b = range(1, 3); note(mui_grid_create(parent, rows, (uint8_t)a, cols, (uint8_t)b), K_GRID); break;
    case 14: if (o) { a = pick(6); b = pick(300); note(mui_tooltip_create(o, texts[a], (uint16_t)b), K_TIP); } break;
    case 15: if (o) { a = pick(8); b = pick(8); c = pick(4); d = pick(4); e = pick(10);
                      mui_grid_place_span(o, (uint8_t)a, (uint8_t)b, (uint8_t)c, (uint8_t)d, (mui_align_t)e); } break;
    case 16: if (o) { a = range(-300, 300); b = range(-300, 300); mui_obj_set_pos(o, (int16_t)a, (int16_t)b); } break;
    case 17: if (o) { a = range(-5, 400); b = range(-5, 300); mui_obj_set_size(o, (int16_t)a, (int16_t)b); } break;
    case 18: if (o) { mui_obj_delete(o); n_deleted++; } break;
    case 19: if (o) { mui_obj_set_hidden(o, pick(2)); mui_obj_set_enabled(o, pick(2)); mui_obj_set_touch(o, (mui_touch_t)pick(3)); } break;
    case 20: if (o) mui_obj_set_callback(o, cb, NULL); break;
    case 21: a = range(-20, W + 20); b = range(-20, H + 20); c = pick(2); mui_input_pointer((int16_t)a, (int16_t)b, c); break;
    case 22: a = range(-20, W + 20); b = range(-20, H + 20); c = range(-30000, 30000); mui_input_wheel((int16_t)a, (int16_t)b, (int16_t)c); break;
    case 23: { static const uint32_t keys[] = { 8, 13, 27, 'a', 'Z', 0xE9, 0x20AC, 0x1F600, 0x110000, 0x110001, 0x110002, 0x110003, 0x110004, 0x110005, 0x7FFFFFFF, 0xFFFFFFFF, 0, 9, 127 };
               mui_input_key(keys[pick((int)(sizeof keys / sizeof keys[0]))]); break; }
    case 24: a = range(-5, 5); b = pick(2); mui_input_encoder((int16_t)a, b); break;
    case 25: mui_tick((uint32_t)pick(pick(2) ? 30 : 100000)); break;
    case 26: a = range(-50, 200); b = range(-50, 150); c = range(-10, 300); d = range(-10, 300);
             mui_invalidate((mui_rect_t){ (int16_t)a, (int16_t)b, (int16_t)c, (int16_t)d }); break;
    case 27: if (pick(2)) mui_refresh(); else for (int i = 0; i < 3; i++) mui_refresh_step(); break;
    case 28: if (k == K_BAR) { a = range(-5, 300); b = range(-5, 300); mui_scrollbar_set_range(o, (int16_t)a, (int16_t)b); mui_scrollbar_set(o, (int16_t)range(-100, 400)); } break;
    case 29: if (k == K_LABEL) mui_label_set_text(o, texts[pick(6)]);
             if (k == K_BUTTON) mui_button_set_text(o, texts[pick(6)]);
             if (k == K_TEXT) mui_textfield_set(o, texts[pick(6)]); break;
    case 30: if (k == K_SLIDER) mui_slider_set(o, (int16_t)range(-100, 100));
             if (k == K_PROGRESS) mui_progress_set(o, (int16_t)range(-100, 300));
             if (k == K_LIST) mui_listbox_select(o, (int16_t)range(-3, 12));
             if (k == K_COMBO) mui_combobox_select(o, (int16_t)range(-3, 12));
             if (k == K_VIEW) { a = range(-100, 400); b = range(-100, 400); mui_scrollview_set_offset(o, (int16_t)a, (int16_t)b); }
             if (k == K_RADIO) mui_radio_select(o);
             if (k == K_TOGGLE) mui_toggle_set(o, pick(2));
             if (k == K_CHECK) mui_checkbox_set(o, pick(2)); break;
    case 47: {
        static const char *const btns[] = { "OK", "Cancel", "Retry" };
        switch (pick(3)) {
#if MUI_USE_DIALOG
        case 0: a = pick(2); b = pick(2); c = pick(4);
            note(mui_dialog_create(a ? "Title" : NULL, b ? "A message to wrap in the box" : NULL, btns, (uint8_t)c), K_PANEL); break;
#endif
#if MUI_USE_TABVIEW
        case 1: note(mui_tabview_create(parent), K_PANEL); break;
#endif
#if MUI_USE_KEYBOARD
        case 2: note(mui_keyboard_create(parent), K_PANEL); break;
#endif
        default: break;
        }
        break;
    }
    case 48:
#if MUI_USE_TABVIEW
        if (o) {
            mui_obj_t *page = mui_tabview_add(o, "tab");
            if (page) note(page, K_PANEL);
            mui_tabview_select(o, (uint8_t)pick(8));
        }
#endif
        break;
    case 45: {
        static const char *const names[] = { "a", "bb", "ccc", "dddd" };
        switch (pick(4)) {
#if MUI_USE_ARC
        case 0: a = pick(50); b = pick(200); note(mui_arc_create(parent, (int16_t)-a, (int16_t)b), K_PANEL); break;
#endif
#if MUI_USE_SPINNER
        case 1: note(mui_spinner_create(parent), K_PANEL); break;
#endif
#if MUI_USE_ROLLER
        case 2: {
            mui_obj_t *r = mui_roller_create(parent);
            note(r, K_PANEL);
            if (r && pick(4)) mui_roller_set_items(r, names, (uint16_t)(1 + pick(4)));
            break;
        }
#endif
#if MUI_USE_CHART
        case 3: a = pick(40); b = pick(5); note(mui_chart_create(parent, (uint16_t)a, (uint8_t)b), K_PANEL); break;
#endif
        default: break;
        }
        break;
    }
    case 46:
        if (o) {
#if MUI_USE_ARC
            mui_arc_set(o, (int16_t)(pick(300) - 50));
            a = pick(800); b = pick(500);
            mui_arc_set_angles(o, (int16_t)(a - 200), (int16_t)(b - 50));
            mui_arc_set_width(o, (uint8_t)pick(40));
            mui_arc_set_readonly(o, pick(2) != 0);
#endif
#if MUI_USE_SPINNER
            mui_spinner_set_period(o, (uint16_t)pick(2000));
#endif
#if MUI_USE_ROLLER
            mui_roller_select(o, (int16_t)(pick(10) - 3));
#endif
#if MUI_USE_CHART
            a = pick(4); b = pick(400);
            mui_chart_push(o, (uint8_t)a, (int16_t)(b - 150));
            a = pick(4); b = pick(45); c = pick(200);
            mui_chart_set(o, (uint8_t)a, (uint16_t)b, (int16_t)c);
            mui_chart_set_type(o, (mui_chart_type_t)pick(2));
            mui_chart_set_grid(o, (uint8_t)pick(6));
            a = pick(100); b = pick(300);
            mui_chart_set_range(o, (int16_t)(a - 50), (int16_t)(b - 50));
#endif
        }
        break;
    case 43:
#if MUI_USE_MULTITOUCH
        a = pick(W); b = pick(H); c = pick(3);
        mui_input_pointer2((int16_t)a, (int16_t)b, c != 0);
#endif
        break;
    case 44:
        mui_tick((uint32_t)pick(700));
        a = pick(W); b = pick(H); c = pick(3);
        mui_input_pointer((int16_t)a, (int16_t)b, c != 0);
        break;
    case 42:
        if (o) {
#if MUI_USE_IMG_SCALE
            mui_image_set_scale(o, (uint8_t)pick(5));
#endif
#if MUI_USE_IMG_NINE
            a = pick(40); b = pick(40); c = pick(40); d = pick(40);
            mui_image_set_nine(o, (mui_insets_t){ (uint8_t)a, (uint8_t)b, (uint8_t)c, (uint8_t)d });
            if (pick(2)) { a = pick(100); b = pick(100); mui_obj_set_size(o, (int16_t)a, (int16_t)b); }
#endif
        }
        break;
    case 39:
#if MUI_USE_TEXTAREA
        note(mui_textarea_create(parent, (uint16_t)(1 + pick(64))), K_PANEL);
#endif
        break;
    case 40:
#if MUI_USE_TEXTAREA
        if (o) {
            static const uint32_t keys[] = { MUI_KEY_LEFT, MUI_KEY_RIGHT, MUI_KEY_UP, MUI_KEY_DOWN, MUI_KEY_HOME, MUI_KEY_END,
                                             MUI_KEY_DELETE, MUI_KEY_BACKSPACE, MUI_KEY_ENTER, 32, 0xE9, 0x20AC };
            mui_focus(o);
            for (int i = 0, n = 1 + pick(8); i < n; i++) mui_input_key(pick(3) ? keys[pick(12)] : (uint32_t)(33 + pick(90)));
            if (!alive_in(mui_screen(), o)) break;              /* the keys may have closed a dialog */
            mui_textarea_set_caret(o, (uint16_t)pick(80));
            mui_textarea_set_placeholder(o, pick(2) ? "hint" : NULL);
        }
#endif
        break;
    case 41:
#if MUI_USE_STYLES
        mui_style()->letter_spacing = (int8_t)(pick(9) - 3);
        mui_style()->line_spacing = (int8_t)(pick(9) - 3);
        mui_invalidate_all();
        if (o) { a = pick(5); b = pick(5); mui_label_set_spacing(o, (int8_t)(a - 2), (int8_t)(b - 2)); mui_textarea_set_spacing(o, (int8_t)(pick(5) - 2), 0); }
#endif
        break;
    case 36:
#if MUI_USE_FLEX
        note(mui_flex_create(parent, (mui_flex_dir_t)pick(2)), K_PANEL);
#endif
        break;
    case 37:
#if MUI_USE_FLEX
        if (o) {
            mui_flex_set_gap(o, (uint8_t)pick(12)); mui_flex_set_padding(o, (uint8_t)pick(12));
            mui_flex_set_justify(o, (mui_flex_justify_t)pick(5)); mui_flex_set_align(o, (mui_flex_align_t)pick(4));
            mui_flex_set_wrap(o, pick(2) != 0);
            mui_flex_set_autosize(o, pick(3) == 0);
        }
#endif
        break;
    case 38:
#if MUI_USE_FLEX
        if (o) { a = pick(6); b = pick(10); c = pick(4) ? pick(4) : MUI_FLEX_SELF_AUTO; mui_flex_item(o, (uint8_t)a, (uint8_t)b, (uint8_t)c); }
#endif
        break;
    case 32:
#if MUI_USE_ANIM
        if (o) { a = pick(5); b = range(-200, 300); c = pick(300); d = pick(MUI_USE_ANIM ? 6 : 4);
                 mui_obj_animate(o, (mui_prop_t)a, b, (uint16_t)c, (mui_ease_t)d); }
#endif
        break;
    case 33:
#if MUI_USE_OPACITY
        if (o) mui_obj_set_opacity(o, (uint8_t)pick(256));
#endif
        break;
    case 34:
#if MUI_USE_STYLES
        if (o) { static mui_style_t all[1024]; static int n; mui_style_t st = *mui_style(); st.radius = (uint8_t)pick(40); st.border = (uint8_t)pick(6); st.shadow = (uint8_t)pick(10); st.shadow_dx = (int8_t)range(-9, 9); st.gradient = pick(2) != 0; st.corners = (uint8_t)pick(16); mui_style_t *slot = &all[n++ % 1024]; *slot = st; mui_obj_set_style(o, pick(5) ? slot : NULL); }
#endif
        break;
    case 35:        /* a flick: the pointer moves while time passes */
        { int x = range(0, W), y = range(0, H); mui_input_pointer((int16_t)x, (int16_t)y, true); for (int i = 0; i < 6; i++) { mui_tick(16); y += range(-12, 12); mui_input_pointer((int16_t)x, (int16_t)y, true); } mui_input_pointer((int16_t)x, (int16_t)y, false); mui_tick((uint32_t)pick(500)); }
        break;
    case 31: if (o) { mui_focus(o); if (k == K_LIST || k == K_PANEL) mui_popup_set(pick(3) ? NULL : o); } break;
    }
}

int main(int argc, char **argv)
{
    uint32_t seed = argc > 1 ? (uint32_t)atoi(argv[1]) : 1;
    int iters = argc > 2 ? atoi(argv[2]) : 20000;
    const int every = argc > 4 ? atoi(argv[3]) : 0;
    const bool no_memory = !every || !strcmp(argv[4], "compare-no-memory");
    const int check = every ? 0 : argc > 3 ? atoi(argv[3]) : 5;
    compare = every != 0;
    if (compare) mui_set_error_handler(on_error, NULL);
    rng = seed * 2654435761u + 12345u;
    memcpy(ext, test_image, test_image_size);
    mui_set_allocator(fuzz_alloc, fuzz_free, NULL);

    for (int round = 0; round < 6; round++) {
        mui_display_t d = { 0 };
        mui_storage_t s = { .read_async = read_async, .idle = irq };
        d.width = W; d.height = H; d.band_lines = (uint16_t)range(1, 20);
        d.double_buffer = pick(2); d.shared_bus = pick(2); d.flush = flush; d.idle = irq;
        alloc_budget = pick(3) ? -1 : range(5, 400);       /* sometimes run out of memory */
        if (!no_memory) alloc_budget = -1;
        if (!mui_init(&d)) {
            mui_deinit();
            if (alloc_live) { puts("a failed mui_init leaked memory"); return 1; }
            continue;
        }
        n_rounds++;
        if (!mui_storage_init(&s, NULL, (uint32_t)range(64, 600))) { alloc_budget = -1; }
        mui_style()->font = &font_mem;
        alloc_every = pick(3) ? 0 : range(2, 60);           /* sometimes fail single allocations */
        if (!no_memory) alloc_every = 0;
        nobj = 0;
        for (int i = 0; i < iters; i++) {
            step();
            if (check && (i + 1) % check == 0 && !same_as_full_redraw()) {
                printf("seed %u, round %d, step %d\n", (unsigned)seed, round, i);
                return 1;
            }
            if (!compare) continue;
            if (i % 5 == 4) { mui_refresh(); irq(NULL); add_picture(); add(rng); }
            if ((i + 1) % every == 0) printf("round %d, step %d: %016llx\n", round, i, (unsigned long long)sum);
        }
        alloc_budget = -1;
        alloc_every = 0;
        mui_refresh();
        if (mui_refresh_step()) { puts("refresh left work pending"); return 1; }
        mui_deinit();
        if (alloc_live) { printf("%ld blocks leaked\n", alloc_live); return 1; }
        memset(&tx, 0, sizeof tx);
        memset(&rx, 0, sizeof rx);
    }
    if (argc == 4) printf("rounds=%d flushes=%d created=%d deleted=%d peak_objects=%d\n", n_rounds, n_flush, n_created, n_deleted, n_peak);
    return 0;
}
