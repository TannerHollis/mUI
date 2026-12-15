#include "../mg_internal.h"

#if MG_USE_PANEL

typedef struct { mg_obj_t o; mg_color_t color; } panel_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    mg_draw_round(c, r, mg_style()->radius, ((panel_t *)o)->color);
}
static const mg_class_t cls = { .draw = draw };

bool mg_is_panel(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_panel_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(panel_t));
    if (o) ((panel_t *)o)->color = mg_style()->surface;
    return o;
}
void mg_panel_set_color(mg_obj_t *o, mg_color_t color)
{
    if (!mg_is_panel(o)) return;
    ((panel_t *)o)->color = color;
    mg_obj_invalidate(o);
}

#else
typedef int mg_unused_t;
#endif
