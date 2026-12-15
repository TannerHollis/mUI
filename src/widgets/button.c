#include "../mg_internal.h"

#if MG_USE_BUTTON

typedef struct { mg_obj_t o; const mg_font_t *font; char *text; } button_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    const mg_style_t *s = mg_obj_style(o);
#if MG_CFG_STATE_ANIM
    mg_color_t fill = mg_widget_color(o, s->accent);
#else
    mg_color_t fill = mg_widget_color(o, (o->flags & MG_F_PRESSED) ? s->control : s->accent);
#endif
    mg_draw_box(c, r, s, fill);
#if MG_CFG_BUTTON_DEPTH
    /* A light line on the top edge and a dark line on the bottom edge give the
     * button depth. The lines stay inside the rounded corners. A pressed button
     * loses the light line, and its text moves down by one pixel. */
    bool down = (o->flags & MG_F_PRESSED) != 0;
    if (!s->outline && !mg_is_disabled(o) && r.h > 2 * s->radius + 2 && r.w > 2 * s->radius) {
        mg_rect_t line = mg_rect(r.x + s->radius, r.y, r.w - 2 * s->radius, 1);
        if (!down) mg_draw_fill(c, line, mg_color_mix(fill, MG_RGB(255, 255, 255), 64));
        line.y = (int16_t)(r.y + r.h - 1);
        mg_draw_fill(c, line, mg_color_mix(fill, MG_RGB(0, 0, 0), 64));
    }
    if (down) r.y++;
#endif
    mg_draw_text_in(c, r, ((button_t *)o)->font, ((button_t *)o)->text, s->surface, 1);
}
static bool input(mg_obj_t *o, const mg_input_t *in)
{
    if (in->type == MG_IN_PRESS) return true;
    if ((in->type == MG_IN_RELEASE && in->inside) || (in->type == MG_IN_KEY && in->key == MG_KEY_ENTER)) {
        mg_emit(o, MG_EV_CLICKED);
        return true;
    }
    return false;
}
static void destroy(mg_obj_t *o) { mg_free(((button_t *)o)->text); }
static const mg_class_t cls = { .draw = draw, .input = input, .destroy = destroy, .focus = MG_FOCUS_CLICK,
                                .font_offset = offsetof(button_t, font) };

bool mg_is_button(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_button_create(mg_obj_t *parent, const char *text)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(button_t));
    if (!o) return NULL;
    ((button_t *)o)->text = mg_strdup(text);
    if (!((button_t *)o)->text) { mg_obj_delete(o); return NULL; }
    mg_obj_set_size(o, (int16_t)(mg_text_width(mg_style()->font, text) + 16), (int16_t)(mg_row_height() + 2));
    return o;
}
const char *mg_button_text(const mg_obj_t *o)
{
    const button_t *b = (const button_t *)o;
    return mg_is_button(o) && b->text ? b->text : "";
}
void mg_button_set_text(mg_obj_t *o, const char *text)
{
    button_t *b = (button_t *)o;
    if (!mg_is_button(o)) return;
    char *copy = mg_strdup(text);
    if (!copy) return;                  /* out of memory: keep the old text */
    mg_free(b->text);
    b->text = copy;
    mg_obj_invalidate(o);
}

#else
typedef int mg_unused_t;
#endif
