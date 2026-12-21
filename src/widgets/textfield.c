/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_TEXTFIELD

typedef struct {
    mui_obj_t o;
    const mui_font_t *font;
    char *text;
    uint16_t cap, len, blink;
    bool cursor;
} field_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    field_t *f = (field_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    mui_draw_fill(c, r, s->surface);
    mui_draw_frame(c, r, mui_widget_color(o, (o->flags & MUI_F_FOCUSED) ? s->accent : s->control));
    mui_rect_t in = mui_rect(r.x + 4, r.y + 1, r.w - 8, r.h - 2);
    int w = mui_text_width(f->font ? f->font : s->font, f->text);
    int align = w > in.w - 2 ? 2 : 0;      /* keep the end visible */
    mui_draw_text_in(c, in, f->font, f->text, mui_is_disabled(o) ? s->disabled : s->text, align);
    if ((o->flags & MUI_F_FOCUSED) && f->cursor)
        mui_draw_fill(c, mui_rect(align ? in.x + in.w - 1 : in.x + w, r.y + 3, 1, r.h - 6), s->text);
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    field_t *f = (field_t *)o;
    if (in->type == MUI_IN_PRESS || in->type == MUI_IN_RELEASE) return true;
    if (in->type != MUI_IN_KEY) return false;
    uint32_t k = in->key;
    if (k == MUI_KEY_ENTER) { mui_emit(o, MUI_EV_SUBMIT); return true; }
    if (k == MUI_KEY_BACKSPACE) {
        if (!f->len) return true;
        do f->len--; while (f->len && ((uint8_t)f->text[f->len] & 0xC0u) == 0x80u);
    } else if (k >= 32 && k < 0x110000u && k != 127) {
        int n = k < 0x80 ? 1 : k < 0x800 ? 2 : k < 0x10000 ? 3 : 4;
        if (f->len + n >= f->cap) return true;
        char *p = f->text + f->len;
        if (n == 1) p[0] = (char)k;
        else {
            for (int i = n - 1; i > 0; i--, k >>= 6) p[i] = (char)(0x80u | (k & 0x3Fu));
            p[0] = (char)((0xF00u >> n) | k);
        }
        f->len = (uint16_t)(f->len + n);
    } else {
        return false;
    }
    f->text[f->len] = 0;
    mui_obj_invalidate(o);
    mui_emit(o, MUI_EV_CHANGED);
    return true;
}
static void tick(mui_obj_t *o, uint32_t ms)
{
    field_t *f = (field_t *)o;
    if (!(o->flags & MUI_F_FOCUSED)) return;
    f->blink = (uint16_t)((f->blink + ms) % 1000u);
    if (f->cursor != (f->blink < 500)) {
        f->cursor = f->blink < 500;
        mui_obj_invalidate(o);
    }
}
static void destroy(mui_obj_t *o) { mui_free(((field_t *)o)->text); }
static const mui_class_t cls = { .draw = draw, .input = input, .tick = tick, .destroy = destroy, .focus = MUI_FOCUS_CLICK,
                                 .font_offset = offsetof(field_t, font) };

bool mui_is_textfield(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_textfield_create(mui_obj_t *parent, uint16_t capacity)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(field_t));
    if (!o) return NULL;
    field_t *f = (field_t *)o;
    f->cap = capacity ? capacity : 1;
    f->cursor = true;
    f->text = (char *)mui_malloc(f->cap);
    if (!f->text) { mui_obj_delete(o); return NULL; }
    mui_obj_set_size(o, 140, mui_row_height());
    return o;
}
void mui_textfield_set(mui_obj_t *o, const char *text)
{
    field_t *f = (field_t *)o;
    if (!mui_is_textfield(o) || !text) return;
    size_t n = strlen(text);
    if (n >= f->cap) {
        n = f->cap - 1u;
        while (n && ((uint8_t)text[n] & 0xC0u) == 0x80u) n--;
    }
    memcpy(f->text, text, n);
    f->text[n] = 0;
    f->len = (uint16_t)n;
    mui_obj_invalidate(o);
}
const char *mui_textfield_text(const mui_obj_t *o) { return mui_is_textfield(o) ? ((const field_t *)o)->text : ""; }

#else
typedef int mui_unused_t;
#endif
