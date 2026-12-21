/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_RADIO

typedef struct { mui_obj_t o; const mui_font_t *font; const char *text; uint8_t group; bool on; } radio_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    radio_t *b = (radio_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    int size = mui_font_height(s->font);
    int x = r.x + 2, y = r.y + (r.h - size) / 2;
    mui_draw_round(c, mui_rect(x, y, size, size), (int16_t)(size / 2), mui_widget_color(o, s->accent));
    mui_draw_round(c, mui_rect(x + 2, y + 2, size - 4, size - 4), (int16_t)(size / 2), s->surface);
    if (b->on)
        mui_draw_round(c, mui_rect(x + 4, y + 4, size - 8, size - 8), (int16_t)(size / 2), mui_widget_color(o, s->accent));
    mui_draw_text_in(c, mui_rect(x + size + 6, r.y, r.w - size - 8, r.h), b->font, b->text, s->text, 0);
}

static void choose(mui_obj_t *o)
{
    radio_t *me = (radio_t *)o;
    for (mui_obj_t *s = o->parent->child; s; s = s->next) {
        radio_t *r = (radio_t *)s;
        /* same class pointer means it is also a radio */
        if (s->cls == o->cls && r->group == me->group && r->on != (s == o)) {
            r->on = s == o;
            mui_obj_invalidate(s);
        }
    }
}
static bool input(mui_obj_t *o, const mui_input_t *in)
{
    if (in->type == MUI_IN_PRESS) return true;
    if ((in->type == MUI_IN_RELEASE && in->inside) || (in->type == MUI_IN_KEY && in->key == MUI_KEY_ENTER)) {
        if (!((radio_t *)o)->on) {
            choose(o);
            mui_emit(o, MUI_EV_CHANGED);
        }
        return true;
    }
    return false;
}
static const mui_class_t cls = { .draw = draw, .input = input, .focus = MUI_FOCUS_CLICK,
                                 .font_offset = offsetof(radio_t, font) };

bool mui_is_radio(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_radio_create(mui_obj_t *parent, const char *text, uint8_t group)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(radio_t));
    if (!o) return NULL;
    ((radio_t *)o)->text = text;
    ((radio_t *)o)->group = group;
    mui_obj_set_size(o, (int16_t)(mui_font_height(mui_style()->font) + mui_text_width(mui_style()->font, text) + 12),
                     mui_row_height());
    return o;
}
void mui_radio_select(mui_obj_t *o) { if (mui_is_radio(o)) choose(o); }
bool mui_radio_selected(const mui_obj_t *o) { return mui_is_radio(o) && ((const radio_t *)o)->on; }

#else
typedef int mui_unused_t;
#endif
