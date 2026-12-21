/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_RADIO

typedef struct { mui_marked_t m; uint8_t group; bool on; } radio_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    radio_t *b = (radio_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    const mui_rect_t box = mui_marked_box(o, r);
    const mui_color_t accent = mui_widget_color(o, s->accent);
    for (int in = 0; in <= (b->on ? 4 : 2); in += 2)            /* a ring, its inside, and the dot */
        mui_draw_round(c, mui_rect(box.x + in, box.y + in, box.w - 2 * in, box.h - 2 * in), (int16_t)(box.w / 2),
                       in == 2 ? s->surface : accent);
    mui_marked_text(o, c, r, box.w);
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
static void take(mui_obj_t *o)
{
    if (((radio_t *)o)->on) return;
    choose(o);
    mui_emit(o, MUI_EV_CHANGED);
}
static bool input(mui_obj_t *o, const mui_input_t *in) { return mui_tap_input(o, in, take); }
static const mui_class_t cls = { .draw = draw, .input = input, .focus = MUI_FOCUS_CLICK,
                                 .font_offset = offsetof(mui_marked_t, font) };

bool mui_is_radio(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_radio_create(mui_obj_t *parent, const char *text, uint8_t group)
{
    mui_obj_t *o = mui_marked_new(parent, &cls, sizeof(radio_t), text);
    if (o) ((radio_t *)o)->group = group;
    return o;
}
void mui_radio_select(mui_obj_t *o) { if (mui_is_radio(o)) choose(o); }
bool mui_radio_selected(const mui_obj_t *o) { return mui_is_radio(o) && ((const radio_t *)o)->on; }

#else
typedef int mui_unused_t;
#endif
