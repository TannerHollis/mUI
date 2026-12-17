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
const mui_rt_tag_t mui_rt_tag_scrollview = { "scrollview", create_scrollview, NULL, NULL };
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
    if (!mui_is_listbox(o) || strcmp(name, "selected")) return false;
    if (write) mui_listbox_select(o, row_index(*v));
    else *v = mui_listbox_selected(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_listbox = { "listbox", create_listbox, NULL, member_listbox };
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
    if (!mui_is_combobox(o) || strcmp(name, "selected")) return false;
    if (write) mui_combobox_select(o, row_index(*v));
    else *v = mui_combobox_selected(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_combobox = { "combobox", create_combobox, NULL, member_combobox };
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
    if (!mui_is_roller(o) || strcmp(name, "selected")) return false;
    if (write) mui_roller_select(o, row_index(*v));
    else *v = mui_roller_selected(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_roller = { "roller", create_roller, NULL, member_roller };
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
const mui_rt_tag_t mui_rt_tag_radio = { "radio", create_radio, NULL, member_radio };
#endif

#if MUI_USE_TEXTAREA
static mui_obj_t *create_textarea(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    int cap = (int)mui_rt_attr_range(a, "capacity", 128, 1, 4095);
    mui_obj_t *o = mui_textarea_create(parent, (uint16_t)cap);
    if (o && mui_rt_attr(a, "text")) mui_textarea_set(o, mui_rt_attr(a, "text"));
    return o;
}
const mui_rt_tag_t mui_rt_tag_textarea = { "textarea", create_textarea, NULL, NULL };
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
const mui_rt_tag_t mui_rt_tag_arc = { "arc", create_arc, NULL, member_arc };
#endif

#if MUI_USE_SPINNER
static mui_obj_t *create_spinner(mui_obj_t *parent, const mui_rt_attrs_t *a)
{
    mui_obj_t *o = mui_spinner_create(parent);
    if (o && mui_rt_attr(a, "period")) mui_spinner_set_period(o, (uint16_t)mui_rt_attr_range(a, "period", 1000, 1, 65535));
    return o;
}
const mui_rt_tag_t mui_rt_tag_spinner = { "spinner", create_spinner, NULL, NULL };
#endif
