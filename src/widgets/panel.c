/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_PANEL

typedef struct {
    mui_obj_t o;
    mui_color_t color;
#if MUI_CFG_PANEL_NONE
    bool no_box;
#endif
} panel_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
#if MUI_CFG_PANEL_NONE
    if (((panel_t *)o)->no_box) return;
#endif
    mui_draw_box(c, r, mui_obj_style(o), ((panel_t *)o)->color);
}
static const mui_class_t cls = { .draw = draw };

bool mui_is_panel(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_panel_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(panel_t));
    if (o) ((panel_t *)o)->color = mui_style()->surface;
    return o;
}
void mui_panel_set_color(mui_obj_t *o, mui_color_t color)
{
    if (!mui_is_panel(o)) return;
    ((panel_t *)o)->color = color;
    mui_obj_invalidate(o);
}
#if MUI_CFG_PANEL_NONE
void mui_panel_set_box(mui_obj_t *o, bool on)
{
    if (!mui_is_panel(o)) return;
    ((panel_t *)o)->no_box = !on;
#if MUI_CFG_TOUCH_THROUGH
    o->touch = (uint8_t)(on ? o->touch & ~MUI_TOUCH_EMPTY : o->touch | MUI_TOUCH_EMPTY);
#endif
    mui_obj_invalidate(o);
}
bool mui_panel_box(const mui_obj_t *o)
{
    return mui_is_panel(o) && !((const panel_t *)o)->no_box;
}
#endif

#else
typedef int mui_unused_t;
#endif
