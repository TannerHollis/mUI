#include "../mg_internal.h"

#if MG_USE_LISTBOX

typedef struct {
    mg_obj_t o;
    const mg_font_t *font;
    const char *const *items;
    uint16_t count;
    int16_t selected, scroll;       /* scroll in pixels */
    int16_t dragged;
#if MG_CFG_KINETIC
    mg_kinetic_t kin;
#endif
} list_t;

static void scroll_to(mg_obj_t *o, int y)
{
    list_t *l = (list_t *)o;
    int max = l->count * mg_row_height() - (o->rect.h - 2);
    int16_t v = mg_clamp16(y, 0, max > 0 ? max : 0);
    if (v != l->scroll) {
        l->scroll = v;
        mg_obj_invalidate(o);
    }
}

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    list_t *l = (list_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    int h = mg_row_height();
    mg_draw_fill(c, r, s->surface);
    mg_draw_frame(c, r, mg_widget_color(o, (o->flags & MG_F_FOCUSED) ? s->accent : s->control));
    mg_rect_t saved = c->clip, inner = mg_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2);
    if (!mg_rect_intersect(&inner, saved)) return;
    c->clip = inner;
    for (int i = l->scroll / h; i < l->count; i++) {
        mg_rect_t row = mg_rect(r.x + 1, r.y + 1 + i * h - l->scroll, r.w - 2, h);
        if (row.y >= r.y + r.h) break;
        if (i == l->selected) mg_draw_fill(c, row, s->accent);
        row.x = (int16_t)(row.x + 4);
        mg_draw_text_in(c, row, l->font, l->items[i], i == l->selected ? s->surface : s->text, 0);
    }
    c->clip = saved;
}

static bool pick_item(mg_obj_t *o, int index)
{
    list_t *l = (list_t *)o;
    if (index < 0 || index >= l->count || index == l->selected) return false;
    l->selected = (int16_t)index;
    int h = mg_row_height();
    if (index * h < l->scroll) scroll_to(o, index * h);
    else if ((index + 1) * h > l->scroll + o->rect.h - 2) scroll_to(o, (index + 1) * h - o->rect.h + 2);
    mg_obj_invalidate(o);
    return true;
}

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    list_t *l = (list_t *)o;
    switch (in->type) {
    case MG_IN_PRESS:
#if MG_CFG_KINETIC
        mg_kin_press(&l->kin);
#endif
        l->dragged = 0;
        return true;
    case MG_IN_DRAG:
        l->dragged = mg_clamp16(l->dragged + (in->dy < 0 ? -in->dy : in->dy), 0, 1000);
#if MG_CFG_KINETIC
        mg_kin_drag(&l->kin, in->dy);
#endif
        scroll_to(o, l->scroll - in->dy);
        return true;
    case MG_IN_RELEASE:
#if MG_CFG_KINETIC
        if (l->dragged >= 4) mg_kin_release(&l->kin);
#endif
        if (in->inside && l->dragged < 4) {
            mg_rect_t r = mg_obj_screen_rect(o);
            int index = (in->y - r.y - 1 + l->scroll) / mg_row_height();
            if (index >= 0 && index < l->count) {
                if (pick_item(o, index)) mg_emit(o, MG_EV_CHANGED);
                mg_emit(o, MG_EV_CLICKED);
            }
        }
        return true;
    case MG_IN_WHEEL:
        scroll_to(o, l->scroll - in->dy * mg_row_height());
        return true;
    default:
        if (in->key == MG_KEY_UP || in->key == MG_KEY_LEFT) {
            if (pick_item(o, l->selected > 0 ? l->selected - 1 : 0)) mg_emit(o, MG_EV_CHANGED);
            return true;
        }
        if (in->key == MG_KEY_DOWN || in->key == MG_KEY_RIGHT) {
            if (pick_item(o, l->selected + 1)) mg_emit(o, MG_EV_CHANGED);
            return true;
        }
        if (in->key == MG_KEY_ENTER) { mg_emit(o, MG_EV_CLICKED); return true; }
        return false;
    }
}
#if MG_CFG_KINETIC
static void tick(mg_obj_t *o, uint32_t ms)
{
    list_t *l = (list_t *)o;
    int d = mg_kin_step(&l->kin, ms);
    if (!d) return;
    int16_t before = l->scroll;
    scroll_to(o, l->scroll - d);
    if (l->scroll == before) mg_kin_stop(&l->kin);  /* it hit an end */
}
#endif
static const mg_class_t cls = { .draw = draw, .input = input, .focus = MG_FOCUS_ADJUST,
                                .font_offset = offsetof(list_t, font)
#if MG_CFG_KINETIC
                                , .tick = tick
#endif
                              };

bool mg_is_listbox(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_listbox_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(list_t));
    if (!o) return NULL;
    ((list_t *)o)->selected = -1;
    mg_obj_set_size(o, 140, (int16_t)(4 * mg_row_height() + 2));
    return o;
}
void mg_listbox_set_items(mg_obj_t *o, const char *const *items, uint16_t count)
{
    list_t *l = (list_t *)o;
    if (!mg_is_listbox(o)) return;
    l->items = items;
    l->count = items ? count : 0;
    l->selected = -1;
    l->scroll = 0;
    mg_obj_invalidate(o);
}
void mg_listbox_select(mg_obj_t *o, int16_t index) { if (mg_is_listbox(o)) pick_item(o, index); }
int16_t mg_listbox_selected(const mg_obj_t *o) { return mg_is_listbox(o) ? ((const list_t *)o)->selected : -1; }

#else
typedef int mg_unused_t;
#endif
