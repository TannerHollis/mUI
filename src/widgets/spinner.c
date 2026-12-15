#include "../mg_internal.h"

#if MG_USE_SPINNER

#define SWEEP 90

typedef struct { mg_obj_t o; uint16_t period, phase_ms; } spinner_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    spinner_t *s = (spinner_t *)o;
    const mg_style_t *st = mg_obj_style(o);
    int radius = (r.w < r.h ? r.w : r.h) / 2, width = radius / 4 > 2 ? radius / 4 : 2;
    int angle = s->period ? (int)((uint32_t)s->phase_ms * 360u / s->period) : 0;
    mg_draw_arc(c, r, 0, 360, (uint8_t)width, st->control);
    mg_draw_arc(c, r, (int16_t)angle, SWEEP, (uint8_t)width, mg_widget_color(o, st->accent));
}

static void tick(mg_obj_t *o, uint32_t ms)
{
    spinner_t *s = (spinner_t *)o;
    if (o->flags & MG_F_GONE) return;
    s->phase_ms = (uint16_t)((s->phase_ms + ms) % s->period);
    mg_obj_invalidate(o);
}
static const mg_class_t cls = { .draw = draw, .tick = tick };

bool mg_is_spinner(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_spinner_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(spinner_t));
    if (!o) return NULL;
    ((spinner_t *)o)->period = 1000;
    mg_obj_set_size(o, 32, 32);
    return o;
}
void mg_spinner_set_period(mg_obj_t *o, uint16_t ms)
{
    spinner_t *s = (spinner_t *)o;
    if (!mg_is_spinner(o)) return;
    s->period = ms ? ms : 1;
    s->phase_ms = (uint16_t)(s->phase_ms % s->period);
}

#else
typedef int mg_unused_t;
#endif
