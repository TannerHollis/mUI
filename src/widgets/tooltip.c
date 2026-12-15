#include "../mg_internal.h"

#if MG_USE_TOOLTIP

typedef struct {
    mg_obj_t o;
    const mg_obj_t *target;
    const char *text;
    uint16_t delay, waited;
} tip_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    const mg_style_t *s = mg_obj_style(o);
    mg_draw_fill(c, r, s->text);
    mg_draw_text_in(c, r, NULL, ((tip_t *)o)->text, s->surface, 1);
}
static void tick(mg_obj_t *o, uint32_t ms)
{
    tip_t *t = (tip_t *)o;
    if (!t->target || !mg_hovering(t->target)) {
        t->waited = 0;
        mg_obj_set_hidden(o, true);
        return;
    }
    if (!(o->flags & MG_F_HIDDEN)) return;
    uint32_t w = t->waited + ms;
    t->waited = (uint16_t)(w > t->delay ? t->delay : w);
    if (w < t->delay) return;
    mg_rect_t r = mg_obj_screen_rect(t->target), scr = mg_screen()->rect;
    int y = r.y + r.h + 2;
    if (y + o->rect.h > scr.h) y = r.y - o->rect.h - 2;
    mg_obj_set_pos(o, mg_clamp16(r.x, 0, scr.w - o->rect.w), (int16_t)y);
    mg_obj_set_hidden(o, false);
}
static void forget(mg_obj_t *o, const mg_obj_t *dead)
{
    if (((tip_t *)o)->target == dead) ((tip_t *)o)->target = NULL;
}
static const mg_class_t cls = { .draw = draw, .tick = tick, .forget = forget };

bool mg_is_tooltip(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_tooltip_create(mg_obj_t *target, const char *text, uint16_t delay_ms)
{
    if (!target) return NULL;
    mg_obj_t *o = mg_obj_new(mg_screen(), &cls, sizeof(tip_t));
    if (!o) return NULL;
    tip_t *t = (tip_t *)o;
    t->target = target;
    t->text = text;
    t->delay = delay_ms;
    o->flags |= MG_F_OVERLAY | MG_F_HIDDEN;
    mg_obj_set_size(o, (int16_t)(mg_text_width(mg_style()->font, text) + 8), mg_row_height());
    return o;
}

#else
typedef int mg_unused_t;
#endif
