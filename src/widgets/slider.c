/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_SLIDER

typedef struct { mui_obj_t o; int16_t min, max, value; } slider_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    slider_t *s = (slider_t *)o;
    const mui_style_t *st = mui_obj_style(o);
    int knob = r.h, span = s->max - s->min;
    int x = span ? (int)((int32_t)(r.w - knob) * (s->value - s->min) / span) : 0;
    mui_color_t accent = mui_widget_color(o, st->accent);
    mui_draw_fill(c, mui_rect(r.x, r.y + r.h / 2 - 2, r.w, 4), st->control);
    mui_draw_fill(c, mui_rect(r.x, r.y + r.h / 2 - 2, x + knob / 2, 4), accent);
    mui_draw_round(c, mui_rect(r.x + x, r.y, knob, r.h), (int16_t)(knob / 2), accent);
}

static void change(mui_obj_t *o, int32_t v)
{
    slider_t *s = (slider_t *)o;
    int16_t value = mui_clamp16((int)v, s->min, s->max);
    if (value == s->value) return;
    s->value = value;
    mui_obj_invalidate(o);
    mui_emit(o, MUI_EV_CHANGED);
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    slider_t *s = (slider_t *)o;
    if (in->type == MUI_IN_PRESS || in->type == MUI_IN_DRAG) {
        mui_rect_t r = mui_obj_screen_rect(o);
        int32_t usable = r.w - r.h, pos = mui_clamp16(in->x - r.x - r.h / 2, 0, usable > 0 ? usable : 0);
        if (usable > 0) change(o, s->min + (pos * (s->max - s->min) + usable / 2) / usable);
        return true;
    }
    if (in->type == MUI_IN_KEY) {
        int step = (s->max - s->min) / 20;
        if (!step) step = 1;
        if (in->key == MUI_KEY_LEFT || in->key == MUI_KEY_DOWN) { change(o, s->value - step); return true; }
        if (in->key == MUI_KEY_RIGHT || in->key == MUI_KEY_UP) { change(o, s->value + step); return true; }
        return false;
    }
    return in->type == MUI_IN_RELEASE;
}
static const mui_class_t cls = { .draw = draw, .input = input, .focus = MUI_FOCUS_ADJUST };

bool mui_is_slider(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_slider_create(mui_obj_t *parent, int16_t min, int16_t max)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(slider_t));
    if (!o) return NULL;
    slider_t *s = (slider_t *)o;
    s->min = min;
    s->max = max > min ? max : min;
    s->value = min;
    mui_obj_set_size(o, 120, 16);
    return o;
}
void mui_slider_set(mui_obj_t *o, int16_t value)
{
    slider_t *s = (slider_t *)o;
    if (!mui_is_slider(o)) return;
    s->value = mui_clamp16(value, s->min, s->max);
    mui_obj_invalidate(o);
}
int16_t mui_slider_value(const mui_obj_t *o) { return mui_is_slider(o) ? ((const slider_t *)o)->value : 0; }

#else
typedef int mui_unused_t;
#endif
