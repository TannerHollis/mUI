#include "../mg_internal.h"

#if MG_USE_SCROLLVIEW

typedef struct {
    mg_obj_t o;
    mg_obj_t *bar;
    int16_t x, y;
    bool scrolling;
#if MG_CFG_KINETIC
    mg_kinetic_t kin;
#endif
} view_t;

/* furthest child edge, in unscrolled coordinates */
static void content(const mg_obj_t *o, int *w, int *h)
{
    const view_t *v = (const view_t *)o;
    *w = *h = 0;
    for (const mg_obj_t *c = o->child; c; c = c->next) {
        if (c->flags & MG_F_HIDDEN) continue;
        *w = mg_max16(*w, c->rect.x + v->x + c->rect.w);
        *h = mg_max16(*h, c->rect.y + v->y + c->rect.h);
    }
}

static void sync_bar(mg_obj_t *o, int content_h)
{
#if MG_USE_SCROLLBAR
    view_t *v = (view_t *)o;
    mg_scrollbar_set_range(v->bar, (int16_t)content_h, o->rect.h);
    mg_scrollbar_set(v->bar, v->y);
#else
    (void)o; (void)content_h;
#endif
}

void mg_scrollview_set_offset(mg_obj_t *o, int16_t x, int16_t y)
{
    view_t *v = (view_t *)o;
    int w, h;
    if (!mg_is_scrollview(o)) return;
    content(o, &w, &h);
    x = mg_clamp16(x, 0, w > o->rect.w ? w - o->rect.w : 0);
    y = mg_clamp16(y, 0, h > o->rect.h ? h - o->rect.h : 0);
    if (x != v->x || y != v->y) {
        /* move the children themselves, so drawing and hit tests need no offset */
        for (mg_obj_t *c = o->child; c; c = c->next) {
            c->rect.x = (int16_t)(c->rect.x + v->x - x);
            c->rect.y = (int16_t)(c->rect.y + v->y - y);
        }
        v->x = x;
        v->y = y;
        mg_obj_invalidate(o);
    }
    sync_bar(o, h);
}

void mg_scrollview_offset(const mg_obj_t *o, int16_t *x, int16_t *y)
{
    const view_t *v = (const view_t *)o;
    if (x) *x = mg_is_scrollview(o) ? v->x : 0;
    if (y) *y = mg_is_scrollview(o) ? v->y : 0;
}

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    view_t *v = (view_t *)o;
    switch (in->type) {
    case MG_IN_PRESS:
#if MG_CFG_KINETIC
        mg_kin_press(&v->kin);
#endif
        v->scrolling = false;
        return true;
    case MG_IN_DRAG:
        /* small jitter must not steal a press from a child */
        if (in->travel >= 6) v->scrolling = true;
        if (!v->scrolling) return false;
#if MG_CFG_KINETIC
        mg_kin_drag(&v->kin, in->dy);
#endif
        mg_scrollview_set_offset(o, (int16_t)(v->x - in->dx), (int16_t)(v->y - in->dy));
        return true;
    case MG_IN_WHEEL:
        mg_scrollview_set_offset(o, v->x, (int16_t)(v->y - in->dy * 20));
        return true;
    case MG_IN_RELEASE:
#if MG_CFG_KINETIC
        if (v->scrolling) mg_kin_release(&v->kin);
#endif
        v->scrolling = false;
        return true;
    default:
        return false;
    }
}
#if MG_CFG_KINETIC
static void tick(mg_obj_t *o, uint32_t ms)
{
    view_t *v = (view_t *)o;
    int d = mg_kin_step(&v->kin, ms);
    if (!d) return;
    int16_t before = v->y;
    mg_scrollview_set_offset(o, v->x, (int16_t)(v->y - d));
    if (v->y == before) mg_kin_stop(&v->kin);      /* it hit an end */
}
#endif
static void layout(mg_obj_t *o) { mg_scrollview_set_offset(o, ((view_t *)o)->x, ((view_t *)o)->y); }
static void forget(mg_obj_t *o, const mg_obj_t *dead)
{
    if (((view_t *)o)->bar == dead) ((view_t *)o)->bar = NULL;
}
static const mg_class_t cls = { .input = input, .layout = layout, .forget = forget
#if MG_CFG_KINETIC
                                , .tick = tick
#endif
                              };

bool mg_is_scrollview(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_scrollview_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(view_t));
    mg_obj_set_size(o, 100, 100);
    return o;
}
#if MG_USE_SCROLLBAR
void mg_scrollview_set_bar(mg_obj_t *view, mg_obj_t *bar)
{
    if (!mg_is_scrollview(view) || (bar && !mg_is_scrollbar(bar))) return;
    ((view_t *)view)->bar = bar;
    mg_scrollbar_link(bar, view);
    mg_request_layout();
}
#endif

#else
typedef int mg_unused_t;
#endif
