/* Reads and writes widget properties by name, for script engines. Each engine
 * binds these two functions once, instead of knowing every widget. */
#include <string.h>

#include "mgui/mg_rt.h"

mg_rt_prop_t mg_rt_prop_get(mg_obj_t *o, const char *n, int32_t *num, const char **str)
{
    if (!strcmp(n, "x")) { *num = o->rect.x; return MG_RT_PROP_NUM; }
    if (!strcmp(n, "y")) { *num = o->rect.y; return MG_RT_PROP_NUM; }
    if (!strcmp(n, "w")) { *num = o->rect.w; return MG_RT_PROP_NUM; }
    if (!strcmp(n, "h")) { *num = o->rect.h; return MG_RT_PROP_NUM; }
#if MG_CFG_OPACITY && MG_RT_PROPS_EXTRA
    if (!strcmp(n, "opacity")) { *num = mg_obj_opacity(o); return MG_RT_PROP_NUM; }
#endif
    if (!strcmp(n, "hidden")) { *num = (o->flags & MG_F_HIDDEN) != 0; return MG_RT_PROP_NUM; }
    if (!strcmp(n, "enabled")) { *num = !(o->flags & MG_F_DISABLED); return MG_RT_PROP_NUM; }
    if (!strcmp(n, "text")) {
        const char *t = NULL;
#if MG_USE_LABEL
        if (mg_is_label(o)) t = mg_label_text(o);
#endif
#if MG_USE_BUTTON && MG_RT_PROPS_EXTRA
        if (mg_is_button(o)) t = mg_button_text(o);
#endif
#if MG_USE_TEXTFIELD
        if (mg_is_textfield(o)) t = mg_textfield_text(o);
#endif
        if (!t) return MG_RT_PROP_NONE;
        *str = t;
        return MG_RT_PROP_STR;
    }
#if MG_USE_CHECKBOX
    if (!strcmp(n, "checked") && mg_is_checkbox(o)) { *num = mg_checkbox_checked(o); return MG_RT_PROP_NUM; }
#endif
#if MG_USE_TOGGLE
    if (!strcmp(n, "checked") && mg_is_toggle(o)) { *num = mg_toggle_on(o); return MG_RT_PROP_NUM; }
#endif
#if MG_USE_PROGRESS && MG_RT_PROPS_EXTRA
    if (!strcmp(n, "value") && mg_is_progress(o)) { *num = mg_progress_value(o); return MG_RT_PROP_NUM; }
#endif
#if MG_USE_SLIDER
    if (!strcmp(n, "value") && mg_is_slider(o)) { *num = mg_slider_value(o); return MG_RT_PROP_NUM; }
#endif
    if (mg_rt_member(o, n, false, num)) return MG_RT_PROP_NUM;
    return MG_RT_PROP_NONE;
}

bool mg_rt_prop_set_num(mg_obj_t *o, const char *n, int32_t v)
{
    if (!strcmp(n, "x")) mg_obj_set_pos(o, (int16_t)v, o->rect.y);
    else if (!strcmp(n, "y")) mg_obj_set_pos(o, o->rect.x, (int16_t)v);
    else if (!strcmp(n, "w")) mg_obj_set_size(o, (int16_t)v, o->rect.h);
    else if (!strcmp(n, "h")) mg_obj_set_size(o, o->rect.w, (int16_t)v);
    else if (!strcmp(n, "hidden")) mg_obj_set_hidden(o, v != 0);
    else if (!strcmp(n, "enabled")) mg_obj_set_enabled(o, v != 0);
#if MG_CFG_OPACITY
    else if (!strcmp(n, "opacity")) mg_obj_set_opacity(o, (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v));
#endif
    else if (!strcmp(n, "checked")) {
#if MG_USE_CHECKBOX
        if (mg_is_checkbox(o)) { mg_checkbox_set(o, v != 0); return true; }
#endif
#if MG_USE_TOGGLE
        if (mg_is_toggle(o)) { mg_toggle_set(o, v != 0); return true; }
#endif
        return false;
    } else if (!strcmp(n, "value")) {
#if MG_USE_SLIDER
        if (mg_is_slider(o)) { mg_slider_set(o, (int16_t)v); return true; }
#endif
#if MG_USE_PROGRESS
        if (mg_is_progress(o)) { mg_progress_set(o, (int16_t)v); return true; }
#endif
        return false;
    } else {
        int32_t value = v;
        return mg_rt_member(o, n, true, &value);
    }
    return true;
}

bool mg_rt_prop_set_str(mg_obj_t *o, const char *n, const char *v)
{
    if (strcmp(n, "text")) return false;
#if MG_USE_LABEL
    if (mg_is_label(o)) { mg_label_set_text(o, v); return true; }
#endif
#if MG_USE_BUTTON
    if (mg_is_button(o)) { mg_button_set_text(o, v); return true; }
#endif
#if MG_USE_TEXTFIELD
    if (mg_is_textfield(o)) { mg_textfield_set(o, v); return true; }
#endif
    (void)o; (void)v;
    return false;
}

#if MG_CFG_ANIM
bool mg_rt_prop_animate(mg_obj_t *o, const char *n, int32_t to, uint16_t ms, const char *ease)
{
    mg_prop_t p;
    mg_ease_t e = MG_EASE_OUT;
    if (!strcmp(n, "x")) p = MG_PROP_X;
    else if (!strcmp(n, "y")) p = MG_PROP_Y;
    else if (!strcmp(n, "w")) p = MG_PROP_WIDTH;
    else if (!strcmp(n, "h")) p = MG_PROP_HEIGHT;
    else if (!strcmp(n, "opacity")) p = MG_PROP_OPACITY;
    else return false;
    if (ease) {
        if (!strcmp(ease, "linear")) e = MG_EASE_LINEAR;
        else if (!strcmp(ease, "in")) e = MG_EASE_IN;
        else if (!strcmp(ease, "out")) e = MG_EASE_OUT;
        else if (!strcmp(ease, "inout")) e = MG_EASE_IN_OUT;
#if MG_CFG_EASING_EXTRA
        else if (!strcmp(ease, "overshoot")) e = MG_EASE_OVERSHOOT;
        else if (!strcmp(ease, "bounce")) e = MG_EASE_BOUNCE;
#endif
        else return false;
    }
    return mg_obj_animate(o, p, to, ms, e);
}
#endif
