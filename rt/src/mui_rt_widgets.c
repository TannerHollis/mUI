/* The tags for more widgets. They have a file of their own because a compiler may
 * keep all the string literals of a file together: the names of a tag that you
 * don't register would then stay in your firmware. */
#include <string.h>

#include "mui/mui_rt.h"

#if MUI_USE_SCROLLVIEW
/* The elements inside it are its content, which the user drags */
static mui_obj_t *create_scrollview(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    (void)a;
    return mui_scrollview_create(parent);
}
const mui_rt_tag_t mui_rt_tag_scrollview = { "scrollview", create_scrollview, NULL, NULL, NULL };
#endif

#if MUI_USE_LISTBOX || MUI_USE_ROLLER
/* Splits `"A|B|C"` into copies that the document owns, because the widget keeps
 * them. Returns NULL if there are no items, or no memory for them. */
static const char *const *keep_items(const char *s, uint16_t *count)
{
    const char *items[MUI_RT_ITEMS_MAX];
    char *text = s && *s ? (char *)mui_rt_keep_data(s, strlen(s) + 1) : NULL;
    uint16_t n = 0;
    while (text && n < MUI_RT_ITEMS_MAX) {
        items[n++] = text;
        text = strchr(text, '|');
        if (text) *text++ = 0;
    }
    *count = n;
    return n ? (const char *const *)mui_rt_keep_data(items, n * sizeof items[0]) : NULL;
}

#endif

#if MUI_USE_LISTBOX || MUI_USE_ROLLER
/* -1 and up, so that a script's large number doesn't wrap around to a row */
static int16_t row_index(int32_t v) { return (int16_t)(v < -1 ? -1 : v > 32767 ? 32767 : v); }
#endif

