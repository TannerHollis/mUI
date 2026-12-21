/* SPDX-License-Identifier: Apache-2.0 */
#include "mui/mui_rt.h"
#include "mui/mui_rt_target.h"

const char *mui_rt_need_name(unsigned bit)
{
    static const char *const names[MUI_RT_NEED_COUNT] = {
        "?", "?", "MUI_USE_STYLES", "MUI_USE_STYLES", "MUI_USE_SHADOW", "?", "MUI_USE_SCRIPTS", "MUI_USE_STYLES", "MUI_USE_OPACITY", "MUI_USE_TOUCH_EXTRAS", "MUI_USE_PAGES",
        "?", "MUI_USE_FLEX", "MUI_USE_GRID",
    };
    return bit < MUI_RT_NEED_COUNT ? names[bit] : "?";
}

uint32_t mui_rt_have_mask(void)
{
    uint32_t have = 0;
    have |= MUI_RT_NEED_IDS;
    have |= MUI_RT_NEED_HANDLERS;
#if MUI_USE_STYLES
    have |= MUI_RT_NEED_STYLE;
#if MUI_USE_STYLES
    have |= MUI_RT_NEED_BORDER;
#endif
#if MUI_USE_SHADOW
    have |= MUI_RT_NEED_SHADOW;
#endif
#endif
#if MUI_USE_PANEL
    have |= MUI_RT_NEED_PANEL_NONE;
#endif
    have |= MUI_RT_NEED_PERCENT;
#if MUI_USE_SCRIPTS
    have |= MUI_RT_NEED_SCRIPTS;
#endif
#if MUI_USE_STYLES
    have |= MUI_RT_NEED_THEME;
#endif
#if MUI_USE_OPACITY
    have |= MUI_RT_NEED_OPACITY;
#endif
#if MUI_USE_TOUCH_EXTRAS
    have |= MUI_RT_NEED_TOUCH;
#endif
#if MUI_USE_PAGES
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
