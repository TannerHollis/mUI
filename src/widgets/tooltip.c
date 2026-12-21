/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_TOOLTIP

typedef struct {
    mui_obj_t o;
    const mui_obj_t *target;
    const char *text;
    uint16_t delay, waited;
} tip_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const mui_style_t *s = mui_obj_style(o);
    mui_draw_fill(c, r, s->text);
    mui_draw_text_in(c, r, NULL, ((tip_t *)o)->text, s->surface, 1);
}
static void tick(mui_obj_t *o, uint32_t ms)
{
    tip_t *t = (tip_t *)o;
    if (!t->target || !mui_hovering(t->target)) {
        t->waited = 0;
        mui_obj_set_hidden(o, true);
        return;
    }
    if (!(o->flags & MUI_F_HIDDEN)) return;
    uint32_t w = t->waited + ms;
    t->waited = (uint16_t)(w > t->delay ? t->delay : w);
    if (w < t->delay) return;
    mui_rect_t r = mui_obj_screen_rect(t->target), scr = mui_screen()->rect;
    int y = r.y + r.h + 2;
    if (y + o->rect.h > scr.h) y = r.y - o->rect.h - 2;
    mui_obj_set_pos(o, mui_clamp16(r.x, 0, scr.w - o->rect.w), (int16_t)y);
    mui_obj_set_hidden(o, false);
}
static void forget(mui_obj_t *o, const mui_obj_t *dead)
{
    if (((tip_t *)o)->target == dead) ((tip_t *)o)->target = NULL;
}
static const mui_class_t cls = { .draw = draw, .tick = tick, .forget = forget };

bool mui_is_tooltip(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_tooltip_create(mui_obj_t *target, const char *text, uint16_t delay_ms)
{
    if (!target) return NULL;
    mui_obj_t *o = mui_obj_new(mui_screen(), &cls, sizeof(tip_t));
    if (!o) return NULL;
    tip_t *t = (tip_t *)o;
    t->target = target;
#if MUI_CFG_TOUCH_THROUGH
    if (!(target->touch & ~MUI_TOUCH_EMPTY)) mui_obj_set_touch(target, MUI_TOUCH_BLOCK);    /* so that it sees the pointer */
#endif
    t->text = text;
    t->delay = delay_ms;
    o->flags |= MUI_F_OVERLAY | MUI_F_HIDDEN;
    mui_obj_set_size(o, (int16_t)(mui_text_width(mui_style()->font, text) + 8), mui_row_height());
    return o;
}

#else
typedef int mui_unused_t;
#endif
