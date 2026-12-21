/* SPDX-License-Identifier: Apache-2.0 */
/* What several widgets do in the same way. Each part has the switches of the widgets that use it,
 * so that a build without them doesn't hold it. */
#include "mui_internal.h"

/* -------------------------------------------------------------- boxes with a border */

#if MUI_USE_TEXTFIELD || MUI_USE_TEXTAREA || MUI_USE_LISTBOX || MUI_USE_COMBOBOX || MUI_USE_ROLLER
void mui_draw_well(const mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const mui_style_t *s = mui_obj_style(o);
    mui_draw_fill(c, r, s->surface);
    mui_draw_frame(c, r, mui_widget_color(o, (o->flags & MUI_F_FOCUSED) ? s->accent : s->control));
}
#endif

/* ----------------------------------------------------------------- taps and keys */

#if MUI_USE_BUTTON || MUI_USE_CHECKBOX || MUI_USE_RADIO || MUI_USE_TOGGLE || MUI_USE_COMBOBOX
bool mui_tap_input(mui_obj_t *o, const mui_input_t *in, void (*act)(mui_obj_t *o))
{
    if (in->type == MUI_IN_PRESS) return true;
    if ((in->type == MUI_IN_RELEASE && in->inside) || (in->type == MUI_IN_KEY && in->key == MUI_KEY_ENTER)) {
        act(o);
        return true;
    }
    return false;
}
#endif

#if MUI_USE_LISTBOX || MUI_USE_ROLLER || MUI_USE_SCROLLBAR
int mui_key_step(uint32_t key)
{
    if (key == MUI_KEY_UP || key == MUI_KEY_LEFT) return -1;
    return key == MUI_KEY_DOWN || key == MUI_KEY_RIGHT;
}
#endif

#if MUI_USE_LISTBOX || MUI_USE_ROLLER || MUI_USE_TEXTAREA
int16_t mui_add_drag(int16_t dragged, int dy) { return mui_clamp16(dragged + (dy < 0 ? -dy : dy), 0, 1000); }
#endif

/* ------------------------------------------------------------- text that is typed */

#if MUI_USE_TEXTFIELD || MUI_USE_TEXTAREA
int mui_utf8_put(char *to, uint32_t k)
{
    if (k < 32 || k >= 0x110000u || k == 127) return 0;
    if (k < 0x80) { *to = (char)k; return 1; }
    const int n = k < 0x800 ? 2 : k < 0x10000 ? 3 : 4;
    for (int i = n - 1; i > 0; i--, k >>= 6) to[i] = (char)(0x80u | (k & 0x3Fu));
    to[0] = (char)((0xF00u >> n) | k);
    return n;
}

uint16_t mui_text_fit(char *to, const char *text, uint16_t cap)
{
    size_t n = strlen(text);
    if (n >= cap) {
        n = cap - 1u;
        while (n && ((uint8_t)text[n] & 0xC0u) == 0x80u) n--;
    }
    memcpy(to, text, n);
    to[n] = 0;
    return (uint16_t)n;
}

void mui_blink(mui_obj_t *o, uint16_t *ms, bool *cursor, uint32_t passed)
{
    if (!(o->flags & MUI_F_FOCUSED)) return;
    passed += *ms;
    if (passed >= 1000) passed %= 1000;         /* a division is slow */
    *ms = (uint16_t)passed;
    if (*cursor != (passed < 500)) {
        *cursor = passed < 500;
        mui_obj_invalidate(o);
    }
}
#endif

/* ------------------------------------------------------------- a value in a range */

#if MUI_USE_SLIDER || MUI_USE_ARC
void mui_ranged_set(mui_obj_t *o, int16_t value)
{
    mui_ranged_t *r = (mui_ranged_t *)o;
    r->value = mui_clamp16(value, r->min, r->max);
    mui_obj_invalidate(o);
}

int mui_ranged_part(const mui_obj_t *o, int size)
{
    const mui_ranged_t *r = (const mui_ranged_t *)o;
    const int span = r->max - r->min;
    return span ? (int)((int32_t)size * (r->value - r->min) / span) : 0;
}

bool mui_ranged_input(mui_obj_t *o, const mui_input_t *in, int32_t part, int32_t size)
{
    mui_ranged_t *r = (mui_ranged_t *)o;
    const int32_t span = r->max - r->min;
    int32_t value = r->value;
    if (in->type == MUI_IN_PRESS || in->type == MUI_IN_DRAG) {
        if (size <= 0) return true;
        value = r->min + (part * span + size / 2) / size;
    } else if (in->type == MUI_IN_KEY) {
        const int32_t step = span >= 20 ? span / 20 : 1;
        if (in->key == MUI_KEY_LEFT || in->key == MUI_KEY_DOWN) value -= step;
        else if (in->key == MUI_KEY_RIGHT || in->key == MUI_KEY_UP) value += step;
        else return false;
    } else {
        return in->type == MUI_IN_RELEASE;
    }
    value = mui_clamp16((int)value, r->min, r->max);
    if (value != r->value) {
        r->value = (int16_t)value;
        mui_obj_invalidate(o);
        mui_emit(o, MUI_EV_CHANGED);
    }
    return true;
}
#endif

/* ------------------------------------------------------- a mark to the left of a text */

#if MUI_USE_CHECKBOX || MUI_USE_RADIO
mui_obj_t *mui_marked_new(mui_obj_t *parent, const mui_class_t *cls, size_t size, const char *text)
{
    const mui_font_t *font = mui_style()->font;
    mui_obj_t *o = mui_obj_new(parent, cls, size);
    if (!o) return NULL;
    ((mui_marked_t *)o)->text = text;
    mui_obj_set_size(o, (int16_t)(mui_font_height(font) + mui_text_width(font, text) + 12), mui_row_height());
    return o;
}

mui_rect_t mui_marked_box(const mui_obj_t *o, mui_rect_t r)
{
    const int size = mui_font_height(mui_obj_style(o)->font);
    return mui_rect(r.x + 2, r.y + (r.h - size) / 2, size, size);
}

void mui_marked_text(const mui_obj_t *o, mui_canvas_t *c, mui_rect_t r, int size)
{
    const mui_marked_t *m = (const mui_marked_t *)o;
    const int left = size + 8;
    mui_draw_text_in(c, mui_rect(r.x + left, r.y, r.w - left, r.h), m->font, m->text, mui_obj_style(o)->text, 0);
}
#endif
