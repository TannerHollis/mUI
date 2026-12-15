#include "../mg_internal.h"

#if MG_USE_COMBOBOX && MG_USE_LISTBOX

#define VISIBLE_ROWS 5

typedef struct {
    mg_obj_t o;
    const mg_font_t *font;
    const char *const *items;
    uint16_t count;
    int16_t selected;
    mg_obj_t *list;
} combo_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    combo_t *b = (combo_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    mg_draw_fill(c, r, s->surface);
    mg_draw_frame(c, r, mg_widget_color(o, (o->flags & MG_F_FOCUSED) ? s->accent : s->control));
    if (b->selected >= 0)
        mg_draw_text_in(c, mg_rect(r.x + 4, r.y, r.w - r.h - 4, r.h), b->font, b->items[b->selected], s->text, 0);
    mg_draw_arrow(c, mg_rect(r.x + r.w - r.h, r.y, r.h, r.h), 2, mg_widget_color(o, s->accent));
}

static void on_list(mg_obj_t *list, mg_event_t ev, void *user)
{
    combo_t *b = (combo_t *)user;
    if (ev != MG_EV_CLICKED) return;
    int16_t pick = mg_listbox_selected(list);
    mg_popup_set(NULL);
    mg_focus(&b->o);
    if (pick != b->selected) {
        b->selected = pick;
        mg_obj_invalidate(&b->o);
        mg_emit(&b->o, MG_EV_CHANGED);
    }
}

static void open(mg_obj_t *o)
{
    combo_t *b = (combo_t *)o;
    if (!b->count) return;
    if (!b->list) {
        b->list = mg_listbox_create(mg_screen());
        if (!b->list) return;
        mg_obj_set_callback(b->list, on_list, b);
    }
    mg_listbox_set_items(b->list, b->items, b->count);
    mg_rect_t r = mg_obj_screen_rect(o);
    int rows = b->count < VISIBLE_ROWS ? b->count : VISIBLE_ROWS;
    int h = rows * mg_row_height() + 2;
    int y = r.y + r.h + h <= mg_screen()->rect.h ? r.y + r.h : r.y - h;
    mg_obj_set_pos(b->list, r.x, (int16_t)y);
    mg_obj_set_size(b->list, r.w, (int16_t)h);
    mg_listbox_select(b->list, b->selected);
    mg_popup_set(b->list);
    mg_focus(b->list);
}

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    if (in->type == MG_IN_PRESS) return true;
    if ((in->type == MG_IN_RELEASE && in->inside) || (in->type == MG_IN_KEY && in->key == MG_KEY_ENTER)) {
        open(o);
        return true;
    }
    return false;
}
static void forget(mg_obj_t *o, const mg_obj_t *dead)
{
    if (((combo_t *)o)->list == dead) ((combo_t *)o)->list = NULL;
}
/* The popup list is a child of the screen, so it outlives the combo's own
 * subtree and has to be deleted with it. */
static void destroy(mg_obj_t *o) { mg_obj_delete(((combo_t *)o)->list); }
static const mg_class_t cls = { .draw = draw, .input = input, .destroy = destroy, .forget = forget,
                                .focus = MG_FOCUS_CLICK, .font_offset = offsetof(combo_t, font) };

bool mg_is_combobox(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_combobox_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(combo_t));
    if (!o) return NULL;
    ((combo_t *)o)->selected = -1;
    mg_obj_set_size(o, 140, mg_row_height());
    return o;
}
void mg_combobox_set_items(mg_obj_t *o, const char *const *items, uint16_t count)
{
    combo_t *b = (combo_t *)o;
    if (!mg_is_combobox(o)) return;
    b->items = items;
    b->count = items ? count : 0;
    b->selected = -1;
    mg_obj_invalidate(o);
}
void mg_combobox_select(mg_obj_t *o, int16_t index)
{
    combo_t *b = (combo_t *)o;
    if (!mg_is_combobox(o) || index < -1 || index >= (int)b->count) return;
    b->selected = index;
    mg_obj_invalidate(o);
}
int16_t mg_combobox_selected(const mg_obj_t *o) { return mg_is_combobox(o) ? ((const combo_t *)o)->selected : -1; }

#else
typedef int mg_unused_t;
#endif
