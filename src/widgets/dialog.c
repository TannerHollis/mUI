/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_DIALOG

#define PAD 8
#define GAP 4
#define MAX_BUTTONS 6

typedef struct { mui_obj_t o; int8_t choice; } dialog_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const mui_style_t *s = mui_obj_style(o);
    mui_draw_box(c, r, s, s->surface);
}

/* Esc hides a popup without a button press. The next tick ends the dialog. */
static void tick(mui_obj_t *o, uint32_t ms)
{
    (void)ms;
    if (!(o->flags & MUI_F_HIDDEN)) return;
    ((dialog_t *)o)->choice = -1;
    mui_emit(o, MUI_EV_CLICKED);
    mui_obj_delete(o);
}
/* A click on a dialog means a choice, so the clicks of its children stay inside. */
static const mui_class_t cls = { .draw = draw, .tick = tick, .closed = true };

bool mui_is_dialog(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

static void on_button(mui_obj_t *button, mui_event_t ev, void *user)
{
    mui_obj_t *d = button->parent;
    if (ev != MUI_EV_CLICKED || !d || !mui_is_dialog(d)) return;
    ((dialog_t *)d)->choice = (int8_t)(uintptr_t)user;
    mui_emit(d, MUI_EV_CLICKED);
    ((dialog_t *)d)->choice = -1;
    mui_obj_delete(d);
}

mui_obj_t *mui_dialog_create(const char *title, const char *message, const char *const *buttons, uint8_t count)
{
    mui_obj_t *screen = mui_screen();
    if (!buttons || !count) return NULL;
    if (count > MAX_BUTTONS) count = MAX_BUTTONS;
    mui_obj_t *o = mui_obj_new(screen, &cls, sizeof(dialog_t));
    if (!o) return NULL;
    ((dialog_t *)o)->choice = -1;

    int w = screen->rect.w - 2 * PAD;
    if (w > 220) w = 220;
    int inner = w - 2 * PAD, y = PAD;
    bool ok = true;
    if (title) {
        mui_obj_t *t = mui_label_create(o, title);
        ok = t != NULL;
        if (t) {
            mui_obj_set_pos(t, PAD, (int16_t)y);
            mui_label_set_color(t, mui_obj_style(o)->accent);
            y += t->rect.h + GAP;
        }
    }
    if (ok && message) {
        mui_obj_t *m = mui_label_create(o, message);
        ok = m != NULL;
        if (m) {
            mui_obj_set_pos(m, PAD, (int16_t)y);
            mui_obj_set_size(m, (int16_t)inner, 1);
            mui_label_set_wrap(m, MUI_WRAP_WORDS);             /* sets the height */
            y += m->rect.h + PAD;
        }
    }
    int bw = (inner - GAP * (count - 1)) / count, bh = mui_row_height() + 4;
    mui_obj_t *first = NULL;
    for (int i = 0; ok && i < count; i++) {
        mui_obj_t *b = mui_button_create(o, buttons[i]);
        ok = b != NULL;
        if (!b) break;
        mui_obj_set_pos(b, (int16_t)(PAD + i * (bw + GAP)), (int16_t)y);
        mui_obj_set_size(b, (int16_t)bw, (int16_t)bh);
        mui_obj_set_callback(b, on_button, (void *)(uintptr_t)i);
        if (!first) first = b;
    }
    if (!ok) { mui_obj_delete(o); return NULL; }
    y += bh + PAD;

    mui_obj_set_size(o, (int16_t)w, (int16_t)y);
    int top = (screen->rect.h - y) / 2;
    mui_obj_set_pos(o, (int16_t)((screen->rect.w - w) / 2), (int16_t)(top > 0 ? top : 0));  /* never above the screen */
    mui_popup_set(o);
    mui_focus(first);
    return o;
}

int8_t mui_dialog_choice(const mui_obj_t *o) { return mui_is_dialog(o) ? ((const dialog_t *)o)->choice : -1; }

#else
typedef int mui_unused_t;
#endif
