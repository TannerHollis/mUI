#include "../mg_internal.h"

#if MG_USE_DIALOG

#define PAD 8
#define GAP 4
#define MAX_BUTTONS 6

typedef struct { mg_obj_t o; int8_t choice; } dialog_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    const mg_style_t *s = mg_obj_style(o);
    mg_draw_box(c, r, s, s->surface);
}

/* Esc hides a popup without a button press. The next tick ends the dialog. */
static void tick(mg_obj_t *o, uint32_t ms)
{
    (void)ms;
    if (!(o->flags & MG_F_HIDDEN)) return;
    ((dialog_t *)o)->choice = -1;
    mg_emit(o, MG_EV_CLICKED);
    mg_obj_delete(o);
}
static const mg_class_t cls = { .draw = draw, .tick = tick };

bool mg_is_dialog(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

static void on_button(mg_obj_t *button, mg_event_t ev, void *user)
{
    mg_obj_t *d = button->parent;
    if (ev != MG_EV_CLICKED || !d || !mg_is_dialog(d)) return;
    ((dialog_t *)d)->choice = (int8_t)(uintptr_t)user;
    mg_emit(d, MG_EV_CLICKED);
    ((dialog_t *)d)->choice = -1;
    mg_obj_delete(d);
}

mg_obj_t *mg_dialog_create(const char *title, const char *message, const char *const *buttons, uint8_t count)
{
    mg_obj_t *screen = mg_screen();
    if (!buttons || !count) return NULL;
    if (count > MAX_BUTTONS) count = MAX_BUTTONS;
    mg_obj_t *o = mg_obj_new(screen, &cls, sizeof(dialog_t));
    if (!o) return NULL;
    ((dialog_t *)o)->choice = -1;

    int w = screen->rect.w - 2 * PAD;
    if (w > 220) w = 220;
    int inner = w - 2 * PAD, y = PAD;
    bool ok = true;
    if (title) {
        mg_obj_t *t = mg_label_create(o, title);
        ok = t != NULL;
        if (t) {
            mg_obj_set_pos(t, PAD, (int16_t)y);
            mg_label_set_color(t, mg_obj_style(o)->accent);
            y += t->rect.h + GAP;
        }
    }
    if (ok && message) {
        mg_obj_t *m = mg_label_create(o, message);
        ok = m != NULL;
        if (m) {
            mg_obj_set_pos(m, PAD, (int16_t)y);
            mg_obj_set_size(m, (int16_t)inner, 1);
            mg_label_set_wrap(m, MG_WRAP_WORDS);               /* sets the height */
            y += m->rect.h + PAD;
        }
    }
    int bw = (inner - GAP * (count - 1)) / count, bh = mg_row_height() + 4;
    mg_obj_t *first = NULL;
    for (int i = 0; ok && i < count; i++) {
        mg_obj_t *b = mg_button_create(o, buttons[i]);
        ok = b != NULL;
        if (!b) break;
        mg_obj_set_pos(b, (int16_t)(PAD + i * (bw + GAP)), (int16_t)y);
        mg_obj_set_size(b, (int16_t)bw, (int16_t)bh);
        mg_obj_set_callback(b, on_button, (void *)(uintptr_t)i);
        if (!first) first = b;
    }
    if (!ok) { mg_obj_delete(o); return NULL; }
    y += bh + PAD;

    mg_obj_set_size(o, (int16_t)w, (int16_t)y);
    int top = (screen->rect.h - y) / 2;
    mg_obj_set_pos(o, (int16_t)((screen->rect.w - w) / 2), (int16_t)(top > 0 ? top : 0));   /* never above the screen */
    mg_popup_set(o);
    mg_focus(first);
    return o;
}

int8_t mg_dialog_choice(const mg_obj_t *o) { return mg_is_dialog(o) ? ((const dialog_t *)o)->choice : -1; }

#else
typedef int mg_unused_t;
#endif
