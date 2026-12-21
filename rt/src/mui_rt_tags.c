/* SPDX-License-Identifier: Apache-2.0 */
/* The tags that the runtime provides. Each is a separate object, so the linker
 * keeps only the ones that your firmware registers. Each `create` reads the
 * arguments that `rt/tools/mui_screen_write.c` writes for its tag, in order. */
#include <string.h>

#include "mui/mui_rt.h"

#if MUI_USE_LABEL || MUI_USE_BUTTON
/* A widget that sizes itself to its text gets the size again when the text
 * arrives, unless the document fixed that size. */
static void fit(mui_obj_t *o, uint8_t fixed, int extra_w, int extra_h, const char *text)
{
    const mui_font_t *font = mui_obj_style(o)->font;
    mui_rect_t r = mui_obj_screen_rect(o);
    int w = fixed & MUI_RT_FIXED_W ? r.w : mui_text_width(font, text) + extra_w;
    int h = fixed & MUI_RT_FIXED_H ? r.h : mui_font_height(font) + extra_h;
    mui_obj_set_size(o, (int16_t)w, (int16_t)h);
}
#endif

#if MUI_RT_THEME
/* By number, as the compiler writes `theme`: light, dark, mono, mui-light, mui-dark */
static void (*const k_themes[])(void) = { mui_style_light, mui_style_dark, mui_style_mono, mui_style_mui_light, mui_style_mui_dark };
#endif

/* the root: an invisible container the size of its parent. Its argument is the
 * theme's number, or 255 for none. */
static mui_obj_t *create_mui(mui_obj_t *parent, mui_rt_args_t *a)
{
#if MUI_RT_THEME
    const uint8_t theme = mui_rt_u8(a);
    if (theme < sizeof k_themes / sizeof k_themes[0]) k_themes[theme]();
#else
    (void)a;
#endif
    mui_obj_t *o = mui_obj_new(parent, &mui_plain_class, sizeof(mui_obj_t));
    if (o) {
        mui_rect_t pr = mui_obj_screen_rect(parent);
        mui_obj_set_size(o, pr.w, pr.h);
    }
    return o;
}
const mui_rt_tag_t mui_rt_tag_mui = { MUI_RT_TAG_MUI, create_mui, NULL, NULL, NULL };

#if MUI_USE_PANEL
/* 1 for `bg="none"`: no fill, border, or shadow, and it still clips and lays out its children */
static mui_obj_t *create_panel(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_panel_create(parent);
#if MUI_CFG_PANEL_NONE
    if (o && mui_rt_u8(a)) mui_panel_set_box(o, false);
#else
    (void)a;
#endif
    return o;
}
const mui_rt_tag_t mui_rt_tag_panel = { MUI_RT_TAG_PANEL, create_panel, NULL, NULL, NULL };
#endif

#if MUI_USE_LABEL
/* the `text` attribute, the alignment, and the wrap, or 255 for none */
static mui_obj_t *create_label(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_label_create(parent, mui_rt_str(a));
    if (!o) return NULL;
    mui_label_set_align(o, (mui_text_align_t)mui_rt_u8(a));
    const uint8_t wrap = mui_rt_u8(a);
    if (wrap != 255) mui_label_set_wrap(o, (mui_wrap_t)wrap);
    return o;
}
static void text_label(mui_obj_t *o, const char *text, uint8_t fixed)
{
    mui_label_set_text(o, text);
    fit(o, fixed, 0, 0, text);
}
const mui_rt_tag_t mui_rt_tag_label = { MUI_RT_TAG_LABEL, create_label, text_label, NULL, NULL };
#endif

#if MUI_USE_BUTTON
/* the `text` attribute */
static mui_obj_t *create_button(mui_obj_t *parent, mui_rt_args_t *a)
{
    return mui_button_create(parent, mui_rt_str(a));
}
static void text_button(mui_obj_t *o, const char *text, uint8_t fixed)
{
    mui_button_set_text(o, text);
    fit(o, fixed, 16, 8, text);
}
const mui_rt_tag_t mui_rt_tag_button = { MUI_RT_TAG_BUTTON, create_button, text_button, NULL, NULL };
#endif

