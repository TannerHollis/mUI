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
