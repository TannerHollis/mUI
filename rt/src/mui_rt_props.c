/* Reads and writes widget properties by name, for script engines. Each engine
 * binds these two functions once, instead of knowing every widget. */
#include <string.h>

#include "mui/mui_rt.h"

const mui_rt_text_t *mui_rt_more_text;

mui_rt_prop_t mui_rt_prop_get(mui_obj_t *o, const char *n, int32_t *num, const char **str)
{
    if (!strcmp(n, "x")) { *num = o->rect.x; return MUI_RT_PROP_NUM; }
    if (!strcmp(n, "y")) { *num = o->rect.y; return MUI_RT_PROP_NUM; }
    if (!strcmp(n, "w")) { *num = o->rect.w; return MUI_RT_PROP_NUM; }
    if (!strcmp(n, "h")) { *num = o->rect.h; return MUI_RT_PROP_NUM; }
#if MUI_CFG_OPACITY && MUI_RT_PROPS_EXTRA
    if (!strcmp(n, "opacity")) { *num = mui_obj_opacity(o); return MUI_RT_PROP_NUM; }
#endif
    if (!strcmp(n, "hidden")) { *num = (o->flags & MUI_F_HIDDEN) != 0; return MUI_RT_PROP_NUM; }
    if (!strcmp(n, "enabled")) { *num = !(o->flags & MUI_F_DISABLED); return MUI_RT_PROP_NUM; }
    if (!strcmp(n, "text")) {
        const char *t = NULL;
#if MUI_USE_LABEL
        if (mui_is_label(o)) t = mui_label_text(o);
#endif
#if MUI_USE_BUTTON && MUI_RT_PROPS_EXTRA
        if (mui_is_button(o)) t = mui_button_text(o);
#endif
#if MUI_USE_TEXTFIELD
        if (mui_is_textfield(o)) t = mui_textfield_text(o);
#endif
        if (!t && mui_rt_more_text && mui_rt_more_text->is(o)) t = mui_rt_more_text->get(o);
        if (!t) return MUI_RT_PROP_NONE;
        *str = t;
        return MUI_RT_PROP_STR;
    }
#if MUI_USE_CHECKBOX
    if (!strcmp(n, "checked") && mui_is_checkbox(o)) { *num = mui_checkbox_checked(o); return MUI_RT_PROP_NUM; }
#endif
#if MUI_USE_TOGGLE
    if (!strcmp(n, "checked") && mui_is_toggle(o)) { *num = mui_toggle_on(o); return MUI_RT_PROP_NUM; }
#endif
#if MUI_USE_PROGRESS && MUI_RT_PROPS_EXTRA
    if (!strcmp(n, "value") && mui_is_progress(o)) { *num = mui_progress_value(o); return MUI_RT_PROP_NUM; }
#endif
#if MUI_USE_SLIDER
    if (!strcmp(n, "value") && mui_is_slider(o)) { *num = mui_slider_value(o); return MUI_RT_PROP_NUM; }
#endif
    if (mui_rt_member(o, n, false, num)) return MUI_RT_PROP_NUM;
    return MUI_RT_PROP_NONE;
}

bool mui_rt_prop_set_num(mui_obj_t *o, const char *n, int32_t v)
{
    if (!strcmp(n, "x")) mui_obj_set_pos(o, (int16_t)v, o->rect.y);
    else if (!strcmp(n, "y")) mui_obj_set_pos(o, o->rect.x, (int16_t)v);
    else if (!strcmp(n, "w")) mui_obj_set_size(o, (int16_t)v, o->rect.h);
    else if (!strcmp(n, "h")) mui_obj_set_size(o, o->rect.w, (int16_t)v);
    else if (!strcmp(n, "hidden")) mui_obj_set_hidden(o, v != 0);
    else if (!strcmp(n, "enabled")) mui_obj_set_enabled(o, v != 0);
#if MUI_CFG_OPACITY
    else if (!strcmp(n, "opacity")) mui_obj_set_opacity(o, (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v));
#endif
    else if (!strcmp(n, "checked")) {
#if MUI_USE_CHECKBOX
        if (mui_is_checkbox(o)) { mui_checkbox_set(o, v != 0); return true; }
#endif
#if MUI_USE_TOGGLE
        if (mui_is_toggle(o)) { mui_toggle_set(o, v != 0); return true; }
#endif
        goto other;                    /* another tag's widget, such as a radio or an arc */
    } else if (!strcmp(n, "value")) {
#if MUI_USE_SLIDER
        if (mui_is_slider(o)) { mui_slider_set(o, (int16_t)v); return true; }
#endif
#if MUI_USE_PROGRESS
        if (mui_is_progress(o)) { mui_progress_set(o, (int16_t)v); return true; }
#endif
        goto other;                    /* another tag's widget, such as a radio or an arc */
    } else {
        int32_t value;
    other:
        value = v;
        return mui_rt_member(o, n, true, &value);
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
#if MUI_USE_TEXTFIELD
    if (mui_is_textfield(o)) { mui_textfield_set(o, v); return true; }
#endif
    if (mui_rt_more_text && mui_rt_more_text->is(o)) { mui_rt_more_text->set(o, v); return true; }
    (void)o; (void)v;
    return false;
}

#if MUI_CFG_ANIM
bool mui_rt_prop_animate(mui_obj_t *o, const char *n, int32_t to, uint16_t ms, const char *ease)
{
    mui_prop_t p;
    mui_ease_t e = MUI_EASE_OUT;
    if (!strcmp(n, "x")) p = MUI_PROP_X;
    else if (!strcmp(n, "y")) p = MUI_PROP_Y;
    else if (!strcmp(n, "w")) p = MUI_PROP_WIDTH;
    else if (!strcmp(n, "h")) p = MUI_PROP_HEIGHT;
    else if (!strcmp(n, "opacity")) p = MUI_PROP_OPACITY;
    else return false;
    if (ease) {
        if (!strcmp(ease, "linear")) e = MUI_EASE_LINEAR;
        else if (!strcmp(ease, "in")) e = MUI_EASE_IN;
        else if (!strcmp(ease, "out")) e = MUI_EASE_OUT;
        else if (!strcmp(ease, "inout")) e = MUI_EASE_IN_OUT;
#if MUI_CFG_EASING_EXTRA
        else if (!strcmp(ease, "overshoot")) e = MUI_EASE_OVERSHOOT;
        else if (!strcmp(ease, "bounce")) e = MUI_EASE_BOUNCE;
#endif
        else return false;
    }
    return mui_obj_animate(o, p, to, ms, e);
}
#endif
