/* The tags that the runtime provides. Each is a separate object, so the linker
 * keeps only the ones that your firmware registers. */
#include <string.h>

#include "mui/mg_rt.h"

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

#if MG_RT_THEME
/* An unknown name keeps the style: a document from a newer tool still loads */
static void set_theme(const char *name)
{
    static const struct { char name[10]; void (*apply)(void); } themes[] = {
        { "light", mg_style_light }, { "dark", mg_style_dark }, { "mono", mg_style_mono },
        { "mui-light", mg_style_mui_light }, { "mui-dark", mg_style_mui_dark },
    };
    for (size_t i = 0; name && i < sizeof themes / sizeof themes[0]; i++)
        if (!strcmp(themes[i].name, name)) themes[i].apply();
}
#endif

/* the root: an invisible container the size of its parent */
static mg_obj_t *create_mui(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
#if MG_RT_THEME
    set_theme(mg_rt_attr(a, "theme"));
#else
    (void)a;
#endif
    mg_obj_t *o = mg_obj_new(parent, &mg_plain_class, sizeof(mg_obj_t));
    if (o) {
        mg_rect_t pr = mg_obj_screen_rect(parent);
        mg_obj_set_size(o, pr.w, pr.h);
    }
    return o;
}
const mg_rt_tag_t mg_rt_tag_mui = { "mui", create_mui, NULL, NULL };
/* The name of the root tag before the library was renamed to mUI */
const mg_rt_tag_t mg_rt_tag_mgui = { "mgui", create_mui, NULL, NULL };

#if MG_USE_PANEL
static mg_obj_t *create_panel(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    (void)a;
    return mg_panel_create(parent);
}
const mg_rt_tag_t mg_rt_tag_panel = { "panel", create_panel, NULL, NULL };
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
const mg_rt_tag_t mg_rt_tag_label = { "label", create_label, text_label, NULL };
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
const mg_rt_tag_t mg_rt_tag_button = { "button", create_button, text_button, NULL };
#endif

#if MG_USE_CHECKBOX
static mg_obj_t *create_checkbox(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    const char *kept = mg_rt_keep(text_attr(a));
    mg_obj_t *o = kept ? mg_checkbox_create(parent, kept) : NULL;
    if (o) mg_checkbox_set(o, mg_rt_attr_bool(a, "checked", false));
    return o;
}
const mg_rt_tag_t mg_rt_tag_checkbox = { "checkbox", create_checkbox, NULL, NULL };
#endif

#if MG_USE_TOGGLE
static mg_obj_t *create_toggle(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    mg_obj_t *o = mg_toggle_create(parent);
    if (o) mg_toggle_set(o, mg_rt_attr_bool(a, "on", false));
    return o;
}
const mg_rt_tag_t mg_rt_tag_toggle = { "toggle", create_toggle, NULL, NULL };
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
const mg_rt_tag_t mg_rt_tag_slider = { "slider", create_slider, NULL, NULL };
#endif

#if MG_USE_PROGRESS
static mg_obj_t *create_progress(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    mg_obj_t *o = mg_progress_create(parent);
    if (o) mg_progress_set(o, (int16_t)mg_rt_attr_int(a, "value", 0));
    return o;
}
const mg_rt_tag_t mg_rt_tag_progress = { "progress", create_progress, NULL, NULL };
#endif

#if MG_USE_SEPARATOR
static mg_obj_t *create_separator(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    (void)a;
    return mg_separator_create(parent);
}
const mg_rt_tag_t mg_rt_tag_separator = { "separator", create_separator, NULL, NULL };
#endif

#if MG_USE_TEXTFIELD
static mg_obj_t *create_textfield(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    int cap = (int)mg_rt_attr_range(a, "capacity", 64, 1, 4095);
    mg_obj_t *o = mg_textfield_create(parent, (uint16_t)cap);
    if (o && mg_rt_attr(a, "text")) mg_textfield_set(o, mg_rt_attr(a, "text"));
    return o;
}
const mg_rt_tag_t mg_rt_tag_textfield = { "textfield", create_textfield, NULL, NULL };
#endif

#if MG_USE_IMAGE
static mg_obj_t *create_image(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    const mg_image_t *img = (const mg_image_t *)mg_rt_resolve('i', mg_rt_attr(a, "src"));
    return img ? mg_image_create(parent, img) : NULL;
}
const mg_rt_tag_t mg_rt_tag_image = { "image", create_image, NULL, NULL };
#endif

/* -------------------------------------------------------------------- layout */

#if MG_USE_FLEX
static mg_obj_t *create_flex(mg_obj_t *parent, const mg_rt_attrs_t *a, mg_flex_dir_t dir)
{
    static const char *const justify[] = { "start", "center", "end", "between", "around" };
    static const char *const align[] = { "start", "center", "end", "stretch" };
    mg_obj_t *o = mg_flex_create(parent, dir);
    const char *s;
    if (!o) return NULL;
    mg_flex_set_gap(o, mg_rt_attr_u8(a, "gap", 0));
    mg_flex_set_padding(o, mg_rt_attr_u8(a, "padding", 0));
    s = mg_rt_attr(a, "justify");
    for (uint8_t i = 0; s && i < 5; i++)
        if (!strcmp(s, justify[i])) mg_flex_set_justify(o, (mg_flex_justify_t)i);
    s = mg_rt_attr(a, "align");
    for (uint8_t i = 0; s && i < 4; i++)
        if (!strcmp(s, align[i])) mg_flex_set_align(o, (mg_flex_align_t)i);
#if MG_CFG_FLEX_WRAP
    mg_flex_set_wrap(o, mg_rt_attr_bool(a, "wrap", false));
#endif
#if MG_CFG_FLEX_AUTOSIZE
    /* A container in a flex container fits its content, unless the document gives it a size */
    bool fit = mg_is_flex(parent) && !mg_rt_attr(a, "w") && !mg_rt_attr(a, "h");
    mg_flex_set_autosize(o, mg_rt_attr_bool(a, "autosize", fit));
#endif
    return o;
}
static mg_obj_t *create_row(mg_obj_t *parent, const mg_rt_attrs_t *a) { return create_flex(parent, a, MG_FLEX_ROW); }
static mg_obj_t *create_column(mg_obj_t *parent, const mg_rt_attrs_t *a) { return create_flex(parent, a, MG_FLEX_COLUMN); }
const mg_rt_tag_t mg_rt_tag_row = { "row", create_row, NULL, NULL };
const mg_rt_tag_t mg_rt_tag_column = { "column", create_column, NULL, NULL };
#endif

