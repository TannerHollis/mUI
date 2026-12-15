#include "../mg_internal.h"

#if MG_USE_PROGRESS

typedef struct { mg_obj_t o; int16_t percent; } progress_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    const mg_style_t *s = mg_style();
    mg_draw_round(c, r, s->radius, s->control);
    r.w = (int16_t)((int32_t)r.w * ((progress_t *)o)->percent / 100);
    mg_draw_round(c, r, s->radius, mg_widget_color(o, s->accent));
}
static const mg_class_t cls = { .draw = draw };

mg_obj_t *mg_progress_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(progress_t));
    mg_obj_set_size(o, 100, 10);
    return o;
}
void mg_progress_set(mg_obj_t *o, int16_t percent)
{
    progress_t *p = (progress_t *)o;
    percent = mg_clamp16(percent, 0, 100);
    if (!p || p->percent == percent) return;
    p->percent = percent;
    mg_obj_invalidate(o);
}

#else
typedef int mg_unused_t;
#endif
