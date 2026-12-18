/* The tables of `mui_rt_target.h`. They are in a file of their own, so that a firmware that
 * doesn't ask for them doesn't link their text: the strings of a file stay together.
 * `rt/tools/size_matrix.py` reads the rows, so each stays on one line. */
#include "mui/mui_rt_target.h"

/* The tables. `rt/tools/size_matrix.py` reads them, so each row stays on one line. */

static const mui_rt_target_tag_t g_tags[] = {
    { "mui", "mui_rt_tag_mui", "", "", 0, 0 },
    { "label", "mui_rt_tag_label", "MUI_USE_LABEL", "", 2216, 0 },
    { "button", "mui_rt_tag_button", "MUI_USE_BUTTON", "", 1520, 0 },
    { "image", "mui_rt_tag_image", "MUI_USE_IMAGE", "", 3356, 0 },
    { "panel", "mui_rt_tag_panel", "MUI_USE_PANEL", "", 1384, 0 },
    { "separator", "mui_rt_tag_separator", "MUI_USE_SEPARATOR", "", 192, 0 },
    { "progress", "mui_rt_tag_progress", "MUI_USE_PROGRESS", "", 436, 0 },
    { "slider", "mui_rt_tag_slider", "MUI_USE_SLIDER", "", 760, 0 },
    { "toggle", "mui_rt_tag_toggle", "MUI_USE_TOGGLE", "", 460, 0 },
    { "checkbox", "mui_rt_tag_checkbox", "MUI_USE_CHECKBOX", "", 916, 0 },
    { "radio", "mui_rt_tag_radio", "MUI_USE_RADIO", "", 728, 0 },
    { "textfield", "mui_rt_tag_textfield", "MUI_USE_TEXTFIELD", "", 876, 0 },
    { "listbox", "mui_rt_tag_listbox", "MUI_USE_LISTBOX", "", 2344, 0 },
    { "combobox", "mui_rt_tag_combobox", "MUI_USE_COMBOBOX", "MUI_USE_LISTBOX", 876, 0 },
    { "scrollbar", "mui_rt_tag_scrollbar", "MUI_USE_SCROLLBAR", "", 1648, 0 },
    { "tooltip", "mui_rt_tag_tooltip", "MUI_USE_TOOLTIP", "", 508, 0 },
    { "grid", "mui_rt_tag_grid", "MUI_USE_GRID", "", 1084, MUI_RT_NEED_GRID_ITEM },
    { "textarea", "mui_rt_tag_textarea", "MUI_USE_TEXTAREA", "", 2872, 0 },
    { "arc", "mui_rt_tag_arc", "MUI_USE_ARC", "", 1240, 0 },
    { "spinner", "mui_rt_tag_spinner", "MUI_USE_SPINNER", "", 352, 0 },
    { "roller", "mui_rt_tag_roller", "MUI_USE_ROLLER", "", 1372, 0 },
    { "chart", "mui_rt_tag_chart", "MUI_USE_CHART", "", 1680, 0 },
    { "dialog", "mui_rt_tag_dialog", "MUI_USE_DIALOG", "", 880, 0 },
    { "tabview", "mui_rt_tag_tabview", "MUI_USE_TABVIEW", "", 1104, 0 },
    { "tab", "mui_rt_tag_tab", "MUI_USE_TABVIEW", "", 0, 0 },
    { "keyboard", "mui_rt_tag_keyboard", "MUI_USE_KEYBOARD", "", 1616, 0 },
    { "scrollview", "mui_rt_tag_scrollview", "MUI_USE_SCROLLVIEW", "", 952, 0 },
    { "row", "mui_rt_tag_row", "MUI_USE_FLEX", "", 1424, MUI_RT_NEED_FLEX_ITEM },
    { "column", "mui_rt_tag_column", "MUI_USE_FLEX", "", 0, MUI_RT_NEED_FLEX_ITEM },
};