#if MG_USE_GRID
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
        if (s[0] == 'f' && s[1] == 'r') { out[n++] = MG_FR(v ? v : 1); s += 2; }
        else out[n++] = (int16_t)v;
    }
    return n;
}

static mg_obj_t *create_grid(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    int16_t rows[MG_RT_GRID_TRACKS], cols[MG_RT_GRID_TRACKS];
    uint8_t nr = parse_tracks(mg_rt_attr(a, "rows"), rows, MG_RT_GRID_TRACKS);
    uint8_t nc = parse_tracks(mg_rt_attr(a, "cols"), cols, MG_RT_GRID_TRACKS);
    if (!nr) { rows[0] = MG_FR(1); nr = 1; }                    /* one track that fills the space */
    if (!nc) { cols[0] = MG_FR(1); nc = 1; }
    /* The grid keeps these arrays, so the document owns copies */
    const int16_t *kr = (const int16_t *)mg_rt_keep_data(rows, nr * sizeof rows[0]);
    const int16_t *kc = (const int16_t *)mg_rt_keep_data(cols, nc * sizeof cols[0]);
    if (!kr || !kc) return NULL;
    mg_obj_t *o = mg_grid_create(parent, kr, nr, kc, nc);
    if (o) mg_grid_set_gap(o, mg_rt_attr_u8(a, "gap", 0));
    return o;
}
const mg_rt_tag_t mg_rt_tag_grid = { "grid", create_grid, NULL, NULL };
#endif

/* ------------------------------------------------------------------ widgets */

#if MG_USE_TABVIEW
/* `selected` on a `tabview` picks the tab that shows first. The tabs come after
 * the tabview, so the tabview leaves its choice here for its `tab` elements. */
static const mg_obj_t *g_tabs_obj;
static uint8_t g_tabs_added, g_tabs_want;

static mg_obj_t *create_tabview(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    mg_obj_t *o = mg_tabview_create(parent);
    if (o) {
        g_tabs_obj = o;
        g_tabs_added = 0;
        g_tabs_want = mg_rt_attr_u8(a, "selected", 0);
    }
    return o;
}
static bool member_tabview(mg_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mg_is_tabview(o) || strcmp(name, "selected")) return false;
    if (write) mg_tabview_select(o, (uint8_t)(*v < 0 ? 0 : *v > 255 ? 255 : *v));
    else *v = mg_tabview_selected(o);
    return true;
}
const mg_rt_tag_t mg_rt_tag_tabview = { "tabview", create_tabview, NULL, member_tabview };

/* A `tab` is the page, so the elements inside it are the page's content */
static mg_obj_t *create_tab(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    mg_obj_t *page = mg_is_tabview(parent) ? mg_tabview_add(parent, mg_rt_attr(a, "title")) : NULL;
    if (page && parent == g_tabs_obj && g_tabs_added++ == g_tabs_want) mg_tabview_select(parent, g_tabs_want);
    return page;
}
const mg_rt_tag_t mg_rt_tag_tab = { "tab", create_tab, NULL, NULL };
#endif

#if MG_USE_KEYBOARD
static mg_obj_t *create_keyboard(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    (void)a;
    return mg_keyboard_create(parent);
}
const mg_rt_tag_t mg_rt_tag_keyboard = { "keyboard", create_keyboard, NULL, NULL };
#endif

#if MG_USE_DIALOG
static bool g_preview;
void mg_rt_set_preview(bool on) { g_preview = on; }

/* A dialog is a popup on the screen that deletes itself when the user answers,
 * so a closed dialog is a hidden, empty label that keeps the id. A script opens
 * a dialog by appending a `<dialog open="true">` element. */
static mg_obj_t *create_dialog(mg_obj_t *parent, const mg_rt_attrs_t *a)
{
    const char *list = mg_rt_attr(a, "buttons");
    char text[96];
    const char *names[6];
    uint8_t n = 0;
    if (!mg_rt_attr_bool(a, "open", false) && !g_preview) {
        mg_obj_t *closed = mg_label_create(parent, "");
        if (closed) mg_obj_set_hidden(closed, true);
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
    mg_obj_t *d = mg_dialog_create(mg_rt_attr(a, "title"), mg_rt_attr(a, "message"), names, n);
    if (d && !mg_rt_own(d)) { mg_obj_delete(d); return NULL; }
    return d;
}
static bool member_dialog(mg_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (write || !mg_is_dialog(o) || strcmp(name, "choice")) return false;
    *v = mg_dialog_choice(o);
    return true;
}
const mg_rt_tag_t mg_rt_tag_dialog = { "dialog", create_dialog, NULL, member_dialog };
#endif
