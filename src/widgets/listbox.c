/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_LISTBOX

typedef struct {
    mui_obj_t o;
    const mui_font_t *font;
    const char *const *items;
    uint16_t count;
    int16_t selected, scroll;       /* scroll in pixels */
    int16_t dragged;
#if MUI_CFG_KINETIC
    mui_kinetic_t kin;
#endif
} list_t;

static void move(mui_obj_t *o, int16_t y)
{
    list_t *l = (list_t *)o;
    if (y == l->scroll) return;
    l->scroll = y;
    mui_obj_invalidate(o);
}

static int last_scroll(const mui_obj_t *o)
{
    int max = ((const list_t *)o)->count * mui_row_height() - (o->rect.h - 2);
    return max > 0 ? max : 0;
}

static void scroll_to(mui_obj_t *o, int y) { move(o, mui_clamp16(y, 0, last_scroll(o))); }

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    list_t *l = (list_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    int h = mui_row_height();
    mui_draw_fill(c, r, s->surface);
    mui_draw_frame(c, r, mui_widget_color(o, (o->flags & MUI_F_FOCUSED) ? s->accent : s->control));
    mui_rect_t saved = c->clip, inner = mui_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2);
    if (!mui_rect_intersect(&inner, saved)) return;
    c->clip = inner;
    for (int i = l->scroll > 0 ? l->scroll / h : 0; i < l->count; i++) {    /* below 0 while it bounces */
        mui_rect_t row = mui_rect(r.x + 1, r.y + 1 + i * h - l->scroll, r.w - 2, h);
        if (row.y >= r.y + r.h) break;
        if (i == l->selected) mui_draw_fill(c, row, s->accent);
        row.x = (int16_t)(row.x + 4);
        mui_draw_text_in(c, row, l->font, l->items[i], i == l->selected ? s->surface : s->text, 0);
    }
    c->clip = saved;
}

static bool pick_item(mui_obj_t *o, int index)
{
    list_t *l = (list_t *)o;
    if (index < 0 || index >= l->count || index == l->selected) return false;
    l->selected = (int16_t)index;
    int h = mui_row_height();
    if (index * h < l->scroll) scroll_to(o, index * h);
    else if ((index + 1) * h > l->scroll + o->rect.h - 2) scroll_to(o, (index + 1) * h - o->rect.h + 2);
    mui_obj_invalidate(o);
    return true;
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    list_t *l = (list_t *)o;
    switch (in->type) {
    case MUI_IN_PRESS:
#if MUI_CFG_KINETIC
        mui_kin_press(&l->kin);
#endif
        l->dragged = 0;
        return true;
    case MUI_IN_DRAG:
        l->dragged = mui_clamp16(l->dragged + (in->dy < 0 ? -in->dy : in->dy), 0, 1000);
#if MUI_CFG_KINETIC
        move(o, mui_kin_pull(&l->kin, l->scroll, last_scroll(o), o->rect.h, in->dy));
#else
        scroll_to(o, l->scroll - in->dy);
#endif
        return true;
    case MUI_IN_RELEASE:
#if MUI_CFG_KINETIC
        if (l->dragged >= 4) mui_kin_release(&l->kin);
#endif
        if (in->inside && l->dragged < 4) {
            mui_rect_t r = mui_obj_screen_rect(o);
            int y = in->y - r.y - 1 + l->scroll, index = y / mui_row_height();
            if (y >= 0 && index < l->count) {
                if (pick_item(o, index)) mui_emit(o, MUI_EV_CHANGED);
                mui_emit(o, MUI_EV_CLICKED);
            }
        }
        return true;
    case MUI_IN_WHEEL:
        scroll_to(o, l->scroll - in->dy * mui_row_height());
        return true;
    default:
        if (in->key == MUI_KEY_UP || in->key == MUI_KEY_LEFT) {
            if (pick_item(o, l->selected > 0 ? l->selected - 1 : 0)) mui_emit(o, MUI_EV_CHANGED);
            return true;
        }
        if (in->key == MUI_KEY_DOWN || in->key == MUI_KEY_RIGHT) {
            if (pick_item(o, l->selected + 1)) mui_emit(o, MUI_EV_CHANGED);
            return true;
        }
        if (in->key == MUI_KEY_ENTER) { mui_emit(o, MUI_EV_CLICKED); return true; }
        return false;
    }
}
#if MUI_CFG_KINETIC
static void tick(mui_obj_t *o, uint32_t ms)
{
    list_t *l = (list_t *)o;
    if (!l->kin.flinging && !l->kin.over) return;
    move(o, mui_kin_tick(&l->kin, l->scroll, last_scroll(o), o->rect.h, ms, mui_is_held(o)));
}
#endif
static const mui_class_t cls = { .draw = draw, .input = input, .focus = MUI_FOCUS_ADJUST,
                                 .font_offset = offsetof(list_t, font)
#if MUI_CFG_KINETIC
                                , .tick = tick
#endif
                              };

bool mui_is_listbox(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_listbox_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(list_t));
    if (!o) return NULL;
    ((list_t *)o)->selected = -1;
    mui_obj_set_size(o, 140, (int16_t)(4 * mui_row_height() + 2));
    return o;
}
void mui_listbox_set_items(mui_obj_t *o, const char *const *items, uint16_t count)
{
    list_t *l = (list_t *)o;
    if (!mui_is_listbox(o)) return;
    l->items = items;
    l->count = items ? count : 0;
    l->selected = -1;
    l->scroll = 0;
    mui_obj_invalidate(o);
}
void mui_listbox_select(mui_obj_t *o, int16_t index) { if (mui_is_listbox(o)) pick_item(o, index); }
int16_t mui_listbox_selected(const mui_obj_t *o) { return mui_is_listbox(o) ? ((const list_t *)o)->selected : -1; }

#else
typedef int mui_unused_t;
#endif
