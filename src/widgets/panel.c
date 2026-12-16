#include "../mg_internal.h"

#if MG_USE_PANEL

typedef struct {
    mg_obj_t o;
    mg_color_t color;
#if MG_CFG_PANEL_NONE
    bool no_box;
#endif
} panel_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
#if MG_CFG_PANEL_NONE
    if (((panel_t *)o)->no_box) return;
#endif
    mg_draw_box(c, r, mg_obj_style(o), ((panel_t *)o)->color);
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
#if MG_CFG_PANEL_NONE
void mg_panel_set_box(mg_obj_t *o, bool on)
{
    if (!mg_is_panel(o)) return;
    ((panel_t *)o)->no_box = !on;
    mg_obj_invalidate(o);
}
bool mg_panel_box(const mg_obj_t *o)
{
    return mg_is_panel(o) && !((const panel_t *)o)->no_box;
}
#endif

#else
typedef int mg_unused_t;
#endif
