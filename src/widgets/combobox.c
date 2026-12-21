/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_COMBOBOX && MUI_USE_LISTBOX

#define VISIBLE_ROWS 5

typedef struct {
    mui_obj_t o;
    const mui_font_t *font;
    const char *const *items;
    uint16_t count;
    int16_t selected;
    mui_obj_t *list;
} combo_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    combo_t *b = (combo_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    mui_draw_fill(c, r, s->surface);
    mui_draw_frame(c, r, mui_widget_color(o, (o->flags & MUI_F_FOCUSED) ? s->accent : s->control));
    if (b->selected >= 0)
        mui_draw_text_in(c, mui_rect(r.x + 4, r.y, r.w - r.h - 4, r.h), b->font, b->items[b->selected], s->text, 0);
    mui_draw_arrow(c, mui_rect(r.x + r.w - r.h, r.y, r.h, r.h), 2, mui_widget_color(o, s->accent));
}

static void on_list(mui_obj_t *list, mui_event_t ev, void *user)
{
    combo_t *b = (combo_t *)user;
    if (ev != MUI_EV_CLICKED) return;
    int16_t pick = mui_listbox_selected(list);
#if MUI_USE_TOUCH_EXTRAS
    mui_event_stop();                           /* the popup is the combo's own business */
#endif
    mui_popup_set(NULL);
    mui_focus(&b->o);
    if (pick != b->selected) {
        b->selected = pick;
        mui_obj_invalidate(&b->o);
        mui_emit(&b->o, MUI_EV_CHANGED);
    }
}

static void open(mui_obj_t *o)
{
    combo_t *b = (combo_t *)o;
    if (!b->count) return;
    if (!b->list) {
        b->list = mui_listbox_create(mui_screen());
        if (!b->list) return;
        mui_obj_set_callback(b->list, on_list, b);
    }
    mui_listbox_set_items(b->list, b->items, b->count);
    mui_rect_t r = mui_obj_screen_rect(o);
    int rows = b->count < VISIBLE_ROWS ? b->count : VISIBLE_ROWS;
    int h = rows * mui_row_height() + 2;
    int y = r.y + r.h + h <= mui_screen()->rect.h ? r.y + r.h : r.y - h;
    mui_obj_set_pos(b->list, r.x, (int16_t)y);
    mui_obj_set_size(b->list, r.w, (int16_t)h);
    mui_listbox_select(b->list, b->selected);
    mui_popup_set(b->list);
    mui_focus(b->list);
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    if (in->type == MUI_IN_PRESS) return true;
    if ((in->type == MUI_IN_RELEASE && in->inside) || (in->type == MUI_IN_KEY && in->key == MUI_KEY_ENTER)) {
        open(o);
        return true;
    }
    return false;
}
static void forget(mui_obj_t *o, const mui_obj_t *dead)
{
    if (((combo_t *)o)->list == dead) ((combo_t *)o)->list = NULL;
}
/* The popup list is a child of the screen, so it outlives the combo's own
 * subtree and has to be deleted with it. */
static void destroy(mui_obj_t *o) { mui_obj_delete(((combo_t *)o)->list); }
static const mui_class_t cls = { .draw = draw, .input = input, .destroy = destroy, .forget = forget,
                                 .focus = MUI_FOCUS_CLICK, .font_offset = offsetof(combo_t, font) };

bool mui_is_combobox(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_combobox_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(combo_t));
    if (!o) return NULL;
    ((combo_t *)o)->selected = -1;
    mui_obj_set_size(o, 140, mui_row_height());
    return o;
}
void mui_combobox_set_items(mui_obj_t *o, const char *const *items, uint16_t count)
{
    combo_t *b = (combo_t *)o;
    if (!mui_is_combobox(o)) return;
    b->items = items;
    b->count = items ? count : 0;
    b->selected = -1;
    mui_obj_invalidate(o);
}
void mui_combobox_select(mui_obj_t *o, int16_t index)
{
    combo_t *b = (combo_t *)o;
    if (!mui_is_combobox(o) || index < -1 || index >= (int)b->count) return;
    b->selected = index;
    mui_obj_invalidate(o);
}
int16_t mui_combobox_selected(const mui_obj_t *o) { return mui_is_combobox(o) ? ((const combo_t *)o)->selected : -1; }

#else
typedef int mui_unused_t;
#endif
