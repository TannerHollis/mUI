#include "../mg_internal.h"

#if MG_USE_LABEL

typedef struct {
    mg_obj_t o;
    const mg_font_t *font;
    const char *text;
    char *owned;
    mg_color_t color;
    bool has_color;
    uint8_t align, wrap;
} label_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    label_t *l = (label_t *)o;
    const mg_style_t *s = mg_style();
    mg_color_t color = mg_is_disabled(o) ? s->disabled : l->has_color ? l->color : s->text;
    mg_draw_text_box(c, r, l->font, l->text, color, (mg_text_align_t)l->align, (mg_wrap_t)l->wrap);
}
static void destroy(mg_obj_t *o) { mg_free(((label_t *)o)->owned); }
static const mg_class_t cls = { .draw = draw, .destroy = destroy, .font_offset = offsetof(label_t, font) };

bool mg_is_label(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

/* A wrapping label is as tall as its text needs. */
static void fit_height(label_t *l)
{
    if (l->wrap == MG_WRAP_WORDS)
        mg_obj_set_size(&l->o, l->o.rect.w, mg_text_box_height(l->font, l->text, l->o.rect.w));
}

static void set_text(mg_obj_t *o, const char *text, char *owned)
{
    label_t *l = (label_t *)o;
    mg_free(l->owned);
    l->owned = owned;
    l->text = owned ? owned : text;
    fit_height(l);
    mg_obj_invalidate(o);
}

mg_obj_t *mg_label_create(mg_obj_t *parent, const char *text)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(label_t));
    if (!o) return NULL;
    set_text(o, NULL, mg_strdup(text));
    mg_obj_set_size(o, mg_text_width(mg_style()->font, text), mg_font_height(mg_style()->font));
    return o;
}
void mg_label_set_text(mg_obj_t *o, const char *text) { if (mg_is_label(o)) set_text(o, NULL, mg_strdup(text)); }
void mg_label_set_text_static(mg_obj_t *o, const char *text) { if (mg_is_label(o)) set_text(o, text, NULL); }
const char *mg_label_text(const mg_obj_t *o)
{
    const label_t *l = (const label_t *)o;
    return mg_is_label(o) && l->text ? l->text : "";
}
void mg_label_set_font(mg_obj_t *o, const mg_font_t *font)
{
    label_t *l = (label_t *)o;
    if (!mg_is_label(o)) return;
    l->font = font;
    if (l->wrap == MG_WRAP_WORDS) fit_height(l);
    else mg_obj_set_size(o, mg_text_width(font, mg_label_text(o)), mg_font_height(font));
    mg_obj_invalidate(o);
}
void mg_label_set_align(mg_obj_t *o, mg_text_align_t align)
{
    if (!mg_is_label(o)) return;
    ((label_t *)o)->align = (uint8_t)align;
    mg_obj_invalidate(o);
}
void mg_label_set_color(mg_obj_t *o, mg_color_t color)
{
    label_t *l = (label_t *)o;
    if (!mg_is_label(o)) return;
    l->color = color;
    l->has_color = true;
    mg_obj_invalidate(o);
}
void mg_label_set_wrap(mg_obj_t *o, mg_wrap_t wrap)
{
    label_t *l = (label_t *)o;
    if (!mg_is_label(o)) return;
    l->wrap = (uint8_t)wrap;
    fit_height(l);
    mg_obj_invalidate(o);
}

#else
typedef int mg_unused_t;
#endif
