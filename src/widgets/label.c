/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_LABEL

typedef struct {
    mui_obj_t o;
    const mui_font_t *font;
    const char *text;
    char *owned;
    mui_color_t color;
    bool has_color;
    uint8_t align, wrap;
#if MUI_CFG_TEXT_SPACING
    int8_t letter, line;
#endif
} label_t;

/* The text functions use the spacing that is set when they run. These put a
 * label's spacing in place for a measurement or a draw, and take it out. */
#if MUI_CFG_TEXT_SPACING
static mui_text_spacing_t spacing_on(const label_t *l)
{
    const mui_style_t *s = mui_obj_style(&l->o);
    mui_text_spacing_t sp;
    sp.letter = (int8_t)(s->letter_spacing + l->letter);
    sp.line = (int8_t)(s->line_spacing + l->line);
    return mui_set_text_spacing(sp);
}
#define SPACING_ON(l) mui_text_spacing_t saved_spacing = spacing_on(l)
#define SPACING_OFF() mui_set_text_spacing(saved_spacing)
#else
#define SPACING_ON(l) (void)0
#define SPACING_OFF() (void)0
#endif

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    label_t *l = (label_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    mui_color_t color = mui_is_disabled(o) ? s->disabled : l->has_color ? l->color : s->text;
    SPACING_ON(l);
    mui_draw_text_box(c, r, l->font, l->text, color, (mui_text_align_t)l->align, (mui_wrap_t)l->wrap);
    SPACING_OFF();
}
static void destroy(mui_obj_t *o) { mui_free(((label_t *)o)->owned); }
static const mui_class_t cls = { .through = true, .draw = draw, .destroy = destroy,
                                 .font_offset = offsetof(label_t, font) };

bool mui_is_label(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

/* A wrapping label is as tall as its text needs. */
static void fit_height(label_t *l)
{
    if (l->wrap == MUI_WRAP_WORDS) {
        SPACING_ON(l);
        mui_obj_set_size(&l->o, l->o.rect.w, mui_text_box_height(l->font, l->text, l->o.rect.w));
        SPACING_OFF();
    }
}

/* Sizes a one-line label to its text */
static void fit_line(label_t *l)
{
    const mui_font_t *font = l->font ? l->font : mui_style()->font;
    SPACING_ON(l);
    mui_obj_set_size(&l->o, mui_text_width(font, l->text), mui_font_height(font));
    SPACING_OFF();
}

static void set_text(mui_obj_t *o, const char *text, char *owned)
{
    label_t *l = (label_t *)o;
    mui_free(l->owned);
    l->owned = owned;
    l->text = owned ? owned : text;
    fit_height(l);
    mui_obj_invalidate(o);
}

mui_obj_t *mui_label_create(mui_obj_t *parent, const char *text)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(label_t));
    if (!o) return NULL;
    char *copy = mui_strdup(text);
    if (!copy) { mui_obj_delete(o); return NULL; }
    set_text(o, NULL, copy);
    fit_line((label_t *)o);
    return o;
}
void mui_label_set_text(mui_obj_t *o, const char *text)
{
    char *copy = mui_is_label(o) ? mui_strdup(text) : NULL;
    if (copy) set_text(o, NULL, copy);      /* out of memory: keep the old text */
}
void mui_label_set_text_static(mui_obj_t *o, const char *text) { if (mui_is_label(o)) set_text(o, text, NULL); }
const char *mui_label_text(const mui_obj_t *o)
{
    const label_t *l = (const label_t *)o;
    return mui_is_label(o) && l->text ? l->text : "";
}
void mui_label_set_font(mui_obj_t *o, const mui_font_t *font)
{
    label_t *l = (label_t *)o;
    if (!mui_is_label(o)) return;
    l->font = font;
    if (l->wrap == MUI_WRAP_WORDS) fit_height(l);
    else fit_line(l);
    mui_obj_invalidate(o);
}
void mui_label_set_align(mui_obj_t *o, mui_text_align_t align)
{
    if (!mui_is_label(o)) return;
    ((label_t *)o)->align = (uint8_t)align;
    mui_obj_invalidate(o);
}
void mui_label_set_color(mui_obj_t *o, mui_color_t color)
{
    label_t *l = (label_t *)o;
    if (!mui_is_label(o)) return;
    l->color = color;
    l->has_color = true;
    mui_obj_invalidate(o);
}
void mui_label_set_wrap(mui_obj_t *o, mui_wrap_t wrap)
{
    label_t *l = (label_t *)o;
    if (!mui_is_label(o)) return;
    l->wrap = (uint8_t)wrap;
    fit_height(l);
    mui_obj_invalidate(o);
}
#if MUI_CFG_TEXT_SPACING
void mui_label_set_spacing(mui_obj_t *o, int8_t letter, int8_t line)
{
    label_t *l = (label_t *)o;
    if (!mui_is_label(o)) return;
    l->letter = letter;
    l->line = line;
    if (l->wrap == MUI_WRAP_WORDS) fit_height(l);
    else fit_line(l);
    mui_obj_invalidate(o);
}
#endif

#else
typedef int mui_unused_t;
#endif
