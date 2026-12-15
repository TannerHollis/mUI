#include "../mg_internal.h"

#if MG_USE_RADIO

typedef struct { mg_obj_t o; const mg_font_t *font; const char *text; uint8_t group; bool on; } radio_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    radio_t *b = (radio_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    int size = mg_font_height(s->font);
    int x = r.x + 2, y = r.y + (r.h - size) / 2;
    mg_draw_round(c, mg_rect(x, y, size, size), (int16_t)(size / 2), mg_widget_color(o, s->accent));
    mg_draw_round(c, mg_rect(x + 2, y + 2, size - 4, size - 4), (int16_t)(size / 2), s->surface);
    if (b->on)
        mg_draw_round(c, mg_rect(x + 4, y + 4, size - 8, size - 8), (int16_t)(size / 2), mg_widget_color(o, s->accent));
    mg_draw_text_in(c, mg_rect(x + size + 6, r.y, r.w - size - 8, r.h), b->font, b->text, s->text, 0);
}

static void choose(mg_obj_t *o)
{
    radio_t *me = (radio_t *)o;
    for (mg_obj_t *s = o->parent->child; s; s = s->next) {
        radio_t *r = (radio_t *)s;
        /* same class pointer means it is also a radio */
        if (s->cls == o->cls && r->group == me->group && r->on != (s == o)) {
            r->on = s == o;
            mg_obj_invalidate(s);
        }
    }
}
static bool input(mg_obj_t *o, const mg_input_t *in)
{
    if (in->type == MG_IN_PRESS) return true;
    if ((in->type == MG_IN_RELEASE && in->inside) || (in->type == MG_IN_KEY && in->key == MG_KEY_ENTER)) {
        if (!((radio_t *)o)->on) {
            choose(o);
            mg_emit(o, MG_EV_CHANGED);
        }
        return true;
    }
    return false;
}
static const mg_class_t cls = { .draw = draw, .input = input, .focus = MG_FOCUS_CLICK,
                                .font_offset = offsetof(radio_t, font) };

bool mg_is_radio(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_radio_create(mg_obj_t *parent, const char *text, uint8_t group)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(radio_t));
    if (!o) return NULL;
    ((radio_t *)o)->text = text;
    ((radio_t *)o)->group = group;
    mg_obj_set_size(o, (int16_t)(mg_font_height(mg_style()->font) + mg_text_width(mg_style()->font, text) + 12),
                    mg_row_height());
    return o;
}
void mg_radio_select(mg_obj_t *o) { if (mg_is_radio(o)) choose(o); }
bool mg_radio_selected(const mg_obj_t *o) { return mg_is_radio(o) && ((const radio_t *)o)->on; }

#else
typedef int mg_unused_t;
#endif
