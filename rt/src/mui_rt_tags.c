/* The tags that the runtime provides. Each is a separate object, so the linker
 * keeps only the ones that your firmware registers. */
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

#if MUI_USE_LABEL || MUI_USE_BUTTON || MUI_USE_CHECKBOX
static const char *text_attr(const mui_rt_attrs_t *a)
{
    const char *t = mui_rt_attr(a, "text");
    return t ? t : "";
}
#endif

#if MUI_RT_THEME
/* An unknown name keeps the style: a document from a newer tool still loads */
static void set_theme(const char *name)
{
    static const struct { char name[10]; void (*apply)(void); } themes[] = {
        { "light", mui_style_light }, { "dark", mui_style_dark }, { "mono", mui_style_mono },
        { "mui-light", mui_style_mui_light }, { "mui-dark", mui_style_mui_dark },
    };
    for (size_t i = 0; name && i < sizeof themes / sizeof themes[0]; i++)
        if (!strcmp(themes[i].name, name)) themes[i].apply();
}
#endif

/* the root: an invisible container the size of its parent */
static mui_obj_t *create_mui(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
#if MUI_RT_THEME
    set_theme(mui_rt_attr(a, "theme"));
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
const mui_rt_tag_t mui_rt_tag_mui = { "mui", create_mui, NULL, NULL, NULL };
/* The name of the root tag before the library was renamed to mUI */
const mui_rt_tag_t mui_rt_tag_mgui = { "mgui", create_mui, NULL, NULL, NULL };

#if MUI_USE_PANEL
static mui_obj_t *create_panel(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    (void)a;
    return mui_panel_create(parent);
}
const mui_rt_tag_t mui_rt_tag_panel = { "panel", create_panel, NULL, NULL, NULL };
#endif

#if MUI_USE_LABEL
static mui_obj_t *create_label(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_label_create(parent, text_attr(a));
    const char *s;
    if (!o) return NULL;
    if ((s = mui_rt_attr(a, "align")))
        mui_label_set_align(o, !strcmp(s, "center") ? MUI_TEXT_CENTER : !strcmp(s, "right") ? MUI_TEXT_RIGHT : MUI_TEXT_LEFT);
    if ((s = mui_rt_attr(a, "wrap")))
        mui_label_set_wrap(o, !strcmp(s, "words") ? MUI_WRAP_WORDS : !strcmp(s, "ellipsis") ? MUI_WRAP_ELLIPSIS : MUI_WRAP_NONE);
    return o;
}
static void text_label(mui_obj_t *o, const char *text, uint8_t fixed)
{
    mui_label_set_text(o, text);
    fit(o, fixed, 0, 0, text);
}
const mui_rt_tag_t mui_rt_tag_label = { "label", create_label, text_label, NULL, NULL };
#endif

#if MUI_USE_BUTTON
static mui_obj_t *create_button(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    return mui_button_create(parent, text_attr(a));
}
static void text_button(mui_obj_t *o, const char *text, uint8_t fixed)
{
    mui_button_set_text(o, text);
    fit(o, fixed, 16, 8, text);
}
const mui_rt_tag_t mui_rt_tag_button = { "button", create_button, text_button, NULL, NULL };
#endif

#if MUI_USE_CHECKBOX
static mui_obj_t *create_checkbox(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    const char *kept = mui_rt_keep(text_attr(a));
    mui_obj_t *o = kept ? mui_checkbox_create(parent, kept) : NULL;
    if (o) mui_checkbox_set(o, mui_rt_attr_bool(a, "checked", false));
    return o;
}
static bool member_checkbox(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_checkbox(o) || strcmp(name, "checked")) return false;
    if (write) mui_checkbox_set(o, *v != 0);
    else *v = mui_checkbox_checked(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_checkbox = { "checkbox", create_checkbox, NULL, member_checkbox, NULL };
#endif

#if MUI_USE_TOGGLE
static mui_obj_t *create_toggle(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_toggle_create(parent);
    if (o) mui_toggle_set(o, mui_rt_attr_bool(a, "on", false));
    return o;
}
static bool member_toggle(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_toggle(o) || strcmp(name, "checked")) return false;
    if (write) mui_toggle_set(o, *v != 0);
    else *v = mui_toggle_on(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_toggle = { "toggle", create_toggle, NULL, member_toggle, NULL };
#endif

#if MUI_USE_SLIDER
static mui_obj_t *create_slider(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    int min = (int)mui_rt_attr_int(a, "min", 0), max = (int)mui_rt_attr_int(a, "max", 100);
    if (max <= min) return NULL;
    mui_obj_t *o = mui_slider_create(parent, (int16_t)min, (int16_t)max);
    if (o) mui_slider_set(o, (int16_t)mui_rt_attr_int(a, "value", min));
    return o;
}
static bool member_slider(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_slider(o) || strcmp(name, "value")) return false;
    if (write) mui_slider_set(o, (int16_t)*v);
    else *v = mui_slider_value(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_slider = { "slider", create_slider, NULL, member_slider, NULL };
#endif

#if MUI_USE_PROGRESS
static mui_obj_t *create_progress(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_progress_create(parent);
    if (o) mui_progress_set(o, (int16_t)mui_rt_attr_int(a, "value", 0));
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
const mui_rt_tag_t mui_rt_tag_progress = { "progress", create_progress, NULL, member_progress, NULL };
#endif

#if MUI_USE_SEPARATOR
static mui_obj_t *create_separator(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    (void)a;
    return mui_separator_create(parent);
}
const mui_rt_tag_t mui_rt_tag_separator = { "separator", create_separator, NULL, NULL, NULL };
#endif

#if MUI_USE_TEXTFIELD
static mui_obj_t *create_textfield(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    int cap = (int)mui_rt_attr_range(a, "capacity", 64, 1, 4095);
    mui_obj_t *o = mui_textfield_create(parent, (uint16_t)cap);
    if (o && mui_rt_attr(a, "text")) mui_textfield_set(o, mui_rt_attr(a, "text"));
    static mui_rt_text_t text = { mui_is_textfield, mui_textfield_text, mui_textfield_set, NULL };
    if (o) mui_rt_use_text(&text);
    return o;
}
const mui_rt_tag_t mui_rt_tag_textfield = { "textfield", create_textfield, NULL, NULL, NULL };
#endif

#if MUI_USE_IMAGE
static mui_obj_t *create_image(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    const mui_image_t *img = (const mui_image_t *)mui_rt_resolve('i', mui_rt_attr(a, "src"));
    return img ? mui_image_create(parent, img) : NULL;
}
const mui_rt_tag_t mui_rt_tag_image = { "image", create_image, NULL, NULL, NULL };
#endif

/* -------------------------------------------------------------------- layout */

#if MUI_USE_FLEX
static mui_obj_t *create_flex(mui_obj_t *parent, const mui_rt_attrs_t *a, mui_flex_dir_t dir)
{
    static const char *const justify[] = { "start", "center", "end", "between", "around" };
    static const char *const align[] = { "start", "center", "end", "stretch" };
    mui_obj_t *o = mui_flex_create(parent, dir);
    const char *s;
    if (!o) return NULL;
    mui_flex_set_gap(o, mui_rt_attr_u8(a, "gap", 0));
    mui_flex_set_padding(o, mui_rt_attr_u8(a, "padding", 0));
    s = mui_rt_attr(a, "justify");
    for (uint8_t i = 0; s && i < 5; i++)
        if (!strcmp(s, justify[i])) mui_flex_set_justify(o, (mui_flex_justify_t)i);
    s = mui_rt_attr(a, "align");
    for (uint8_t i = 0; s && i < 4; i++)
        if (!strcmp(s, align[i])) mui_flex_set_align(o, (mui_flex_align_t)i);
#if MUI_CFG_FLEX_WRAP
    mui_flex_set_wrap(o, mui_rt_attr_bool(a, "wrap", false));
#endif
#if MUI_CFG_FLEX_AUTOSIZE
    /* A container in a flex container fits its content, unless the document gives it a size */
    bool fit = mui_is_flex(parent) && !mui_rt_attr(a, "w") && !mui_rt_attr(a, "h");
    mui_flex_set_autosize(o, mui_rt_attr_bool(a, "autosize", fit));
#endif
    return o;
}
static mui_obj_t *create_row(mui_obj_t *parent, const mui_rt_attrs_t *a) { return create_flex(parent, a, MUI_FLEX_ROW); }
static mui_obj_t *create_column(mui_obj_t *parent, const mui_rt_attrs_t *a) { return create_flex(parent, a, MUI_FLEX_COLUMN); }
/* a child of a flex container: grow, margin, and its own alignment */
static void place_flex(mui_obj_t *child, const mui_rt_attrs_t *a)
{
    static const char *const names[] = { "start", "center", "end", "stretch" };
    const char *s = mui_rt_attr(a, "self");
    uint8_t self = MUI_FLEX_SELF_AUTO;
    if (!mui_is_flex(child->parent) || (!s && !mui_rt_attr(a, "grow") && !mui_rt_attr(a, "margin"))) return;
    for (uint8_t i = 0; s && i < 4; i++)
        if (!strcmp(s, names[i])) self = i;
    mui_flex_item(child, mui_rt_attr_u8(a, "grow", 0), mui_rt_attr_u8(a, "margin", 0), self);
}
const mui_rt_tag_t mui_rt_tag_row = { "row", create_row, NULL, NULL, place_flex };
/* with both registered, a child is placed twice, with the same result */
const mui_rt_tag_t mui_rt_tag_column = { "column", create_column, NULL, NULL, place_flex };
#endif

#if MUI_USE_GRID
/* Reads track sizes such as "40, 1fr, 2fr": pixels, or shares of what is left */
static uint8_t parse_tracks(const char *s, int16_t *out, uint8_t max)
{
    uint8_t n = 0;
    while (s && *s && n < max) {
        while (*s == ' ' || *s == ',') s++;
        if (!*s) break;
        int32_t v = 0;
        bool any = false;
        while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); any = true; s++; if (v > 30000) v = 30000; }
        if (!any) break;
        if (s[0] == 'f' && s[1] == 'r') { out[n++] = MUI_FR(v ? v : 1); s += 2; }
        else out[n++] = (int16_t)v;
    }
    return n;
}

static mui_obj_t *create_grid(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    int16_t rows[MUI_RT_GRID_TRACKS], cols[MUI_RT_GRID_TRACKS];
    uint8_t nr = parse_tracks(mui_rt_attr(a, "rows"), rows, MUI_RT_GRID_TRACKS);
    uint8_t nc = parse_tracks(mui_rt_attr(a, "cols"), cols, MUI_RT_GRID_TRACKS);
    if (!nr) { rows[0] = MUI_FR(1); nr = 1; }                   /* one track that fills the space */
    if (!nc) { cols[0] = MUI_FR(1); nc = 1; }
    /* The grid keeps these arrays, so the document owns copies */
    const int16_t *kr = (const int16_t *)mui_rt_keep_data(rows, nr * sizeof rows[0]);
    const int16_t *kc = (const int16_t *)mui_rt_keep_data(cols, nc * sizeof cols[0]);
    if (!kr || !kc) return NULL;
    mui_obj_t *o = mui_grid_create(parent, kr, nr, kc, nc);
    if (o) mui_grid_set_gap(o, mui_rt_attr_u8(a, "gap", 0));
    return o;
}
/* a child of a grid: its cell, its span, and how it sits in them */
static void place_grid(mui_obj_t *child, const mui_rt_attrs_t *a)
{
    static const char *const names[] = { "fill", "center", "left", "right", "top", "bottom",
                                         "top-left", "top-right", "bottom-left", "bottom-right" };
    const char *s = mui_rt_attr(a, "cell");
    mui_align_t align = MUI_ALIGN_FILL;
    if (!mui_is_grid(child->parent) || (!mui_rt_attr(a, "row") && !mui_rt_attr(a, "col"))) return;
    for (uint8_t i = 0; s && i < 10; i++)
        if (!strcmp(s, names[i])) align = (mui_align_t)i;
    mui_grid_place_span(child, mui_rt_attr_u8(a, "row", 0), mui_rt_attr_u8(a, "col", 0),
                        (uint8_t)mui_rt_attr_range(a, "row-span", 1, 1, 255), (uint8_t)mui_rt_attr_range(a, "col-span", 1, 1, 255), align);
}
const mui_rt_tag_t mui_rt_tag_grid = { "grid", create_grid, NULL, NULL, place_grid };
#endif

/* ------------------------------------------------------------------ widgets */

#if MUI_USE_TABVIEW
/* `selected` on a `tabview` picks the tab that shows first. The tabs come after
 * the tabview, so the tabview leaves its choice here for its `tab` elements. */
static const mui_obj_t *g_tabs_obj;
static uint8_t g_tabs_added, g_tabs_want;

static mui_obj_t *create_tabview(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_tabview_create(parent);
    if (o) {
        g_tabs_obj = o;
        g_tabs_added = 0;
        g_tabs_want = mui_rt_attr_u8(a, "selected", 0);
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
const mui_rt_tag_t mui_rt_tag_tabview = { "tabview", create_tabview, NULL, member_tabview, NULL };

/* A `tab` is the page, so the elements inside it are the page's content */
static mui_obj_t *create_tab(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *page = mui_is_tabview(parent) ? mui_tabview_add(parent, mui_rt_attr(a, "title")) : NULL;
    if (page && parent == g_tabs_obj && g_tabs_added++ == g_tabs_want) mui_tabview_select(parent, g_tabs_want);
    return page;
}
const mui_rt_tag_t mui_rt_tag_tab = { "tab", create_tab, NULL, NULL, NULL };
#endif

#if MUI_USE_KEYBOARD
static mui_obj_t *create_keyboard(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    (void)a;
    return mui_keyboard_create(parent);
}
const mui_rt_tag_t mui_rt_tag_keyboard = { "keyboard", create_keyboard, NULL, NULL, NULL };
#endif

#if MUI_USE_DIALOG
static bool g_preview;
void mui_rt_set_preview(bool on) { g_preview = on; }

/* A dialog is a popup on the screen that deletes itself when the user answers,
 * so a closed dialog is a hidden, empty label that keeps the id. A script opens
 * a dialog by adding a template that holds a `<dialog open="true">`. */
static mui_obj_t *create_dialog(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    const char *list = mui_rt_attr(a, "buttons");
    char text[96];
    const char *names[6];
    uint8_t n = 0;
    if (!mui_rt_attr_bool(a, "open", false) && !g_preview) {
        mui_obj_t *closed = mui_label_create(parent, "");
        if (closed) mui_obj_set_hidden(closed, true);
        return closed;
    }
    if (!list || !*list) list = "OK";
    size_t len = strlen(list);
    if (len > sizeof text - 1) len = sizeof text - 1;
    memcpy(text, list, len);
    text[len] = 0;
    for (char *p = text; n < 6; ) {
        names[n++] = p;
        p = strchr(p, ',');
        if (!p) break;
        *p++ = 0;
    }
    mui_obj_t *d = mui_dialog_create(mui_rt_attr(a, "title"), mui_rt_attr(a, "message"), names, n);
    if (d && !mui_rt_own(d)) { mui_obj_delete(d); return NULL; }
    return d;
}
static bool member_dialog(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (write || !mui_is_dialog(o) || strcmp(name, "choice")) return false;
    *v = mui_dialog_choice(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_dialog = { "dialog", create_dialog, NULL, member_dialog, NULL };
#endif
