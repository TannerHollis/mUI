#include "../mg_internal.h"

#if MG_USE_TOGGLE

typedef struct { mg_obj_t o; bool on; } toggle_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    const mg_style_t *s = mg_obj_style(o);
    bool on = ((toggle_t *)o)->on;
    int knob = r.h - 4;
    mg_draw_round(c, r, (int16_t)(r.h / 2), mg_widget_color(o, on ? s->accent : s->control));
    mg_draw_round(c, mg_rect(on ? r.x + r.w - knob - 2 : r.x + 2, r.y + 2, knob, knob), (int16_t)(knob / 2), s->surface);
}
static bool input(mg_obj_t *o, const mg_input_t *in)
{
    if (in->type == MG_IN_PRESS) return true;
    if ((in->type == MG_IN_RELEASE && in->inside) || (in->type == MG_IN_KEY && in->key == MG_KEY_ENTER)) {
        ((toggle_t *)o)->on = !((toggle_t *)o)->on;
        mg_obj_invalidate(o);
        mg_emit(o, MG_EV_CHANGED);
        return true;
    }
    return false;
}
static const mg_class_t cls = { .draw = draw, .input = input, .focus = MG_FOCUS_CLICK };

bool mg_is_toggle(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_toggle_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(toggle_t));
    mg_obj_set_size(o, 40, 20);
    return o;
}
void mg_toggle_set(mg_obj_t *o, bool on)
{
    if (!mg_is_toggle(o)) return;
    ((toggle_t *)o)->on = on;
    mg_obj_invalidate(o);
}
bool mg_toggle_on(const mg_obj_t *o) { return mg_is_toggle(o) && ((const toggle_t *)o)->on; }

#else
typedef int mg_unused_t;
#endif
