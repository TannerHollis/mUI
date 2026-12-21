/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_BUTTON

typedef struct { mui_obj_t o; const mui_font_t *font; char *text; } button_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const mui_style_t *s = mui_obj_style(o);
#if MUI_CFG_STATE_ANIM
    mui_color_t fill = mui_widget_color(o, s->accent);
#else
    mui_color_t fill = mui_widget_color(o, (o->flags & MUI_F_PRESSED) ? s->control : s->accent);
#endif
    mui_draw_box(c, r, s, fill);
#if MUI_CFG_BUTTON_DEPTH
    /* A light line on the top edge and a dark line on the bottom edge give the
     * button depth. The lines stay inside the rounded corners. A pressed button
     * loses the light line, and its text moves down by one pixel. */
    bool down = (o->flags & MUI_F_PRESSED) != 0;
    if (!s->outline && !mui_is_disabled(o) && r.h > 2 * s->radius + 2 && r.w > 2 * s->radius) {
        mui_rect_t line = mui_rect(r.x + s->radius, r.y, r.w - 2 * s->radius, 1);
        if (!down) mui_draw_fill(c, line, mui_color_mix(fill, MUI_RGB(255, 255, 255), 64));
        line.y = (int16_t)(r.y + r.h - 1);
        mui_draw_fill(c, line, mui_color_mix(fill, MUI_RGB(0, 0, 0), 64));
    }
    if (down) r.y++;
#endif
    mui_draw_text_in(c, r, ((button_t *)o)->font, ((button_t *)o)->text, s->surface, 1);
}
static bool input(mui_obj_t *o, const mui_input_t *in)
{
    if (in->type == MUI_IN_PRESS) return true;
    if ((in->type == MUI_IN_RELEASE && in->inside) || (in->type == MUI_IN_KEY && in->key == MUI_KEY_ENTER)) {
        mui_emit(o, MUI_EV_CLICKED);
        return true;
    }
    return false;
}
static void destroy(mui_obj_t *o) { mui_free(((button_t *)o)->text); }
static const mui_class_t cls = { .draw = draw, .input = input, .destroy = destroy, .focus = MUI_FOCUS_CLICK,
                                 .font_offset = offsetof(button_t, font) };

bool mui_is_button(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_button_create(mui_obj_t *parent, const char *text)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(button_t));
    if (!o) return NULL;
    ((button_t *)o)->text = mui_strdup(text);
    if (!((button_t *)o)->text) { mui_obj_delete(o); return NULL; }
    mui_obj_set_size(o, (int16_t)(mui_text_width(mui_style()->font, text) + 16), (int16_t)(mui_row_height() + 2));
    return o;
}
const char *mui_button_text(const mui_obj_t *o)
{
    const button_t *b = (const button_t *)o;
    return mui_is_button(o) && b->text ? b->text : "";
}
void mui_button_set_text(mui_obj_t *o, const char *text)
{
    button_t *b = (button_t *)o;
    if (!mui_is_button(o)) return;
    char *copy = mui_strdup(text);
    if (!copy) return;                  /* out of memory: keep the old text */
    mui_free(b->text);
    b->text = copy;
    mui_obj_invalidate(o);
}

#else
typedef int mui_unused_t;
#endif
