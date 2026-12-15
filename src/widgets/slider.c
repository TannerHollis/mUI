#include "../mg_internal.h"

#if MG_USE_SLIDER

typedef struct { mg_obj_t o; int16_t min, max, value; } slider_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    slider_t *s = (slider_t *)o;
    const mg_style_t *st = mg_obj_style(o);
    int knob = r.h, span = s->max - s->min;
    int x = span ? (int)((int32_t)(r.w - knob) * (s->value - s->min) / span) : 0;
    mg_color_t accent = mg_widget_color(o, st->accent);
    mg_draw_fill(c, mg_rect(r.x, r.y + r.h / 2 - 2, r.w, 4), st->control);
    mg_draw_fill(c, mg_rect(r.x, r.y + r.h / 2 - 2, x + knob / 2, 4), accent);
    mg_draw_round(c, mg_rect(r.x + x, r.y, knob, r.h), (int16_t)(knob / 2), accent);
}

static void change(mg_obj_t *o, int32_t v)
{
    slider_t *s = (slider_t *)o;
    int16_t value = mg_clamp16((int)v, s->min, s->max);
    if (value == s->value) return;
    s->value = value;
    mg_obj_invalidate(o);
    mg_emit(o, MG_EV_CHANGED);
}

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    slider_t *s = (slider_t *)o;
    if (in->type == MG_IN_PRESS || in->type == MG_IN_DRAG) {
        mg_rect_t r = mg_obj_screen_rect(o);
        int32_t usable = r.w - r.h, pos = mg_clamp16(in->x - r.x - r.h / 2, 0, usable > 0 ? usable : 0);
        if (usable > 0) change(o, s->min + (pos * (s->max - s->min) + usable / 2) / usable);
        return true;
    }
    if (in->type == MG_IN_KEY) {
        int step = (s->max - s->min) / 20;
        if (!step) step = 1;
        if (in->key == MG_KEY_LEFT || in->key == MG_KEY_DOWN) { change(o, s->value - step); return true; }
        if (in->key == MG_KEY_RIGHT || in->key == MG_KEY_UP) { change(o, s->value + step); return true; }
        return false;
    }
    return in->type == MG_IN_RELEASE;
}
static const mg_class_t cls = { .draw = draw, .input = input, .focus = MG_FOCUS_ADJUST };

bool mg_is_slider(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_slider_create(mg_obj_t *parent, int16_t min, int16_t max)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(slider_t));
    if (!o) return NULL;
    slider_t *s = (slider_t *)o;
    s->min = min;
    s->max = max > min ? max : min;
    s->value = min;
    mg_obj_set_size(o, 120, 16);
    return o;
}
void mg_slider_set(mg_obj_t *o, int16_t value)
{
    slider_t *s = (slider_t *)o;
    if (!mg_is_slider(o)) return;
    s->value = mg_clamp16(value, s->min, s->max);
    mg_obj_invalidate(o);
}
int16_t mg_slider_value(const mg_obj_t *o) { return mg_is_slider(o) ? ((const slider_t *)o)->value : 0; }

#else
typedef int mg_unused_t;
#endif
