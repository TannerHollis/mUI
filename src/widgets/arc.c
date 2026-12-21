/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_ARC

typedef struct {
    mui_ranged_t r;
    int16_t start, sweep;
    uint8_t width;
    bool readonly;
} arc_t;

static int radius_of(const mui_obj_t *o) { return (o->rect.w < o->rect.h ? o->rect.w : o->rect.h) / 2; }

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    arc_t *a = (arc_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    const int rad = radius_of(o), fill = mui_ranged_part(o, a->sweep);
    mui_color_t accent = mui_widget_color(o, s->accent);
    mui_draw_arc(c, r, a->start, a->sweep, a->width, s->control);
    mui_draw_arc(c, r, a->start, (int16_t)fill, a->width, accent);
    if (!a->readonly) {
        int mid = rad - a->width / 2, kr = a->width / 2 + 2;
        int kx = r.x + r.w / 2 + (mid * mui_cos4096(a->start + fill)) / 4096;
        int ky = r.y + r.h / 2 + (mid * mui_sin4096(a->start + fill)) / 4096;
        mui_draw_round(c, mui_rect(kx - kr, ky - kr, 2 * kr, 2 * kr), (int16_t)kr, accent);
    }
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    const arc_t *a = (const arc_t *)o;
    int rel = 0;
    if (a->readonly) return false;
    if (in->type == MUI_IN_PRESS || in->type == MUI_IN_DRAG) {
        mui_rect_t r = mui_obj_screen_rect(o);
        int angle = mui_angle_of(in->x - (r.x + r.w / 2), in->y - (r.y + r.h / 2));
        rel = (angle - a->start % 360 + 720) % 360;
        if (rel > a->sweep) rel = rel > a->sweep + (360 - a->sweep) / 2 ? 0 : a->sweep;   /* the gap: nearest end */
    }
    return mui_ranged_input(o, in, rel, a->sweep);
}
static const mui_class_t cls = { .draw = draw, .input = input, .focus = MUI_FOCUS_ADJUST };

bool mui_is_arc(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_arc_create(mui_obj_t *parent, int16_t min, int16_t max)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(arc_t));
    if (!o) return NULL;
    arc_t *a = (arc_t *)o;
    a->r.min = a->r.value = min;
    a->r.max = max > min ? max : min;
    a->start = 135;
    a->sweep = 270;
    a->width = 8;
    mui_obj_set_size(o, 80, 80);
    return o;
}
void mui_arc_set(mui_obj_t *o, int16_t value)
{
    if (mui_is_arc(o)) mui_ranged_set(o, value);
}
int16_t mui_arc_value(const mui_obj_t *o) { return mui_is_arc(o) ? ((const mui_ranged_t *)o)->value : 0; }
void mui_arc_set_angles(mui_obj_t *o, int16_t start, int16_t sweep)
{
    arc_t *a = (arc_t *)o;
    if (!mui_is_arc(o)) return;
    a->start = (int16_t)(((start % 360) + 360) % 360);
    a->sweep = mui_clamp16(sweep, 0, 360);
    mui_obj_invalidate(o);
}
void mui_arc_set_width(mui_obj_t *o, uint8_t width)
{
    if (!mui_is_arc(o)) return;
    ((arc_t *)o)->width = width ? width : 1;
    mui_obj_invalidate(o);
}
void mui_arc_set_readonly(mui_obj_t *o, bool readonly)
{
    if (!mui_is_arc(o)) return;
    ((arc_t *)o)->readonly = readonly;
    mui_obj_invalidate(o);
}

#else
typedef int mui_unused_t;
#endif
