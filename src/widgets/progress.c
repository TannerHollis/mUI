#include "../mg_internal.h"

#if MG_USE_PROGRESS

typedef struct { mg_obj_t o; int16_t percent; } progress_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    const mg_style_t *s = mg_obj_style(o);
    if (s->outline) {           /* two-color styles: a frame with a solid bar inside */
        mg_draw_frame(c, r, s->control);
        mg_draw_fill(c, mg_rect(r.x + 2, r.y + 2, (int32_t)(r.w - 4) * ((progress_t *)o)->percent / 100, r.h - 4),
                     mg_widget_color(o, s->accent));
        return;
    }
    mg_draw_round(c, r, s->radius, s->control);
    r.w = (int16_t)((int32_t)r.w * ((progress_t *)o)->percent / 100);
    mg_draw_round(c, r, s->radius, mg_widget_color(o, s->accent));
}
static const mg_class_t cls = { .draw = draw };

bool mg_is_progress(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_progress_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(progress_t));
    mg_obj_set_size(o, 100, 10);
    return o;
}
int16_t mg_progress_value(const mg_obj_t *o) { return mg_is_progress(o) ? ((const progress_t *)o)->percent : 0; }
void mg_progress_set(mg_obj_t *o, int16_t percent)
{
    progress_t *p = (progress_t *)o;
    percent = mg_clamp16(percent, 0, 100);
    if (!mg_is_progress(o) || p->percent == percent) return;
    p->percent = percent;
    mg_obj_invalidate(o);
}

#else
typedef int mg_unused_t;
#endif
