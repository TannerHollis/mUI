/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_SEPARATOR

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    (void)o;
    if (r.w >= r.h) mui_draw_fill(c, mui_rect(r.x, r.y + r.h / 2, r.w, 1), mui_style()->control);
    else mui_draw_fill(c, mui_rect(r.x + r.w / 2, r.y, 1, r.h), mui_style()->control);
}
static const mui_class_t cls = { .through = true, .draw = draw };

bool mui_is_separator(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_separator_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(mui_obj_t));
    mui_obj_set_size(o, 100, 5);
    return o;
}

#else
typedef int mui_unused_t;
#endif
