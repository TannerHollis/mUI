/* The tags for more widgets. They have a file of their own because a compiler may
 * keep all the string literals of a file together: the member names of a tag that
 * you don't register would then stay in your firmware. Each `create` reads the
 * arguments that `rt/tools/mui_screen_write.c` writes for its tag, in order. */
#include <string.h>

#include "mui/mui_rt.h"

#if MUI_USE_SCROLLVIEW
/* The elements inside it are its content, which the user drags */
static mui_obj_t *create_scrollview(mui_obj_t *parent, mui_rt_args_t *a)
{
    (void)a;
    return mui_scrollview_create(parent);
}
const mui_rt_tag_t mui_rt_tag_scrollview = { MUI_RT_TAG_SCROLLVIEW, create_scrollview, NULL, NULL, NULL };
#endif

#if MUI_USE_LISTBOX || MUI_USE_ROLLER
/* Reads the rows, a count and then the strings, into copies that the document
 * owns, because the widget keeps them. Returns NULL if there are no rows, or no
 * memory for them. */
static const char *const *keep_items(mui_rt_args_t *a, uint16_t *count)
{
    const uint16_t n = (uint16_t)mui_rt_i16(a);
    const uint8_t *text = a->at;
    while (a->at < a->end) a->at++;     /* the rows are the last argument */
    const size_t len = (size_t)(a->at - text);
    const char **rows = n ? (const char **)mui_rt_keep_data(NULL, n * sizeof *rows + len + 1) : NULL;
    char *p = rows ? (char *)(rows + n) : NULL;
    if (!p) return NULL;
    memcpy(p, text, len);
    p[len] = 0;
    for (uint16_t i = 0; i < n; i++) {
        rows[i] = p;
        if (p < (char *)(rows + n) + len) p += strlen(p) + 1;
    }
    *count = n;
    return rows;
}

#endif

#if MUI_USE_LISTBOX || MUI_USE_ROLLER
/* -1 and up, so that a script's large number doesn't wrap around to a row */
static int16_t row_index(int32_t v) { return (int16_t)(v < -1 ? -1 : v > 32767 ? 32767 : v); }
#endif

