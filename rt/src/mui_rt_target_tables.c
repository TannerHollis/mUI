/* The tables of `mui_rt_target.h`. They are in a file of their own, so that a firmware that
 * doesn't ask for them doesn't link their text: the strings of a file stay together.
 * `rt/tools/size_matrix.py` reads the rows, so each stays on one line. */
#include "mui/mui_rt_target.h"

/* The tables. `rt/tools/size_matrix.py` reads them, so each row stays on one line. */

static const mui_rt_target_tag_t g_tags[] = {
    { "mui", "mui_rt_tag_mui", "", "", 0 },
    { "mgui", "mui_rt_tag_mgui", "", "", 0 },
    { "label", "mui_rt_tag_label", "MUI_USE_LABEL", "", 2400 },
    { "button", "mui_rt_tag_button", "MUI_USE_BUTTON", "", 1628 },
    { "image", "mui_rt_tag_image", "MUI_USE_IMAGE", "", 1580 },
    { "panel", "mui_rt_tag_panel", "MUI_USE_PANEL", "", 1428 },
    { "separator", "mui_rt_tag_separator", "MUI_USE_SEPARATOR", "", 196 },
    { "progress", "mui_rt_tag_progress", "MUI_USE_PROGRESS", "", 452 },
    { "slider", "mui_rt_tag_slider", "MUI_USE_SLIDER", "", 796 },
    { "toggle", "mui_rt_tag_toggle", "MUI_USE_TOGGLE", "", 472 },
    { "checkbox", "mui_rt_tag_checkbox", "MUI_USE_CHECKBOX", "", 944 },
    { "radio", "mui_rt_tag_radio", "MUI_USE_RADIO", "", 764 },
    { "textfield", "mui_rt_tag_textfield", "MUI_USE_TEXTFIELD", "", 912 },
    { "listbox", "mui_rt_tag_listbox", "MUI_USE_LISTBOX", "", 2372 },
    { "combobox", "mui_rt_tag_combobox", "MUI_USE_COMBOBOX", "MUI_USE_LISTBOX", 892 },
    { "scrollbar", "mui_rt_tag_scrollbar", "MUI_USE_SCROLLBAR", "", 1760 },
    { "tooltip", "mui_rt_tag_tooltip", "MUI_USE_TOOLTIP", "", 560 },
    { "grid", "mui_rt_tag_grid", "MUI_USE_GRID", "", 1432 },
    { "textarea", "mui_rt_tag_textarea", "MUI_USE_TEXTAREA", "", 2904 },
    { "arc", "mui_rt_tag_arc", "MUI_USE_ARC", "", 1312 },
    { "spinner", "mui_rt_tag_spinner", "MUI_USE_SPINNER", "", 392 },
    { "roller", "mui_rt_tag_roller", "MUI_USE_ROLLER", "", 1384 },
    { "chart", "mui_rt_tag_chart", "MUI_USE_CHART", "", 2036 },
    { "dialog", "mui_rt_tag_dialog", "MUI_USE_DIALOG", "", 956 },
    { "tabview", "mui_rt_tag_tabview", "MUI_USE_TABVIEW", "", 1120 },
    { "tab", "mui_rt_tag_tab", "MUI_USE_TABVIEW", "", 0 },
    { "keyboard", "mui_rt_tag_keyboard", "MUI_USE_KEYBOARD", "", 1616 },
    { "scrollview", "mui_rt_tag_scrollview", "MUI_USE_SCROLLVIEW", "", 980 },
    { "row", "mui_rt_tag_row", "MUI_USE_FLEX", "", 1768 },
    { "column", "mui_rt_tag_column", "MUI_USE_FLEX", "", 0 },
};