#if MUI_USE_LISTBOX
static mui_obj_t *create_listbox(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_listbox_create(parent);
    uint16_t n;
    if (!o) return NULL;
    const char *const *items = keep_items(mui_rt_attr(a, "items"), &n);
    if (items) {
        mui_listbox_set_items(o, items, n);
        mui_listbox_select(o, (int16_t)mui_rt_attr_int(a, "selected", -1));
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
const mui_rt_tag_t mui_rt_tag_listbox = { "listbox", create_listbox, NULL, member_listbox, NULL };
#endif

#if MUI_USE_COMBOBOX && MUI_USE_LISTBOX
static mui_obj_t *create_combobox(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_combobox_create(parent);
    uint16_t n;
    if (!o) return NULL;
    const char *const *items = keep_items(mui_rt_attr(a, "items"), &n);
    if (items) {
        mui_combobox_set_items(o, items, n);
        mui_combobox_select(o, (int16_t)mui_rt_attr_int(a, "selected", -1));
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
const mui_rt_tag_t mui_rt_tag_combobox = { "combobox", create_combobox, NULL, member_combobox, NULL };
#endif

#if MUI_USE_ROLLER
static mui_obj_t *create_roller(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_roller_create(parent);
    uint16_t n;
    if (!o) return NULL;
    const char *const *items = keep_items(mui_rt_attr(a, "items"), &n);
    if (items) {
        mui_roller_set_items(o, items, n);
        mui_roller_select(o, (int16_t)mui_rt_attr_int(a, "selected", 0));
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
const mui_rt_tag_t mui_rt_tag_roller = { "roller", create_roller, NULL, member_roller, NULL };
#endif

#if MUI_USE_RADIO
/* Radio buttons with one parent and one `group` number exclude each other */
static mui_obj_t *create_radio(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    const char *t = mui_rt_attr(a, "text");
    const char *kept = mui_rt_keep(t ? t : "");
    mui_obj_t *o = kept ? mui_radio_create(parent, kept, mui_rt_attr_u8(a, "group", 0)) : NULL;
    if (o && mui_rt_attr_bool(a, "checked", false)) mui_radio_select(o);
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
const mui_rt_tag_t mui_rt_tag_radio = { "radio", create_radio, NULL, member_radio, NULL };
#endif

#if MUI_USE_TEXTAREA
static mui_obj_t *create_textarea(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    int cap = (int)mui_rt_attr_range(a, "capacity", 128, 1, 4095);
    mui_obj_t *o = mui_textarea_create(parent, (uint16_t)cap);
    if (o && mui_rt_attr(a, "text")) mui_textarea_set(o, mui_rt_attr(a, "text"));
#if MUI_RT_PROPS_EXTRA
    static mui_rt_text_t text = { mui_is_textarea, mui_textarea_text, mui_textarea_set, NULL };
    if (o) mui_rt_use_text(&text);
#endif
    return o;
}
const mui_rt_tag_t mui_rt_tag_textarea = { "textarea", create_textarea, NULL, NULL, NULL };
#endif

#if MUI_USE_ARC
static mui_obj_t *create_arc(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    int min = (int)mui_rt_attr_int(a, "min", 0), max = (int)mui_rt_attr_int(a, "max", 100);
    if (max <= min) return NULL;
    mui_obj_t *o = mui_arc_create(parent, (int16_t)min, (int16_t)max);
    if (!o) return NULL;
    mui_arc_set(o, (int16_t)mui_rt_attr_int(a, "value", min));
    if (mui_rt_attr(a, "width")) mui_arc_set_width(o, mui_rt_attr_u8(a, "width", 0));
    mui_arc_set_readonly(o, mui_rt_attr_bool(a, "readonly", false));
    return o;
}
static bool member_arc(mui_obj_t *o, const char *name, bool write, int32_t *v)
{
    if (!mui_is_arc(o) || strcmp(name, "value")) return false;
    if (write) mui_arc_set(o, (int16_t)(*v < -32768 ? -32768 : *v > 32767 ? 32767 : *v));
    else *v = mui_arc_value(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_arc = { "arc", create_arc, NULL, member_arc, NULL };
#endif

#if MUI_USE_SPINNER
static mui_obj_t *create_spinner(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_spinner_create(parent);
    if (o && mui_rt_attr(a, "period")) mui_spinner_set_period(o, (uint16_t)mui_rt_attr_range(a, "period", 1000, 1, 65535));
    return o;
}
const mui_rt_tag_t mui_rt_tag_spinner = { "spinner", create_spinner, NULL, NULL, NULL };
#endif

#if (MUI_USE_SCROLLBAR && MUI_USE_SCROLLVIEW) || MUI_USE_TOOLTIP
/* The element that `for` names. It must have the same parent and come first. */
static mui_obj_t *named(const mui_obj_t *parent, const char *id)
{
    for (mui_obj_t *o = parent->child; id && o; o = o->next) {
        const char *own = mui_rt_id(o);
        if (own && !strcmp(own, id)) return o;
    }
    return NULL;
}
#endif

#if MUI_USE_SCROLLBAR
static int16_t to_i16(int32_t v) { return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v); }

static mui_obj_t *create_scrollbar(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
#if MUI_USE_SCROLLVIEW
    mui_obj_t *view = NULL;
    if (mui_rt_attr(a, "for")) {
        view = named(parent, mui_rt_attr(a, "for"));
        if (!view || !mui_is_scrollview(view)) return NULL;
    }
#endif
    mui_obj_t *o = mui_scrollbar_create(parent);
    if (!o) return NULL;
    mui_scrollbar_set_range(o, to_i16(mui_rt_attr_int(a, "total", 100)), to_i16(mui_rt_attr_int(a, "page", 10)));
    mui_scrollbar_set(o, to_i16(mui_rt_attr_int(a, "value", 0)));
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
const mui_rt_tag_t mui_rt_tag_scrollbar = { "scrollbar", create_scrollbar, NULL, member_scrollbar, NULL };
#endif

#if MUI_USE_TOOLTIP
/* A tooltip lives on the screen, so the document owns it, as it does a dialog */
static mui_obj_t *create_tooltip(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *target = named(parent, mui_rt_attr(a, "for"));
    const char *t = mui_rt_attr(a, "text");
    const char *kept = target ? mui_rt_keep(t ? t : "") : NULL;
    mui_obj_t *o = kept ? mui_tooltip_create(target, kept, (uint16_t)mui_rt_attr_range(a, "delay", 500, 0, 65535)) : NULL;
    if (o && !mui_rt_own(o)) { mui_obj_delete(o); return NULL; }
    return o;
}
const mui_rt_tag_t mui_rt_tag_tooltip = { "tooltip", create_tooltip, NULL, NULL, NULL };
#endif

#if MUI_USE_CHART
/* The number at `*p`, and moves `*p` past it. Returns false at the end of a series. */
static bool next_value(const char **p, int16_t *out)
{
    const char *s = *p;
    while (*s == ' ' || *s == ',') s++;
    bool minus = *s == '-';
    if (minus) s++;
    int32_t v = 0;
    bool any = false;
    for (; *s >= '0' && *s <= '9'; s++, any = true)
        if (v <= 32767) v = v * 10 + (*s - '0');
    *p = s;
    if (v > 32767) v = 32767;
    *out = (int16_t)(minus ? -v : v);
    return any;
}

/* `values="1,2,3|4,5"` is two series. `colors="red|#00f"` colors them in turn. */
static mui_obj_t *create_chart(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    const char *values = mui_rt_attr(a, "values"), *p = values ? values : "";
    int series = 1, count = 0, longest = 0;
    int16_t v;
    for (;;) {
        if (next_value(&p, &v)) { if (++count > longest) longest = count; continue; }
        if (*p != '|') break;
        p++;
        series++;
        count = 0;
    }
    int points = (int)mui_rt_attr_range(a, "points", longest > 1 ? longest : 20, 2, 1024);
    mui_obj_t *o = mui_chart_create(parent, (uint16_t)points,
                                    (uint8_t)(series < MUI_CFG_CHART_SERIES_MAX ? series : MUI_CFG_CHART_SERIES_MAX));
    if (!o) return NULL;
    const char *type = mui_rt_attr(a, "type");
    if (type && !strcmp(type, "bar")) mui_chart_set_type(o, MUI_CHART_BAR);
    mui_chart_set_range(o, (int16_t)mui_rt_attr_range(a, "min", 0, -32768, 32767),
                        (int16_t)mui_rt_attr_range(a, "max", 100, -32768, 32767));
    mui_chart_set_grid(o, mui_rt_attr_u8(a, "grid", 0));
    p = values ? values : "";
    for (uint8_t i = 0; i < series && i < MUI_CFG_CHART_SERIES_MAX; i++) {
        for (uint16_t k = 0; next_value(&p, &v); k++) mui_chart_set(o, i, k, v);
        if (*p != '|') break;
        p++;
    }
    const char *c = mui_rt_attr(a, "colors");
    for (uint8_t i = 0; c && i < MUI_CFG_CHART_SERIES_MAX; i++) {
        char name[12];
        const char *end = strchr(c, '|');
        size_t n = end ? (size_t)(end - c) : strlen(c);
        mui_color_t color;
        if (n < sizeof name) {
            memcpy(name, c, n);
            name[n] = 0;
            if (mui_rt_parse_color(name, &color)) mui_chart_set_color(o, i, color);
        }
        c = end ? end + 1 : NULL;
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
const mui_rt_tag_t mui_rt_tag_chart = { "chart", create_chart, NULL, member_chart, NULL };
#endif
