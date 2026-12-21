/* SPDX-License-Identifier: Apache-2.0 */
/* Reads and writes widget properties by name, for script engines. Each engine
 * binds these two functions once, instead of knowing every widget. */
#include <string.h>

#include "mui/mui_rt.h"

static mui_rt_text_t *g_texts;      /* the widgets that registered tags have created */

void mui_rt_use_text(mui_rt_text_t *text)
{
    for (const mui_rt_text_t *t = g_texts; t; t = t->next)
        if (t == text) return;
    text->next = g_texts;
    g_texts = text;
}

static const mui_rt_text_t *text_of(const mui_obj_t *o)
{
    const mui_rt_text_t *t = g_texts;
    while (t && !t->is(o)) t = t->next;
    return t;
}

/* The number of `n` among `count` names, or `count` */
static unsigned index_of(const char *const *names, unsigned count, const char *n)
{
    unsigned i = 0;
    while (i < count && strcmp(names[i], n)) i++;
    return i;
}

/* The members that every element has. The first ones, which can be animated, are in the order of `mui_prop_t`. */
enum { P_X, P_Y, P_W, P_H, P_OPACITY, P_HIDDEN, P_ENABLED, P_COUNT };
static const char *const prop_names[P_COUNT] = {
    [P_X] = "x", [P_Y] = "y", [P_W] = "w", [P_H] = "h", [P_OPACITY] = "opacity",
    [P_HIDDEN] = "hidden", [P_ENABLED] = "enabled",
};

mui_rt_prop_t mui_rt_prop_get(mui_obj_t *o, const char *n, int32_t *num, const char **str)
{
    switch (index_of(prop_names, P_COUNT, n)) {
    case P_X: *num = o->rect.x; return MUI_RT_PROP_NUM;
    case P_Y: *num = o->rect.y; return MUI_RT_PROP_NUM;
    case P_W: *num = o->rect.w; return MUI_RT_PROP_NUM;
    case P_H: *num = o->rect.h; return MUI_RT_PROP_NUM;
#if MUI_USE_OPACITY
    case P_OPACITY: *num = mui_obj_opacity(o); return MUI_RT_PROP_NUM;
#endif
    case P_HIDDEN: *num = (o->flags & MUI_F_HIDDEN) != 0; return MUI_RT_PROP_NUM;
    case P_ENABLED: *num = !(o->flags & MUI_F_DISABLED); return MUI_RT_PROP_NUM;
    default: break;                     /* the text, or a member of the element's tag */
    }
    if (!strcmp(n, "text")) {
        const char *t = NULL;
#if MUI_USE_LABEL
        if (mui_is_label(o)) t = mui_label_text(o);
#endif
#if MUI_USE_BUTTON
        if (mui_is_button(o)) t = mui_button_text(o);
#endif
        const mui_rt_text_t *more = t ? NULL : text_of(o);
        if (more) t = more->get(o);
        if (!t) return MUI_RT_PROP_NONE;
        *str = t;
        return MUI_RT_PROP_STR;
    }
    if (mui_rt_member(o, n, false, num)) return MUI_RT_PROP_NUM;
    return MUI_RT_PROP_NONE;
}

bool mui_rt_prop_set_num(mui_obj_t *o, const char *n, int32_t v)
{
    switch (index_of(prop_names, P_COUNT, n)) {
    case P_X: mui_obj_set_pos(o, (int16_t)v, o->rect.y); break;
    case P_Y: mui_obj_set_pos(o, o->rect.x, (int16_t)v); break;
    case P_W: mui_obj_set_size(o, (int16_t)v, o->rect.h); break;
    case P_H: mui_obj_set_size(o, o->rect.w, (int16_t)v); break;
#if MUI_USE_OPACITY
    case P_OPACITY: mui_obj_set_opacity(o, (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v)); break;
#endif
    case P_HIDDEN: mui_obj_set_hidden(o, v != 0); break;
    case P_ENABLED: mui_obj_set_enabled(o, v != 0); break;
    default: return mui_rt_member(o, n, true, &v);      /* a member of the element's tag, such as `value` */
    }
    return true;
}

bool mui_rt_prop_set_str(mui_obj_t *o, const char *n, const char *v)
{
    if (strcmp(n, "text")) return false;
#if MUI_USE_LABEL
    if (mui_is_label(o)) { mui_label_set_text(o, v); return true; }
#endif
#if MUI_USE_BUTTON
    if (mui_is_button(o)) { mui_button_set_text(o, v); return true; }
#endif
    const mui_rt_text_t *more = text_of(o);
    if (more) { more->set(o, v); return true; }
    (void)o; (void)v;
    return false;
}

#if MUI_USE_ANIM
bool mui_rt_prop_animate(mui_obj_t *o, const char *n, int32_t to, uint16_t ms, const char *ease)
{
    typedef char same_order[(int)P_X == MUI_PROP_X && (int)P_Y == MUI_PROP_Y && (int)P_W == MUI_PROP_WIDTH &&
                            (int)P_H == MUI_PROP_HEIGHT && (int)P_OPACITY == MUI_PROP_OPACITY ? 1 : -1];
    (void)sizeof(same_order);
    static const char *const eases[] = {
        [MUI_EASE_LINEAR] = "linear", [MUI_EASE_IN] = "in", [MUI_EASE_OUT] = "out", [MUI_EASE_IN_OUT] = "inout",
        [MUI_EASE_OVERSHOOT] = "overshoot", [MUI_EASE_BOUNCE] = "bounce",
    };
    enum { EASES = sizeof eases / sizeof eases[0] };
    const unsigned p = index_of(prop_names, P_OPACITY + 1, n);
    const unsigned e = ease ? index_of(eases, EASES, ease) : (unsigned)MUI_EASE_OUT;
    if (p > P_OPACITY || e >= EASES) return false;
    return mui_obj_animate(o, (mui_prop_t)p, to, ms, (mui_ease_t)e);
}
#endif
