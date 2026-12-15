#include "../mg_internal.h"

#if MG_USE_TEXTFIELD

typedef struct {
    mg_obj_t o;
    const mg_font_t *font;
    char *text;
    uint16_t cap, len, blink;
    bool cursor;
} field_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    field_t *f = (field_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    mg_draw_fill(c, r, s->surface);
    mg_draw_frame(c, r, mg_widget_color(o, (o->flags & MG_F_FOCUSED) ? s->accent : s->control));
    mg_rect_t in = mg_rect(r.x + 4, r.y + 1, r.w - 8, r.h - 2);
    int w = mg_text_width(f->font ? f->font : s->font, f->text);
    int align = w > in.w - 2 ? 2 : 0;      /* keep the end visible */
    mg_draw_text_in(c, in, f->font, f->text, mg_is_disabled(o) ? s->disabled : s->text, align);
    if ((o->flags & MG_F_FOCUSED) && f->cursor)
        mg_draw_fill(c, mg_rect(align ? in.x + in.w - 1 : in.x + w, r.y + 3, 1, r.h - 6), s->text);
}

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    field_t *f = (field_t *)o;
    if (in->type == MG_IN_PRESS || in->type == MG_IN_RELEASE) return true;
    if (in->type != MG_IN_KEY) return false;
    uint32_t k = in->key;
    if (k == MG_KEY_ENTER) { mg_emit(o, MG_EV_SUBMIT); return true; }
    if (k == MG_KEY_BACKSPACE) {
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
    mg_obj_invalidate(o);
    mg_emit(o, MG_EV_CHANGED);
    return true;
}
static void tick(mg_obj_t *o, uint32_t ms)
{
    field_t *f = (field_t *)o;
    if (!(o->flags & MG_F_FOCUSED)) return;
    f->blink = (uint16_t)((f->blink + ms) % 1000u);
    if (f->cursor != (f->blink < 500)) {
        f->cursor = f->blink < 500;
        mg_obj_invalidate(o);
    }
}
static void destroy(mg_obj_t *o) { mg_free(((field_t *)o)->text); }
static const mg_class_t cls = { .draw = draw, .input = input, .tick = tick, .destroy = destroy, .focus = MG_FOCUS_CLICK,
                                .font_offset = offsetof(field_t, font) };

bool mg_is_textfield(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_textfield_create(mg_obj_t *parent, uint16_t capacity)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(field_t));
    if (!o) return NULL;
    field_t *f = (field_t *)o;
    f->cap = capacity ? capacity : 1;
    f->cursor = true;
    f->text = (char *)mg_malloc(f->cap);
    if (!f->text) { mg_obj_delete(o); return NULL; }
    mg_obj_set_size(o, 140, mg_row_height());
    return o;
}
void mg_textfield_set(mg_obj_t *o, const char *text)
{
    field_t *f = (field_t *)o;
    if (!mg_is_textfield(o) || !text) return;
    size_t n = strlen(text);
    if (n >= f->cap) {
        n = f->cap - 1u;
        while (n && ((uint8_t)text[n] & 0xC0u) == 0x80u) n--;
    }
    memcpy(f->text, text, n);
    f->text[n] = 0;
    f->len = (uint16_t)n;
    mg_obj_invalidate(o);
}
const char *mg_textfield_text(const mg_obj_t *o) { return mg_is_textfield(o) ? ((const field_t *)o)->text : ""; }

#else
typedef int mg_unused_t;
#endif