static const mui_rt_target_switch_t g_switches[] = {
    { "MUI_CFG_ANIM", "display", "", "`animate()` in scripts, `<animate>`", 932, 352, 0 },
    { "MUI_CFG_STATE_ANIM", "display", "MUI_CFG_ANIM", "Fades between the states of a widget", 124, 0, 0 },
    { "MUI_CFG_EASING_EXTRA", "display", "MUI_CFG_ANIM", "The easings `\"overshoot\"` and `\"bounce\"`", 40, 0, 0 },
    { "MUI_CFG_OBJ_STYLE", "display", "", "Per-object style, which `bg`, `color`, `radius`, `class`, and themes set", 1140, 4, 0 },
    { "MUI_CFG_BORDER", "display", "MUI_CFG_OBJ_STYLE", "`border`, `border-color`", 364, 0, 0 },
    { "MUI_CFG_SHADOW", "display", "MUI_CFG_OBJ_STYLE", "`shadow`", 1316, 0, 0 },
    { "MUI_CFG_OPACITY", "display", "", "`opacity`", 636, 4, 0 },
    { "MUI_CFG_PANEL_NONE", "display", "MUI_USE_PANEL", "`bg=\"none\"` on a panel", 108, 0, 0 },
    { "MUI_CFG_TOUCH_THROUGH", "display", "", "`touch=\"pass\"`", 132, 0, 0 },
    { "MUI_CFG_IMG_NINE", "display", "MUI_USE_IMAGE", "Nine-patch images", 1176, 0, 0 },
    { "MUI_CFG_IMG_SCALE", "display", "MUI_USE_IMAGE", "Scaled images", 1180, 0, 0 },
    { "MUI_CFG_IMG_RLE", "display", "MUI_USE_IMAGE", "Run-length compressed images", 936, 164, 0 },
    { "MUI_CFG_FONT_CACHE", "display", "", "A glyph cache that speeds up text", 476, 156, 0 },
    { "MUI_CFG_KINETIC", "display", "", "Flick scrolling", 1300, 0, 0 },
    { "MUI_CFG_FLEX_WRAP", "display", "MUI_USE_FLEX", "Wrapping rows and columns", 144, 0, 0 },
    { "MUI_RT_IDS", "runtime", "", "`id`, `mui_rt_find()`, and everything in scripts that names an element", 264, 0, 1 },
    { "MUI_RT_HANDLERS", "runtime", "", "`onclick`, `onchange`, `onsubmit`, `onchoice`", 536, 12, 1 },
    { "MUI_RT_WATCH", "runtime", "MUI_RT_HANDLERS", "`bind` and `mui_rt_watch()`", 184, 4, 0 },
    { "MUI_RT_STYLE_ATTRS", "runtime", "MUI_CFG_OBJ_STYLE", "`bg`, `color`, `radius`, `border`, `shadow` in markup", 872, 0, 0 },
    { "MUI_RT_CLASSES", "runtime", "MUI_RT_STYLE_ATTRS", "`<style>` and `class`", 900, 0, 0 },
    { "MUI_RT_PERCENT", "runtime", "", "`w=\"50%\"`", 108, 0, 0 },
    { "MUI_RT_SCRIPTS", "runtime", "", "`<script>` and the engine hook", 588, 304, 1 },
    { "MUI_RT_TIMERS", "runtime", "MUI_RT_SCRIPTS", "`after()`, `every()`, `cancel()`", 364, 292, 0 },
    { "MUI_RT_THEME", "runtime", "", "`theme` on `<mui>`", 568, 0, 0 },
    { "MUI_RT_PAGES", "runtime", "", "`goto`, `back`, `mui_rt_navigate()`, and a bundle of screens", 6724, 192, 1 },
    { "MUI_SC_FLOAT", "script", "", "The `float` type", 5160, 0, 0 },
    { "MUI_SC_ASSETS", "script", "", "`asset()` and the functions that read one", 620, 12, 0 },
    { "MUI_SC_ARRAYS", "script", "", "Indexing arrays and copying structs", 196, 0, 0 },
    { "MUI_SC_STRINGS", "script", "", "`print`, `format`, `parse_int()`, and the string functions", 1680, 0, 0 },
    { "MUI_SC_TEMPLATES", "script", "", "`template()`, copies of a template, and their parts", 1020, 12, 0 },
    { "MUI_SC_ATTACH", "script", "MUI_RT_HANDLERS", "`e->on()` and `e->off()`", 324, 0, 0 },
    { "MUI_SC_LISTS", "script", "", "`e->items()` and the points of a chart", 212, 0, 0 },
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
