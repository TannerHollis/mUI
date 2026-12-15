#include "../mg_internal.h"

#if MG_USE_ARC

typedef struct {
    mg_obj_t o;
    int16_t min, max, value, start, sweep;
    uint8_t width;
    bool readonly;
} arc_t;

static int radius_of(const mg_obj_t *o) { return (o->rect.w < o->rect.h ? o->rect.w : o->rect.h) / 2; }

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    arc_t *a = (arc_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    int span = a->max - a->min, rad = radius_of(o);
    int fill = span > 0 ? (int)((int32_t)a->sweep * (a->value - a->min) / span) : 0;
    mg_color_t accent = mg_widget_color(o, s->accent);
    mg_draw_arc(c, r, a->start, a->sweep, a->width, s->control);
    mg_draw_arc(c, r, a->start, (int16_t)fill, a->width, accent);
    if (!a->readonly) {
        int mid = rad - a->width / 2, kr = a->width / 2 + 2;
        int kx = r.x + r.w / 2 + (mid * mg_cos4096(a->start + fill)) / 4096;
        int ky = r.y + r.h / 2 + (mid * mg_sin4096(a->start + fill)) / 4096;
        mg_draw_round(c, mg_rect(kx - kr, ky - kr, 2 * kr, 2 * kr), (int16_t)kr, accent);
    }
}

static void change(mg_obj_t *o, int v)
{
    arc_t *a = (arc_t *)o;
    int16_t value = mg_clamp16(v, a->min, a->max);
    if (value == a->value) return;
    a->value = value;
    mg_obj_invalidate(o);
    mg_emit(o, MG_EV_CHANGED);
}

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    arc_t *a = (arc_t *)o;
    if (a->readonly) return false;
    if (in->type == MG_IN_PRESS || in->type == MG_IN_DRAG) {
        mg_rect_t r = mg_obj_screen_rect(o);
        int angle = mg_angle_of(in->x - (r.x + r.w / 2), in->y - (r.y + r.h / 2));
        int rel = (angle - a->start % 360 + 720) % 360;
        if (rel > a->sweep) rel = rel > a->sweep + (360 - a->sweep) / 2 ? 0 : a->sweep;   /* the gap: nearest end */
        if (a->sweep > 0) change(o, a->min + ((int32_t)rel * (a->max - a->min) + a->sweep / 2) / a->sweep);
        return true;
    }
    if (in->type == MG_IN_KEY) {
        int step = (a->max - a->min) / 20;
        if (!step) step = 1;
        if (in->key == MG_KEY_LEFT || in->key == MG_KEY_DOWN) { change(o, a->value - step); return true; }
        if (in->key == MG_KEY_RIGHT || in->key == MG_KEY_UP) { change(o, a->value + step); return true; }
        return false;
    }
    return in->type == MG_IN_RELEASE;
}
static const mg_class_t cls = { .draw = draw, .input = input, .focus = MG_FOCUS_ADJUST };

bool mg_is_arc(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_arc_create(mg_obj_t *parent, int16_t min, int16_t max)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(arc_t));
    if (!o) return NULL;
    arc_t *a = (arc_t *)o;
    a->min = min;
    a->max = max > min ? max : min;
    a->value = min;
    a->start = 135;
    a->sweep = 270;
    a->width = 8;
    mg_obj_set_size(o, 80, 80);
    return o;
}
void mg_arc_set(mg_obj_t *o, int16_t value)
{
    arc_t *a = (arc_t *)o;
    if (!mg_is_arc(o)) return;
    a->value = mg_clamp16(value, a->min, a->max);
    mg_obj_invalidate(o);
}
int16_t mg_arc_value(const mg_obj_t *o) { return mg_is_arc(o) ? ((const arc_t *)o)->value : 0; }
void mg_arc_set_angles(mg_obj_t *o, int16_t start, int16_t sweep)
{
    arc_t *a = (arc_t *)o;
    if (!mg_is_arc(o)) return;
    a->start = (int16_t)(((start % 360) + 360) % 360);
    a->sweep = mg_clamp16(sweep, 0, 360);
    mg_obj_invalidate(o);
}
void mg_arc_set_width(mg_obj_t *o, uint8_t width)
{
    if (!mg_is_arc(o)) return;
    ((arc_t *)o)->width = width ? width : 1;
    mg_obj_invalidate(o);
}
void mg_arc_set_readonly(mg_obj_t *o, bool readonly)
{
    if (!mg_is_arc(o)) return;
    ((arc_t *)o)->readonly = readonly;
    mg_obj_invalidate(o);
}

#else
typedef int mg_unused_t;
#endif
