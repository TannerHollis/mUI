/* The tags that the runtime provides. Each is a separate object, so the linker
 * keeps only the ones that your firmware registers. */
#include <string.h>

#include "mgui/mg_rt.h"

/* A widget that sizes itself to its text gets the size again when the text
 * arrives, unless the document fixed that size. */
static void fit(mg_obj_t *o, uint8_t fixed, int extra_w, int extra_h, const char *text)
{
    const mg_font_t *font = mg_obj_style(o)->font;
    mg_rect_t r = mg_obj_screen_rect(o);
    int w = fixed & MG_RT_FIXED_W ? r.w : mg_text_width(font, text) + extra_w;
    int h = fixed & MG_RT_FIXED_H ? r.h : mg_font_height(font) + extra_h;
    mg_obj_set_size(o, (int16_t)w, (int16_t)h);
}

static const char *text_attr(const mg_rt_attrs_t *a)
{
    const char *t = mg_rt_attr(a, "text");
    return t ? t : "";
}

/* the root: an invisible container the size of its parent */
static mg_obj_t *create_mgui(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    (void)a;
    mg_obj_t *o = mg_obj_new(parent, &mg_plain_class, sizeof(mg_obj_t));
    if (o) {
        mg_rect_t pr = mg_obj_screen_rect(parent);
        mg_obj_set_size(o, pr.w, pr.h);
    }
    return o;
}
const mg_rt_tag_t mg_rt_tag_mgui = { "mgui", create_mgui, NULL };

#if MG_USE_PANEL
static mg_obj_t *create_panel(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    (void)a;
    return mg_panel_create(parent);
}
const mg_rt_tag_t mg_rt_tag_panel = { "panel", create_panel, NULL };
#endif

#if MG_USE_LABEL
static mg_obj_t *create_label(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    mg_obj_t *o = mg_label_create(parent, text_attr(a));
    const char *s;
    if (!o) return NULL;
    if ((s = mg_rt_attr(a, "align")))
        mg_label_set_align(o, !strcmp(s, "center") ? MG_TEXT_CENTER : !strcmp(s, "right") ? MG_TEXT_RIGHT : MG_TEXT_LEFT);
    if ((s = mg_rt_attr(a, "wrap")))
        mg_label_set_wrap(o, !strcmp(s, "words") ? MG_WRAP_WORDS : !strcmp(s, "ellipsis") ? MG_WRAP_ELLIPSIS : MG_WRAP_NONE);
    return o;
}
static void text_label(mg_obj_t *o, const char *text, uint8_t fixed)
{
    mg_label_set_text(o, text);
    fit(o, fixed, 0, 0, text);
}
const mg_rt_tag_t mg_rt_tag_label = { "label", create_label, text_label };
#endif

#if MG_USE_BUTTON
static mg_obj_t *create_button(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    return mg_button_create(parent, text_attr(a));
}
static void text_button(mg_obj_t *o, const char *text, uint8_t fixed)
{
    mg_button_set_text(o, text);
    fit(o, fixed, 16, 8, text);
}
const mg_rt_tag_t mg_rt_tag_button = { "button", create_button, text_button };
#endif

#if MG_USE_CHECKBOX
static mg_obj_t *create_checkbox(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    const char *kept = mg_rt_keep(text_attr(a));
    mg_obj_t *o = kept ? mg_checkbox_create(parent, kept) : NULL;
    if (o) mg_checkbox_set(o, mg_rt_attr_bool(a, "checked", false));
    return o;
}
const mg_rt_tag_t mg_rt_tag_checkbox = { "checkbox", create_checkbox, NULL };
#endif

#if MG_USE_TOGGLE
static mg_obj_t *create_toggle(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    mg_obj_t *o = mg_toggle_create(parent);
    if (o) mg_toggle_set(o, mg_rt_attr_bool(a, "on", false));
    return o;
}
const mg_rt_tag_t mg_rt_tag_toggle = { "toggle", create_toggle, NULL };
#endif

#if MG_USE_SLIDER
static mg_obj_t *create_slider(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    int min = (int)mg_rt_attr_int(a, "min", 0), max = (int)mg_rt_attr_int(a, "max", 100);
    if (max <= min) return NULL;
    mg_obj_t *o = mg_slider_create(parent, (int16_t)min, (int16_t)max);
    if (o) mg_slider_set(o, (int16_t)mg_rt_attr_int(a, "value", min));
    return o;
}
const mg_rt_tag_t mg_rt_tag_slider = { "slider", create_slider, NULL };
#endif

#if MG_USE_PROGRESS
static mg_obj_t *create_progress(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    mg_obj_t *o = mg_progress_create(parent);
    if (o) mg_progress_set(o, (int16_t)mg_rt_attr_int(a, "value", 0));
    return o;
}
const mg_rt_tag_t mg_rt_tag_progress = { "progress", create_progress, NULL };
#endif

#if MG_USE_SEPARATOR
static mg_obj_t *create_separator(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    (void)a;
    return mg_separator_create(parent);
}
const mg_rt_tag_t mg_rt_tag_separator = { "separator", create_separator, NULL };
#endif

#if MG_USE_TEXTFIELD
static mg_obj_t *create_textfield(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    int cap = (int)mg_rt_attr_int(a, "capacity", 64);
    mg_obj_t *o = cap > 0 && cap < 4096 ? mg_textfield_create(parent, (uint16_t)cap) : NULL;
    if (o && mg_rt_attr(a, "text")) mg_textfield_set(o, mg_rt_attr(a, "text"));
    return o;
}
const mg_rt_tag_t mg_rt_tag_textfield = { "textfield", create_textfield, NULL };
#endif

#if MG_USE_IMAGE
static mg_obj_t *create_image(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    const mg_image_t *img = (const mg_image_t *)mg_rt_resolve('i', mg_rt_attr(a, "src"));
    return img ? mg_image_create(parent, img) : NULL;
}
const mg_rt_tag_t mg_rt_tag_image = { "image", create_image, NULL };
#endif
