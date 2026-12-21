/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_TOGGLE

typedef struct { mui_obj_t o; bool on; } toggle_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const mui_style_t *s = mui_obj_style(o);
    bool on = ((toggle_t *)o)->on;
    int knob = r.h - 4;
    mui_draw_round(c, r, (int16_t)(r.h / 2), mui_widget_color(o, on ? s->accent : s->control));
    mui_draw_round(c, mui_rect(on ? r.x + r.w - knob - 2 : r.x + 2, r.y + 2, knob, knob), (int16_t)(knob / 2), s->surface);
}
static bool input(mui_obj_t *o, const mui_input_t *in)
{
    if (in->type == MUI_IN_PRESS) return true;
    if ((in->type == MUI_IN_RELEASE && in->inside) || (in->type == MUI_IN_KEY && in->key == MUI_KEY_ENTER)) {
        ((toggle_t *)o)->on = !((toggle_t *)o)->on;
        mui_obj_invalidate(o);
        mui_emit(o, MUI_EV_CHANGED);
        return true;
    }
    return false;
}
static const mui_class_t cls = { .draw = draw, .input = input, .focus = MUI_FOCUS_CLICK };

bool mui_is_toggle(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_toggle_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(toggle_t));
    mui_obj_set_size(o, 40, 20);
    return o;
}
void mui_toggle_set(mui_obj_t *o, bool on)
{
    if (!mui_is_toggle(o)) return;
    ((toggle_t *)o)->on = on;
    mui_obj_invalidate(o);
}
bool mui_toggle_on(const mui_obj_t *o) { return mui_is_toggle(o) && ((const toggle_t *)o)->on; }

#else
typedef int mui_unused_t;
#endif