#if MUI_USE_LISTBOX
/* `selected`, then the rows */
static mui_obj_t *create_listbox(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_listbox_create(parent);
    uint16_t n = 0;
    const int16_t selected = mui_rt_i16(a);
    const char *const *items = o ? keep_items(a, &n) : NULL;
    if (items) {
        mui_listbox_set_items(o, items, n);
        mui_listbox_select(o, selected);
    }
    return o;
}
static bool member_listbox(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (mui_is_listbox(o) && write && !strcmp(name, "items")) { *v = mui_rt_take_items(o, mui_listbox_set_items); return true; }
    if (!mui_is_listbox(o) || strcmp(name, "selected")) return false;
    if (write) mui_listbox_select(o, row_index(*v));
    else *v = mui_listbox_selected(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_listbox = { MUI_RT_TAG_LISTBOX, create_listbox, NULL, member_listbox, NULL };
#endif

#if MUI_USE_COMBOBOX && MUI_USE_LISTBOX
/* `selected`, then the rows */
static mui_obj_t *create_combobox(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_combobox_create(parent);
    uint16_t n = 0;
    const int16_t selected = mui_rt_i16(a);
    const char *const *items = o ? keep_items(a, &n) : NULL;
    if (items) {
        mui_combobox_set_items(o, items, n);
        mui_combobox_select(o, selected);
    }
    return o;
}
static bool member_combobox(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (mui_is_combobox(o) && write && !strcmp(name, "items")) { *v = mui_rt_take_items(o, mui_combobox_set_items); return true; }
    if (!mui_is_combobox(o) || strcmp(name, "selected")) return false;
    if (write) mui_combobox_select(o, row_index(*v));
    else *v = mui_combobox_selected(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_combobox = { MUI_RT_TAG_COMBOBOX, create_combobox, NULL, member_combobox, NULL };
#endif

#if MUI_USE_ROLLER
/* `selected`, then the rows */
static mui_obj_t *create_roller(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_roller_create(parent);
    uint16_t n = 0;
    const int16_t selected = mui_rt_i16(a);
    const char *const *items = o ? keep_items(a, &n) : NULL;
    if (items) {
        mui_roller_set_items(o, items, n);
        mui_roller_select(o, selected);
    }
    return o;
}
static bool member_roller(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (mui_is_roller(o) && write && !strcmp(name, "items")) { *v = mui_rt_take_items(o, mui_roller_set_items); return true; }
    if (!mui_is_roller(o) || strcmp(name, "selected")) return false;
    if (write) mui_roller_select(o, row_index(*v));
    else *v = mui_roller_selected(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_roller = { MUI_RT_TAG_ROLLER, create_roller, NULL, member_roller, NULL };
#endif

#if MUI_USE_RADIO
/* Radio buttons with one parent and one `group` number exclude each other. The
 * arguments are the text, `group`, and `checked`. */
static mui_obj_t *create_radio(mui_obj_t *parent, mui_rt_args_t *a)
{
    const char *kept = mui_rt_keep(mui_rt_str(a));
    const uint8_t group = mui_rt_u8(a);
    mui_obj_t *o = kept ? mui_radio_create(parent, kept, group) : NULL;
    if (o && mui_rt_u8(a)) mui_radio_select(o);
    return o;
}
/* A radio is cleared by choosing another one, so writing 0 does nothing */
static bool member_radio(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_radio(o) || strcmp(name, "checked")) return false;
    if (!write) *v = mui_radio_selected(o);
    else if (*v) mui_radio_select(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_radio = { MUI_RT_TAG_RADIO, create_radio, NULL, member_radio, NULL };
#endif

#if MUI_USE_TEXTAREA
/* `capacity`, and `text` */
static mui_obj_t *create_textarea(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_textarea_create(parent, (uint16_t)mui_rt_i16(a));
    const char *t = mui_rt_str(a);
    if (o && *t) mui_textarea_set(o, t);
#if MUI_RT_PROPS_EXTRA
    static mui_rt_text_t text = { mui_is_textarea, mui_textarea_text, mui_textarea_set, NULL };
    if (o) mui_rt_use_text(&text);
#endif
    return o;
}
const mui_rt_tag_t mui_rt_tag_textarea = { MUI_RT_TAG_TEXTAREA, create_textarea, NULL, NULL, NULL };
#endif

#if MUI_USE_ARC
/* `min`, `max`, `value`, `width` or -1 for the widget's own, and `readonly`. The
 * compiler checks that `max` is above `min`. */
static mui_obj_t *create_arc(mui_obj_t *parent, mui_rt_args_t *a)
{
    const int16_t min = mui_rt_i16(a), max = mui_rt_i16(a);
    mui_obj_t *o = mui_arc_create(parent, min, max);
    if (!o) return NULL;
    mui_arc_set(o, mui_rt_i16(a));
    const int16_t width = mui_rt_i16(a);
    if (width >= 0) mui_arc_set_width(o, (uint8_t)width);
    mui_arc_set_readonly(o, mui_rt_u8(a) != 0);
    return o;
}
static bool member_arc(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_arc(o) || strcmp(name, "value")) return false;
    if (write) mui_arc_set(o, (int16_t)(*v < -32768 ? -32768 : *v > 32767 ? 32767 : *v));
    else *v = mui_arc_value(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_arc = { MUI_RT_TAG_ARC, create_arc, NULL, member_arc, NULL };
#endif

#if MUI_USE_SPINNER
/* `period`, or 0 for the widget's own */
static mui_obj_t *create_spinner(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *o = mui_spinner_create(parent);
    const uint16_t period = (uint16_t)mui_rt_i16(a);
    if (o && period) mui_spinner_set_period(o, period);
    return o;
}
const mui_rt_tag_t mui_rt_tag_spinner = { MUI_RT_TAG_SPINNER, create_spinner, NULL, NULL, NULL };
#endif

#if (MUI_USE_SCROLLBAR && MUI_USE_SCROLLVIEW) || MUI_USE_TOOLTIP
/* The element that `for` names. It must have the same parent and come first. */
static mui_obj_t *named(const mui_obj_t *parent, const char *id)
{
    for (mui_obj_t *o = parent->child; *id && o; o = o->next) {
        const char *own = mui_rt_id(o);
        if (own && !strcmp(own, id)) return o;
    }
    return NULL;
}
#endif

#if MUI_USE_SCROLLBAR
static int16_t to_i16(int32_t v) { return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v); }

/* `for` or "", `total`, `page`, and `value` */
static mui_obj_t *create_scrollbar(mui_obj_t *parent, mui_rt_args_t *a)
{
    const char *view_id = mui_rt_str(a);
#if MUI_USE_SCROLLVIEW
    mui_obj_t *view = NULL;
    if (*view_id) {
        view = named(parent, view_id);
        if (!view || !mui_is_scrollview(view)) return NULL;
    }
#else
    (void)view_id;
#endif
    mui_obj_t *o = mui_scrollbar_create(parent);
    if (!o) return NULL;
    const int16_t total = mui_rt_i16(a);
    mui_scrollbar_set_range(o, total, mui_rt_i16(a));
    mui_scrollbar_set(o, mui_rt_i16(a));
#if MUI_USE_SCROLLVIEW
    if (view) mui_scrollview_set_bar(view, o);      /* the view sets the range from now on */
#endif
    return o;
}
static bool member_scrollbar(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_scrollbar(o) || strcmp(name, "value")) return false;
    if (write) mui_scrollbar_set(o, to_i16(*v));
    else *v = mui_scrollbar_value(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_scrollbar = { MUI_RT_TAG_SCROLLBAR, create_scrollbar, NULL, member_scrollbar, NULL };
#endif

#if MUI_USE_TOOLTIP
/* A tooltip lives on the screen, so the document owns it, as it does a dialog.
 * The arguments are `for`, the text, and `delay`. */
static mui_obj_t *create_tooltip(mui_obj_t *parent, mui_rt_args_t *a)
{
    mui_obj_t *target = named(parent, mui_rt_str(a));
    const char *kept = target ? mui_rt_keep(mui_rt_str(a)) : NULL;
    mui_obj_t *o = kept ? mui_tooltip_create(target, kept, (uint16_t)mui_rt_i16(a)) : NULL;
    if (o && !mui_rt_own(o)) { mui_obj_delete(o); return NULL; }
    return o;
}
const mui_rt_tag_t mui_rt_tag_tooltip = { MUI_RT_TAG_TOOLTIP, create_tooltip, NULL, NULL, NULL };
#endif

#if MUI_USE_CHART
/* `points`, the number of series, `type`, `min`, `max`, `grid`, the number of
 * colors and the colors (0xFFFFFFFF keeps the series' own), and then each series:
 * a count and its values */
static mui_obj_t *create_chart(mui_obj_t *parent, mui_rt_args_t *a)
{
    const uint16_t points = (uint16_t)mui_rt_i16(a);
    const uint8_t series = mui_rt_u8(a), type = mui_rt_u8(a);
    mui_obj_t *o = mui_chart_create(parent, points, series < MUI_CFG_CHART_SERIES_MAX ? series : MUI_CFG_CHART_SERIES_MAX);
    if (!o) return NULL;
    if (type) mui_chart_set_type(o, MUI_CHART_BAR);
    const int16_t min = mui_rt_i16(a);
    mui_chart_set_range(o, min, mui_rt_i16(a));
    mui_chart_set_grid(o, mui_rt_u8(a));
    const uint8_t colors = mui_rt_u8(a);
    for (uint8_t i = 0; i < colors; i++) {
        const uint32_t c = mui_rt_u32(a);
        if (c != 0xFFFFFFFFu && i < MUI_CFG_CHART_SERIES_MAX) mui_chart_set_color(o, i, c);
    }
    for (uint8_t i = 0; i < series && i < MUI_CFG_CHART_SERIES_MAX; i++) {
        const uint16_t count = (uint16_t)mui_rt_i16(a);
        for (uint16_t k = 0; k < count; k++) mui_chart_set(o, i, k, mui_rt_i16(a));
    }
    return o;
}
static int16_t sample(int32_t v) { return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v); }

/* A script reaches the values by name: "+S" adds one to series S, and "#S.I" is
 * point I of series S */
static bool member_chart(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_chart(o) || (name[0] != '+' && name[0] != '#')) return false;
    uint32_t series = 0, index = 0;
    const char *p = name + 1;
    for (; *p >= '0' && *p <= '9'; p++) series = series * 10u + (uint32_t)(*p - '0');
    if (*p == '.')
        for (p++; *p >= '0' && *p <= '9'; p++) index = index * 10u + (uint32_t)(*p - '0');
    if (series > 255u || index > 0xFFFFu) return false;
    if (name[0] == '+') {
        if (write) mui_chart_push(o, (uint8_t)series, sample(*v));
    } else if (write) {
        mui_chart_set(o, (uint8_t)series, (uint16_t)index, sample(*v));
    } else {
        *v = mui_chart_value(o, (uint8_t)series, (uint16_t)index);
    }
    return true;
}
const mui_rt_tag_t mui_rt_tag_chart = { MUI_RT_TAG_CHART, create_chart, NULL, member_chart, NULL };
#endif