static const mui_rt_target_switch_t g_switches[] = {
    { "MUI_CFG_ANIM", "display", "", "`animate()` in scripts, `<animate>`", 920, 352, 0, 0, MUI_RT_SCRIPT_ANIM },
    { "MUI_CFG_STATE_ANIM", "display", "MUI_CFG_ANIM", "Fades between the states of a widget", 124, 0, 0, 0, 0 },
    { "MUI_CFG_EASING_EXTRA", "display", "MUI_CFG_ANIM", "The easings `\"overshoot\"` and `\"bounce\"`", 24, 0, 0, 0, MUI_RT_SCRIPT_EASING },
    { "MUI_CFG_OBJ_STYLE", "display", "", "Per-object style, which `bg`, `color`, `radius`, `class`, and themes set", 1844, 4, 0, 0, 0 },
    { "MUI_CFG_BORDER", "display", "MUI_CFG_OBJ_STYLE", "`border`, `border-color`", 332, 0, 0, MUI_RT_NEED_BORDER, 0 },
    { "MUI_CFG_SHADOW", "display", "MUI_CFG_OBJ_STYLE", "`shadow`", 1296, 0, 0, MUI_RT_NEED_SHADOW, 0 },
    { "MUI_CFG_OPACITY", "display", "", "`opacity`", 600, 4, 0, MUI_RT_NEED_OPACITY, 0 },
    { "MUI_CFG_PANEL_NONE", "display", "MUI_USE_PANEL", "`bg=\"none\"` on a panel", 84, 0, 0, MUI_RT_NEED_PANEL_NONE, 0 },
    { "MUI_CFG_TOUCH_THROUGH", "display", "", "`touch=\"pass\"`", 72, 0, 0, MUI_RT_NEED_TOUCH, 0 },
    { "MUI_CFG_IMG_NINE", "display", "MUI_USE_IMAGE", "Nine-patch images", 1176, 0, 0, 0, 0 },
    { "MUI_CFG_IMG_SCALE", "display", "MUI_USE_IMAGE", "Scaled images", 1180, 0, 0, 0, 0 },
    { "MUI_CFG_IMG_RLE", "display", "MUI_USE_IMAGE", "Run-length compressed images", 936, 164, 0, 0, 0 },
    { "MUI_CFG_FONT_CACHE", "display", "", "A glyph cache that speeds up text", 476, 156, 0, 0, 0 },
    { "MUI_CFG_KINETIC", "display", "", "Flick scrolling", 1300, 0, 0, 0, 0 },
    { "MUI_CFG_FLEX_WRAP", "display", "MUI_USE_FLEX", "Wrapping rows and columns", 136, 0, 0, 0, 0 },
    { "MUI_RT_IDS", "runtime", "", "`id`, `mui_rt_find()`, and everything in scripts that names an element", 172, 0, 1, MUI_RT_NEED_IDS, 0 },
    { "MUI_RT_HANDLERS", "runtime", "", "`onclick`, `onchange`, `onsubmit`, `onchoice`", 348, 12, 1, MUI_RT_NEED_HANDLERS, 0 },
    { "MUI_RT_WATCH", "runtime", "MUI_RT_HANDLERS", "`bind` and `mui_rt_watch()`", 172, 4, 0, 0, MUI_RT_SCRIPT_WATCH },
    { "MUI_RT_STYLE_ATTRS", "runtime", "MUI_CFG_OBJ_STYLE", "`bg`, `color`, `radius`, `border`, `shadow` in markup", 232, 0, 0, MUI_RT_NEED_STYLE, 0 },
    { "MUI_RT_PERCENT", "runtime", "", "`w=\"50%\"`", 40, 0, 0, MUI_RT_NEED_PERCENT, 0 },
    { "MUI_RT_SCRIPTS", "runtime", "", "`<script>` and the engine hook", 308, 300, 1, MUI_RT_NEED_SCRIPTS, 0 },
    { "MUI_RT_TIMERS", "runtime", "MUI_RT_SCRIPTS", "`after()`, `every()`, `cancel()`", 348, 292, 0, 0, MUI_RT_SCRIPT_TIMERS },
    { "MUI_RT_THEME", "runtime", "", "`theme` on `<mui>`", 472, 0, 0, MUI_RT_NEED_THEME, 0 },
    { "MUI_RT_PAGES", "runtime", "", "`goto`, `back`, `mui_rt_navigate()`, and a bundle of screens", 3564, 188, 1, MUI_RT_NEED_PAGES, 0 },
    { "MUI_SC_FLOAT", "script", "", "The `float` type", 5140, 0, 0, 0, MUI_RT_SCRIPT_FLOAT },
    { "MUI_SC_ASSETS", "script", "", "`asset()` and the functions that read one", 588, 12, 0, 0, MUI_RT_SCRIPT_ASSETS },
    { "MUI_SC_ARRAYS", "script", "", "Indexing arrays and copying structs", 176, 0, 0, 0, MUI_RT_SCRIPT_ARRAYS },
    { "MUI_SC_STRINGS", "script", "", "`print`, `format`, `parse_int()`, and the string functions", 1680, 0, 0, 0, MUI_RT_SCRIPT_STRINGS },
    { "MUI_SC_TEMPLATES", "script", "", "`template()`, copies of a template, and their parts", 952, 12, 0, 0, MUI_RT_SCRIPT_TEMPLATES },
    { "MUI_SC_ATTACH", "script", "MUI_RT_HANDLERS", "`e->on()` and `e->off()`", 336, 0, 0, 0, MUI_RT_SCRIPT_ATTACH },
    { "MUI_SC_LISTS", "script", "", "`e->items()` and the points of a chart", 212, 0, 0, 0, MUI_RT_SCRIPT_LISTS },
};

const mui_rt_target_tag_t *mui_rt_target_tags(unsigned *count)
{
    *count = (unsigned)(sizeof g_tags / sizeof g_tags[0]);
    return g_tags;
}

const mui_rt_target_switch_t *mui_rt_target_switches(unsigned *count)
{
    *count = (unsigned)(sizeof g_switches / sizeof g_switches[0]);
    return g_switches;
}
