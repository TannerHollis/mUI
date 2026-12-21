/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_PROGRESS

typedef struct { mui_obj_t o; int16_t percent; } progress_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const mui_style_t *s = mui_obj_style(o);
    if (s->outline) {           /* two-color styles: a frame with a solid bar inside */
        mui_draw_frame(c, r, s->control);
        mui_draw_fill(c, mui_rect(r.x + 2, r.y + 2, (int32_t)(r.w - 4) * ((progress_t *)o)->percent / 100, r.h - 4),
                      mui_widget_color(o, s->accent));
        return;
    }
    mui_draw_round(c, r, s->radius, s->control);
    r.w = (int16_t)((int32_t)r.w * ((progress_t *)o)->percent / 100);
    mui_draw_round(c, r, s->radius, mui_widget_color(o, s->accent));
}
static const mui_class_t cls = { .through = true, .draw = draw };

bool mui_is_progress(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_progress_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(progress_t));
    mui_obj_set_size(o, 100, 10);
    return o;
}
int16_t mui_progress_value(const mui_obj_t *o) { return mui_is_progress(o) ? ((const progress_t *)o)->percent : 0; }
void mui_progress_set(mui_obj_t *o, int16_t percent)
{
    progress_t *p = (progress_t *)o;
    percent = mui_clamp16(percent, 0, 100);
    if (!mui_is_progress(o) || p->percent == percent) return;
    p->percent = percent;
    mui_obj_invalidate(o);
}

#else
typedef int mui_unused_t;
#endif
