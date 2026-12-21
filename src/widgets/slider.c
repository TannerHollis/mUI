/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_SLIDER

typedef mui_ranged_t slider_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const mui_style_t *st = mui_obj_style(o);
    const int knob = r.h, x = mui_ranged_part(o, r.w - knob);
    mui_color_t accent = mui_widget_color(o, st->accent);
    mui_draw_fill_at(c, r.x, r.y + r.h / 2 - 2, r.w, 4, st->control);
    mui_draw_fill_at(c, r.x, r.y + r.h / 2 - 2, x + knob / 2, 4, accent);
    mui_draw_round(c, mui_rect(r.x + x, r.y, knob, r.h), (int16_t)(knob / 2), accent);
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    const mui_rect_t r = mui_obj_screen_rect(o);
    const int usable = r.w - r.h;
    return mui_ranged_input(o, in, mui_clamp16(in->x - r.x - r.h / 2, 0, usable > 0 ? usable : 0), usable);
}
static const mui_class_t cls = { .draw = draw, .input = input, .focus = MUI_FOCUS_ADJUST };

bool mui_is_slider(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_slider_create(mui_obj_t *parent, int16_t min, int16_t max)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(slider_t));
    if (!o) return NULL;
    slider_t *s = (slider_t *)o;
    s->min = s->value = min;
    s->max = max > min ? max : min;
    mui_obj_set_size(o, 120, 16);
    return o;
}
void mui_slider_set(mui_obj_t *o, int16_t value)
{
    if (mui_is_slider(o)) mui_ranged_set(o, value);
}
int16_t mui_slider_value(const mui_obj_t *o) { return mui_is_slider(o) ? ((const slider_t *)o)->value : 0; }

#else
typedef int mui_unused_t;
#endif
