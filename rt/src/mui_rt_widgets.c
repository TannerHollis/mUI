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

#if MUI_USE_LISTBOX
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
    if (write) mui_listbox_select(o, (int16_t)*v);
    else *v = mui_listbox_selected(o);
    return true;
}
const mui_rt_tag_t mui_rt_tag_listbox = { "listbox", create_listbox, NULL, member_listbox };
#endif