#if MUI_USE_CHECKBOX
/* the text, and `checked` */
static mui_obj_t *create_checkbox(mui_obj_t *parent, mui_rt_args_t *a)
{
    const char *kept = mui_rt_keep(mui_rt_str(a));
    mui_obj_t *o = kept ? mui_checkbox_create(parent, kept) : NULL;
    if (o) mui_checkbox_set(o, mui_rt_u8(a) != 0);
    return o;
}
static bool member_checkbox(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_checkbox(o) || strcmp(name, "checked")) return false;
    if (write) mui_checkbox_set(o, *v != 0);
    else *v = mui_checkbox_checked(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_checkbox = { MUI_RT_TAG_CHECKBOX, create_checkbox, NULL, member_checkbox, NULL };
#endif

#if MUI_USE_TOGGLE
/* `on` */
static mui_obj_t *create_toggle(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_toggle_create(parent);
    if (o) mui_toggle_set(o, mui_rt_u8(a) != 0);
    return o;
}
static bool member_toggle(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_toggle(o) || strcmp(name, "checked")) return false;
    if (write) mui_toggle_set(o, *v != 0);
    else *v = mui_toggle_on(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_toggle = { MUI_RT_TAG_TOGGLE, create_toggle, NULL, member_toggle, NULL };
#endif

#if MUI_USE_SLIDER
/* `min`, `max`, and `value`. The compiler checks that `max` is above `min`. */
static mui_obj_t *create_slider(mui_obj_t *parent, mui_rt_args_t *a)
{
    int16_t min = mui_rt_i16(a), max = mui_rt_i16(a);
    mui_obj_t *o = mui_slider_create(parent, min, max);
    if (o) mui_slider_set(o, mui_rt_i16(a));
    return o;
}
static bool member_slider(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_slider(o) || strcmp(name, "value")) return false;
    if (write) mui_slider_set(o, (int16_t)*v);
    else *v = mui_slider_value(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_slider = { MUI_RT_TAG_SLIDER, create_slider, NULL, member_slider, NULL };
#endif

#if MUI_USE_PROGRESS
/* `value` */
static mui_obj_t *create_progress(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_progress_create(parent);
    if (o) mui_progress_set(o, mui_rt_i16(a));
    return o;
}
static bool member_progress(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_progress(o) || strcmp(name, "value")) return false;
    if (write) mui_progress_set(o, (int16_t)*v);
#if MUI_RT_PROPS_EXTRA
    else *v = mui_progress_value(o);
#else
    else return false;
#endif
    return true;
}
const mui_rt_tag_t mui_rt_tag_progress = { MUI_RT_TAG_PROGRESS, create_progress, NULL, member_progress, NULL };
#endif

#if MUI_USE_SEPARATOR
static mui_obj_t *create_separator(mui_obj_t *parent, mui_rt_args_t *a)
{
    (void)a;
    return mui_separator_create(parent);
}
const mui_rt_tag_t mui_rt_tag_separator = { MUI_RT_TAG_SEPARATOR, create_separator, NULL, NULL, NULL };
#endif

#if MUI_USE_TEXTFIELD
/* `capacity`, and `text` */
static mui_obj_t *create_textfield(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_textfield_create(parent, (uint16_t)mui_rt_i16(a));
    const char *t = mui_rt_str(a);
    if (o && *t) mui_textfield_set(o, t);
    static mui_rt_text_t text = { mui_is_textfield, mui_textfield_text, mui_textfield_set, NULL };
    if (o) mui_rt_use_text(&text);
    return o;
}
const mui_rt_tag_t mui_rt_tag_textfield = { MUI_RT_TAG_TEXTFIELD, create_textfield, NULL, NULL, NULL };
#endif

#if MUI_USE_IMAGE
/* `src`, the name for the resolver */
static mui_obj_t *create_image(mui_obj_t *parent, mui_rt_args_t *a)
{
    const mui_image_t *img = (const mui_image_t *)mui_rt_resolve('i', mui_rt_str(a));
    return img ? mui_image_create(parent, img) : NULL;
}
const mui_rt_tag_t mui_rt_tag_image = { MUI_RT_TAG_IMAGE, create_image, NULL, NULL, NULL };
#endif

/* -------------------------------------------------------------------- layout */

#if MUI_USE_FLEX
/* `gap`, `padding`, `justify`, `align`, `wrap`, and `autosize`: 0, 1, or 2 for
 * "fit the content if the parent is a flex container", which the compiler
 * writes when the element has no `autosize`, `w`, or `h` */
static mui_obj_t *create_flex(mui_obj_t *parent, mui_rt_args_t *a, mui_flex_dir_t dir)
{
    mui_obj_t *o = mui_flex_create(parent, dir);
    if (!o) return NULL;
    mui_flex_set_gap(o, mui_rt_u8(a));
    mui_flex_set_padding(o, mui_rt_u8(a));
    mui_flex_set_justify(o, (mui_flex_justify_t)mui_rt_u8(a));
    mui_flex_set_align(o, (mui_flex_align_t)mui_rt_u8(a));
    const uint8_t wrap = mui_rt_u8(a), autosize = mui_rt_u8(a);
#if MUI_CFG_FLEX_WRAP
    mui_flex_set_wrap(o, wrap != 0);
#else
    (void)wrap;
#endif
#if MUI_CFG_FLEX_AUTOSIZE
    mui_flex_set_autosize(o, autosize == 2 ? mui_is_flex(parent) : autosize != 0);
#else
    (void)autosize;
#endif
    return o;
}
static mui_obj_t *create_row(mui_obj_t *parent, mui_rt_args_t *a) { return create_flex(parent, a, MUI_FLEX_ROW); }
static mui_obj_t *create_column(mui_obj_t *parent, mui_rt_args_t *a) { return create_flex(parent, a, MUI_FLEX_COLUMN); }
/* a child of a flex container: kind 0, then grow, margin, and its own alignment */
static void place_flex(mui_obj_t *child, mui_rt_args_t *a)
{
    if (mui_rt_u8(a) != MUI_RT_PLACE_FLEX || !mui_is_flex(child->parent)) return;
    const uint8_t grow = mui_rt_u8(a), margin = mui_rt_u8(a);
    mui_flex_item(child, grow, margin, mui_rt_u8(a));
}
const mui_rt_tag_t mui_rt_tag_row = { MUI_RT_TAG_ROW, create_row, NULL, NULL, place_flex };
/* with both registered, a child is placed twice, with the same result */
const mui_rt_tag_t mui_rt_tag_column = { MUI_RT_TAG_COLUMN, create_column, NULL, NULL, place_flex };
#endif

#if MUI_USE_GRID
/* Track sizes, which the grid keeps, so the document owns a copy: a count, then
 * pixels, or shares of what is left, as `MUI_FR()` makes them */
static const int16_t *keep_tracks(mui_rt_args_t *a, uint8_t *count)
{
    uint8_t n = mui_rt_u8(a);
    int16_t *t = (int16_t *)mui_rt_keep_data(NULL, (n ? n : 1u) * sizeof *t);
    for (uint8_t i = 0; t && i < n; i++) t[i] = mui_rt_i16(a);
    if (t && !n) { t[0] = MUI_FR(1); n = 1; }     /* one track that fills the space */
    *count = n;
    return t;
}

/* the rows, the columns, and `gap` */
static mui_obj_t *create_grid(mui_obj_t *parent, mui_rt_args_t *a)
{
    uint8_t nr, nc;
    const int16_t *rows = keep_tracks(a, &nr), *cols = keep_tracks(a, &nc);
    mui_obj_t *o = rows && cols ? mui_grid_create(parent, rows, nr, cols, nc) : NULL;
    if (o) mui_grid_set_gap(o, mui_rt_u8(a));
    return o;
}
/* a child of a grid: kind 1, then its row, column, spans, and how it sits in them */
static void place_grid(mui_obj_t *child, mui_rt_args_t *a)
{
    if (mui_rt_u8(a) != MUI_RT_PLACE_GRID || !mui_is_grid(child->parent)) return;
    const uint8_t row = mui_rt_u8(a), col = mui_rt_u8(a), rows = mui_rt_u8(a), cols = mui_rt_u8(a);
    mui_grid_place_span(child, row, col, rows, cols, (mui_align_t)mui_rt_u8(a));
}
const mui_rt_tag_t mui_rt_tag_grid = { MUI_RT_TAG_GRID, create_grid, NULL, NULL, place_grid };
#endif

/* ------------------------------------------------------------------ widgets */

#if MUI_USE_TABVIEW
/* `selected` on a `tabview` picks the tab that shows first. The tabs come after
 * the tabview, so the tabview leaves its choice here for its `tab` elements. */
static const mui_obj_t *g_tabs_obj;
static uint8_t g_tabs_added, g_tabs_want;

/* `selected` */
static mui_obj_t *create_tabview(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_tabview_create(parent);
    if (o) {
        g_tabs_obj = o;
        g_tabs_added = 0;
        g_tabs_want = mui_rt_u8(a);
    }
    return o;
}
static bool member_tabview(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_tabview(o) || strcmp(name, "selected")) return false;
    if (write) mui_tabview_select(o, (uint8_t)(*v < 0 ? 0 : *v > 255 ? 255 : *v));
    else *v = mui_tabview_selected(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_tabview = { MUI_RT_TAG_TABVIEW, create_tabview, NULL, member_tabview, NULL };

/* A `tab` is the page, so the elements inside it are the page's content. Its
 * argument is `title`. */
static mui_obj_t *create_tab(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *page = mui_is_tabview(parent) ? mui_tabview_add(parent, mui_rt_str(a)) : NULL;
    if (page && parent == g_tabs_obj && g_tabs_added++ == g_tabs_want) mui_tabview_select(parent, g_tabs_want);
    return page;
}
const mui_rt_tag_t mui_rt_tag_tab = { MUI_RT_TAG_TAB, create_tab, NULL, NULL, NULL };
#endif

#if MUI_USE_KEYBOARD
static mui_obj_t *create_keyboard(mui_obj_t *parent, mui_rt_args_t *a)
{
    (void)a;
    return mui_keyboard_create(parent);
}
const mui_rt_tag_t mui_rt_tag_keyboard = { MUI_RT_TAG_KEYBOARD, create_keyboard, NULL, NULL, NULL };
#endif

#if MUI_USE_DIALOG
static bool g_preview;
void mui_rt_set_preview(bool on) { g_preview = on; }

/* A dialog is a popup on the screen that deletes itself when the user answers,
 * so a closed dialog is a hidden, empty label that keeps the id. A script opens
 * a dialog by adding a template that holds a `<dialog open="true">`. Its
 * arguments: flags (1: `open`; 2: it has a `title`; 4: it has a `message`), the
 * title, the message, the number of buttons, and their names. */
static mui_obj_t *create_dialog(mui_obj_t *parent, mui_rt_args_t *a)
{
    const char *names[6];
    const uint8_t flags = mui_rt_u8(a);
    const char *title = mui_rt_str(a), *message = mui_rt_str(a);
    uint8_t n = mui_rt_u8(a);
    if (!(flags & 1u) && !g_preview) {
        mui_obj_t *closed = mui_label_create(parent, "");
        if (closed) mui_obj_set_hidden(closed, true);
        return closed;
    }
    if (n > 6) n = 6;
    for (uint8_t i = 0; i < n; i++) names[i] = mui_rt_str(a);
    mui_obj_t *d = mui_dialog_create(flags & 2u ? title : NULL, flags & 4u ? message : NULL, names, n);
    if (d && !mui_rt_own(d)) { mui_obj_delete(d); return NULL; }
    return d;
}
static bool member_dialog(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (write || !mui_is_dialog(o) || strcmp(name, "choice")) return false;
    *v = mui_dialog_choice(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_dialog = { MUI_RT_TAG_DIALOG, create_dialog, NULL, member_dialog, NULL };
#endif
