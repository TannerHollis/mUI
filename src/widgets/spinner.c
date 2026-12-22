/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_SPINNER

#define SWEEP 90

typedef struct { mui_obj_t o; uint16_t period, phase_ms; } spinner_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    spinner_t *s = (spinner_t *)o;
    const mui_style_t *st = mui_obj_style(o);
    int radius = (r.w < r.h ? r.w : r.h) / 2, width = radius / 4 > 2 ? radius / 4 : 2;
    int angle = s->period ? (int)((uint32_t)s->phase_ms * 360u / s->period) : 0;
    mui_draw_arc(c, r, 0, 360, (uint8_t)width, st->control);
    mui_draw_arc(c, r, (int16_t)angle, SWEEP, (uint8_t)width, mui_widget_color(o, st->accent));
}

static void tick(mui_obj_t *o, uint32_t ms)
{
    spinner_t *s = (spinner_t *)o;
    if (o->flags & MUI_F_GONE) return;
    s->phase_ms = (uint16_t)((s->phase_ms + ms) % s->period);
    mui_obj_invalidate(o);
}
static const mui_class_t cls = { .through = true, .draw = draw, .tick = tick };

bool mui_is_spinner(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_spinner_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(spinner_t));
    if (!o) return NULL;
    ((spinner_t *)o)->period = 1000;
    mui_obj_set_size(o, 32, 32);
    return o;
}
void mui_spinner_set_period(mui_obj_t *o, uint16_t ms)
{
    spinner_t *s = (spinner_t *)o;
    if (!mui_is_spinner(o)) return;
    s->period = ms ? ms : 1;
    s->phase_ms = (uint16_t)(s->phase_ms % s->period);
    mui_obj_invalidate(o);              /* the angle depends on the period */
}

#else
typedef int mui_unused_t;
#endif
