/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_SCROLLVIEW

typedef struct {
    mui_obj_t o;
    mui_obj_t *bar;
    int16_t x, y;
    bool scrolling;
#if MUI_CFG_KINETIC
    mui_kinetic_t kin;
#endif
} view_t;

/* furthest child edge, in unscrolled coordinates */
static void content(const mui_obj_t *o, int *w, int *h)
{
    const view_t *v = (const view_t *)o;
    *w = *h = 0;
    for (const mui_obj_t *c = o->child; c; c = c->next) {
        if (c->flags & MUI_F_HIDDEN) continue;
        *w = mui_max16(*w, c->rect.x + v->x + c->rect.w);
        *h = mui_max16(*h, c->rect.y + v->y + c->rect.h);
    }
}

static void sync_bar(mui_obj_t *o, int content_h)
{
#if MUI_USE_SCROLLBAR
    view_t *v = (view_t *)o;
    mui_scrollbar_set_range(v->bar, (int16_t)content_h, o->rect.h);
    mui_scrollbar_set(v->bar, v->y);
#else
    (void)o; (void)content_h;
#endif
}

/* Moves the content. The caller limits y. */
static void move(mui_obj_t *o, int16_t x, int16_t y, int w, int h)
{
    view_t *v = (view_t *)o;
    x = mui_clamp16(x, 0, w > o->rect.w ? w - o->rect.w : 0);
    if (x != v->x || y != v->y) {
        /* move the children themselves, so drawing and hit tests need no offset */
        for (mui_obj_t *c = o->child; c; c = c->next) {
            c->rect.x = (int16_t)(c->rect.x + v->x - x);
            c->rect.y = (int16_t)(c->rect.y + v->y - y);
        }
        v->x = x;
        v->y = y;
        mui_obj_invalidate(o);
    }
    sync_bar(o, h);
}

void mui_scrollview_set_offset(mui_obj_t *o, int16_t x, int16_t y)
{
    int w, h;
    if (!mui_is_scrollview(o)) return;
    content(o, &w, &h);
    move(o, x, mui_clamp16(y, 0, h > o->rect.h ? h - o->rect.h : 0), w, h);
}

void mui_scrollview_offset(const mui_obj_t *o, int16_t *x, int16_t *y)
{
    const view_t *v = (const view_t *)o;
    if (x) *x = mui_is_scrollview(o) ? v->x : 0;
    if (y) *y = mui_is_scrollview(o) ? v->y : 0;
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    view_t *v = (view_t *)o;
    switch (in->type) {
    case MUI_IN_PRESS:
#if MUI_CFG_KINETIC
        mui_kin_press(&v->kin);
#endif
        v->scrolling = false;
        return true;
    case MUI_IN_DRAG: {
        /* small jitter must not steal a press from a child */
        if (in->travel >= 6) v->scrolling = true;
        if (!v->scrolling) return false;
#if MUI_CFG_KINETIC
        int w, h;
        content(o, &w, &h);
        move(o, (int16_t)(v->x - in->dx), mui_kin_pull(&v->kin, v->y, h - o->rect.h, o->rect.h, in->dy), w, h);
#else
        mui_scrollview_set_offset(o, (int16_t)(v->x - in->dx), (int16_t)(v->y - in->dy));
#endif
        return true;
    }
    case MUI_IN_WHEEL:
        mui_scrollview_set_offset(o, v->x, (int16_t)(v->y - in->dy * 20));
        return true;
    case MUI_IN_RELEASE:
        if (!v->scrolling) return false;        /* a tap on the content */
#if MUI_CFG_KINETIC
        mui_kin_release(&v->kin);
#endif
        v->scrolling = false;
        return true;
    default:
        return false;
    }
}
#if MUI_CFG_KINETIC
static void tick(mui_obj_t *o, uint32_t ms)
{
    view_t *v = (view_t *)o;
    int w, h;
    if (!v->kin.flinging && !v->kin.over) return;
    content(o, &w, &h);
    int16_t y = mui_kin_tick(&v->kin, v->y, h - o->rect.h, o->rect.h, ms, mui_is_held(o));
    if (y != v->y) move(o, v->x, y, w, h);
}
#endif
static void layout(mui_obj_t *o)
{
    view_t *v = (view_t *)o;
#if MUI_CFG_BOUNCE
    if (v->kin.over) {                          /* tick() brings it back */
        int w, h;
        content(o, &w, &h);
        move(o, v->x, v->y, w, h);
        return;
    }
#endif
    mui_scrollview_set_offset(o, v->x, v->y);
}
static void forget(mui_obj_t *o, const mui_obj_t *dead)
{
    if (((view_t *)o)->bar == dead) ((view_t *)o)->bar = NULL;
}
static const mui_class_t cls = { .input = input, .layout = layout, .forget = forget
#if MUI_CFG_KINETIC
                                , .tick = tick
#endif
                              };

bool mui_is_scrollview(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_scrollview_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(view_t));
    mui_obj_set_size(o, 100, 100);
    return o;
}
#if MUI_USE_SCROLLBAR
void mui_scrollview_set_bar(mui_obj_t *view, mui_obj_t *bar)
{
    if (!mui_is_scrollview(view) || (bar && !mui_is_scrollbar(bar))) return;
    ((view_t *)view)->bar = bar;
    mui_scrollbar_link(bar, view);
    mui_request_layout();
}
#endif

#else
typedef int mui_unused_t;
#endif
