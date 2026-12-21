/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_ROLLER

typedef struct {
    mui_obj_t o;
    const mui_font_t *font;
    const char *const *items;
    uint16_t count;
    int16_t selected;
    int32_t pos, target;        /* in pixels: item i is centered at i * row height */
    int16_t dragged;
} roller_t;

static int row_of(const roller_t *r) { return r->selected; }

/* Chooses an item, and starts to move it to the middle */
static void choose(mui_obj_t *o, int index)
{
    roller_t *r = (roller_t *)o;
    int16_t i = mui_clamp16(index, 0, r->count > 0 ? r->count - 1 : 0);
    r->target = (int32_t)i * mui_row_height();
    if (mui_ticks() == 0) r->pos = r->target;           /* nothing ticks: jump */
    mui_obj_invalidate(o);
    if (i != r->selected) {
        r->selected = i;
        mui_emit(o, MUI_EV_CHANGED);
    }
}

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    roller_t *l = (roller_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    int h = mui_row_height(), mid = r.y + r.h / 2 - h / 2;
    mui_draw_fill(c, r, s->surface);
    /* the frame first: the items are drawn inside it, and an area that holds only the frame returns early */
    mui_draw_frame(c, r, mui_widget_color(o, (o->flags & MUI_F_FOCUSED) ? s->accent : s->control));
    mui_rect_t saved = c->clip, inner = mui_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2);
    if (!mui_rect_intersect(&inner, saved)) return;
    c->clip = inner;
    mui_draw_fill(c, mui_rect(r.x + 1, mid, r.w - 2, h), mui_widget_color(o, s->accent));
    for (int i = 0; i < l->count; i++) {
        int y = mid + i * h - (int)l->pos;
        if (y + h <= inner.y) continue;
        if (y >= inner.y + inner.h) break;
        bool middle = y > mid - h / 2 && y < mid + h / 2;      /* the row on the highlight */
        mui_draw_text_in(c, mui_rect(r.x + 1, y, r.w - 2, h), l->font, l->items[i],
                         middle ? s->surface : s->text, MUI_TEXT_CENTER);
    }
    c->clip = saved;
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    roller_t *r = (roller_t *)o;
    int h = mui_row_height();
    switch (in->type) {
    case MUI_IN_PRESS:
        r->dragged = 0;
        return true;
    case MUI_IN_DRAG:
        r->dragged = mui_clamp16(r->dragged + (in->dy < 0 ? -in->dy : in->dy), 0, 1000);
        r->pos -= in->dy;
        if (r->pos < 0) r->pos = 0;
        if (r->pos > (int32_t)(r->count - 1) * h) r->pos = (int32_t)(r->count - 1) * h;
        mui_obj_invalidate(o);
        return true;
    case MUI_IN_RELEASE:
        if (r->dragged < 4) {                           /* a tap on a row chooses it */
            mui_rect_t rr = mui_obj_screen_rect(o);
            int off = in->y - (rr.y + rr.h / 2);
            choose(o, row_of(r) + (off >= 0 ? (off + h / 2) / h : -((-off + h / 2) / h)));
        } else {
            choose(o, (int)((r->pos + h / 2) / h));
        }
        return true;
    case MUI_IN_WHEEL:
        choose(o, row_of(r) - (in->dy > 0 ? 1 : -1));
        return true;
    case MUI_IN_KEY:
        if (in->key == MUI_KEY_UP || in->key == MUI_KEY_LEFT) { choose(o, row_of(r) - 1); return true; }
        if (in->key == MUI_KEY_DOWN || in->key == MUI_KEY_RIGHT) { choose(o, row_of(r) + 1); return true; }
        return false;
    default:
        return false;
    }
}

static void tick(mui_obj_t *o, uint32_t ms)
{
    roller_t *r = (roller_t *)o;
    (void)ms;
    if (r->pos == r->target || (o->flags & MUI_F_PRESSED)) return;
    int32_t step = (r->target - r->pos) / 4;
    if (!step) step = r->target > r->pos ? 1 : -1;
    r->pos += step;
    mui_obj_invalidate(o);
}
static const mui_class_t cls = { .draw = draw, .input = input, .tick = tick, .focus = MUI_FOCUS_ADJUST,
                                 .font_offset = offsetof(roller_t, font) };

bool mui_is_roller(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_roller_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(roller_t));
    if (!o) return NULL;
    mui_obj_set_size(o, 80, (int16_t)(3 * mui_row_height() + 2));
    return o;
}

void mui_roller_set_items(mui_obj_t *o, const char *const *items, uint16_t count)
{
    roller_t *r = (roller_t *)o;
    if (!mui_is_roller(o)) return;
    r->items = items;
    r->count = items ? count : 0;
    r->selected = mui_clamp16(r->selected, 0, r->count > 0 ? r->count - 1 : 0);
    r->pos = r->target = (int32_t)r->selected * mui_row_height();
    mui_obj_invalidate(o);
}

void mui_roller_select(mui_obj_t *o, int16_t index)
{
    roller_t *r = (roller_t *)o;
    if (!mui_is_roller(o)) return;
    r->selected = mui_clamp16(index, 0, r->count > 0 ? r->count - 1 : 0);
    r->pos = r->target = (int32_t)r->selected * mui_row_height();
    mui_obj_invalidate(o);
}

int16_t mui_roller_selected(const mui_obj_t *o)
{
    const roller_t *r = (const roller_t *)o;
    return mui_is_roller(o) && r->count ? r->selected : -1;
}

#else
typedef int mui_unused_t;
#endif
