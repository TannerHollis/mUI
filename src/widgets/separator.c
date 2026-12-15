#include "../mg_internal.h"

#if MG_USE_SEPARATOR

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    (void)o;
    if (r.w >= r.h) mg_draw_fill(c, mg_rect(r.x, r.y + r.h / 2, r.w, 1), mg_style()->control);
    else mg_draw_fill(c, mg_rect(r.x + r.w / 2, r.y, 1, r.h), mg_style()->control);
}
static const mg_class_t cls = { .draw = draw };

bool mg_is_separator(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_separator_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(mg_obj_t));
    mg_obj_set_size(o, 100, 5);
    return o;
}

#else
typedef int mg_unused_t;
#endif
