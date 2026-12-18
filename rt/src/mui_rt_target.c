#include "mui/mui_rt.h"
#include "mui/mui_rt_target.h"

const char *mui_rt_need_name(unsigned bit)
{
    static const char *const names[MUI_RT_NEED_COUNT] = {
        "MUI_RT_IDS", "MUI_RT_HANDLERS", "MUI_RT_STYLE_ATTRS", "MUI_CFG_BORDER", "MUI_CFG_SHADOW", "MUI_RT_CLASSES",
        "MUI_RT_PERCENT", "MUI_RT_SCRIPTS", "MUI_RT_THEME", "MUI_CFG_OPACITY", "MUI_CFG_TOUCH_THROUGH", "MUI_RT_PAGES",
        "MUI_CFG_PANEL_NONE", "MUI_USE_FLEX", "MUI_USE_GRID",
    };
    return bit < MUI_RT_NEED_COUNT ? names[bit] : "?";
}

uint32_t mui_rt_have_mask(void)
{
    uint32_t have = 0;
#if MUI_RT_IDS
    have |= MUI_RT_NEED_IDS;
#endif
#if MUI_RT_HANDLERS
    have |= MUI_RT_NEED_HANDLERS;
#endif
#if MUI_RT_STYLE_ATTRS
    have |= MUI_RT_NEED_STYLE;
#if MUI_CFG_BORDER
    have |= MUI_RT_NEED_BORDER;
#endif
#if MUI_CFG_SHADOW
    have |= MUI_RT_NEED_SHADOW;
#endif
#if MUI_USE_PANEL && MUI_CFG_PANEL_NONE
    have |= MUI_RT_NEED_PANEL_NONE;
#endif
#endif
#if MUI_RT_CLASSES
    have |= MUI_RT_NEED_CLASSES;
#endif
#if MUI_RT_PERCENT
    have |= MUI_RT_NEED_PERCENT;
#endif
#if MUI_RT_SCRIPTS
    have |= MUI_RT_NEED_SCRIPTS;
#endif
#if MUI_RT_THEME
    have |= MUI_RT_NEED_THEME;
#endif
#if MUI_CFG_OPACITY
    have |= MUI_RT_NEED_OPACITY;
#endif
#if MUI_CFG_TOUCH_THROUGH
    have |= MUI_RT_NEED_TOUCH;
#endif
#if MUI_RT_PAGES
    have |= MUI_RT_NEED_PAGES;
#endif
#if MUI_USE_FLEX
    have |= MUI_RT_NEED_FLEX_ITEM;
#endif
#if MUI_USE_GRID
    have |= MUI_RT_NEED_GRID_ITEM;
#endif
    return have;
}
