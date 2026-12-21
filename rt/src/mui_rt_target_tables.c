/* SPDX-License-Identifier: Apache-2.0 */
/* The tables of `mui_rt_target.h`. They are in a file of their own, so that a firmware that
 * doesn't ask for them doesn't link their text: the strings of a file stay together.
 * `rt/tools/size_matrix.py` reads the rows, so each stays on one line. */
#include "mui/mui_rt_target.h"

/* The tables. `rt/tools/size_matrix.py` reads them, so each row stays on one line. */

/* begin gen_features.py */
static const mui_rt_target_tag_t g_tags[] = {
    { "mui", "mui_rt_tag_mui", "", "", 0, 0 },
    { "label", "mui_rt_tag_label", "MUI_USE_LABEL", "", 2216, 0 },
    { "button", "mui_rt_tag_button", "MUI_USE_BUTTON", "", 1528, 0 },
    { "image", "mui_rt_tag_image", "MUI_USE_IMAGE", "", 4252, 0 },
    { "panel", "mui_rt_tag_panel", "MUI_USE_PANEL", "", 1384, 0 },
    { "separator", "mui_rt_tag_separator", "MUI_USE_SEPARATOR", "", 192, 0 },
    { "progress", "mui_rt_tag_progress", "MUI_USE_PROGRESS", "", 436, 0 },
    { "slider", "mui_rt_tag_slider", "MUI_USE_SLIDER", "", 760, 0 },
    { "toggle", "mui_rt_tag_toggle", "MUI_USE_TOGGLE", "", 460, 0 },
    { "checkbox", "mui_rt_tag_checkbox", "MUI_USE_CHECKBOX", "", 916, 0 },
    { "radio", "mui_rt_tag_radio", "MUI_USE_RADIO", "", 728, 0 },
    { "textfield", "mui_rt_tag_textfield", "MUI_USE_TEXTFIELD", "", 876, 0 },
    { "listbox", "mui_rt_tag_listbox", "MUI_USE_LISTBOX", "", 2348, 0 },
    { "combobox", "mui_rt_tag_combobox", "MUI_USE_COMBOBOX", "MUI_USE_LISTBOX", 876, 0 },
    { "scrollbar", "mui_rt_tag_scrollbar", "MUI_USE_SCROLLBAR", "", 1648, 0 },
    { "tooltip", "mui_rt_tag_tooltip", "MUI_USE_TOOLTIP", "", 508, 0 },
    { "grid", "mui_rt_tag_grid", "MUI_USE_GRID", "", 1084, MUI_RT_NEED_GRID_ITEM },
    { "textarea", "mui_rt_tag_textarea", "MUI_USE_TEXTAREA", "", 2872, 0 },
    { "arc", "mui_rt_tag_arc", "MUI_USE_ARC", "", 1244, 0 },
    { "spinner", "mui_rt_tag_spinner", "MUI_USE_SPINNER", "", 348, 0 },
    { "roller", "mui_rt_tag_roller", "MUI_USE_ROLLER", "", 1372, 0 },
    { "chart", "mui_rt_tag_chart", "MUI_USE_CHART", "", 1688, 0 },
    { "dialog", "mui_rt_tag_dialog", "MUI_USE_DIALOG", "MUI_USE_LABEL MUI_USE_BUTTON", 880, 0 },
    { "tabview", "mui_rt_tag_tabview", "MUI_USE_TABVIEW", "MUI_USE_PANEL", 1108, 0 },
    { "tab", "mui_rt_tag_tab", "MUI_USE_TABVIEW", "MUI_USE_PANEL", 0, 0 },
    { "keyboard", "mui_rt_tag_keyboard", "MUI_USE_KEYBOARD", "", 1220, 0 },
    { "scrollview", "mui_rt_tag_scrollview", "MUI_USE_SCROLLVIEW", "", 952, 0 },
    { "row", "mui_rt_tag_row", "MUI_USE_FLEX", "", 1424, MUI_RT_NEED_FLEX_ITEM },
    { "column", "mui_rt_tag_column", "MUI_USE_FLEX", "", 0, MUI_RT_NEED_FLEX_ITEM },
};

static const mui_rt_target_switch_t g_switches[] = {
    { "MUI_USE_STYLES", "display", "", "A style for each object, borders, gradients, text spacing, `class`, and themes", 2756, 16, 0, MUI_RT_NEED_STYLE | MUI_RT_NEED_BORDER | MUI_RT_NEED_THEME, 0 },
    { "MUI_USE_SHADOW", "display", "MUI_USE_STYLES", "Soft shadows: `shadow`", 1296, 0, 0, MUI_RT_NEED_SHADOW, 0 },
    { "MUI_USE_OPACITY", "display", "", "`opacity`", 604, 4, 0, MUI_RT_NEED_OPACITY, 0 },
    { "MUI_USE_AA", "display", "", "Smooth edges on rounded shapes and arcs", 28, 0, 0, 0, 0 },
    { "MUI_USE_ANIM", "display", "", "Animations, `animate()` in scripts, and fades between a widget's states", 2036, 352, 0, 0, MUI_RT_SCRIPT_ANIM | MUI_RT_SCRIPT_EASING },
    { "MUI_USE_FLICK", "display", "", "Lists and views that keep moving after a flick, and bounce at their ends", 1296, 0, 0, 0, 0 },
    { "MUI_USE_GESTURES", "display", "", "Long press and swipe", 324, 24, 0, 0, 0 },
    { "MUI_USE_MULTITOUCH", "display", "", "A second finger, and pinch", 572, 24, 0, 0, 0 },
    { "MUI_USE_TOUCH_EXTRAS", "display", "", "Touches that pass labels, clicks that reach the parents, and `touch=\"pass\"`", 560, 8, 0, MUI_RT_NEED_TOUCH, 0 },
    { "MUI_USE_IMG_FORMATS", "display", "MUI_USE_IMAGE", "32-bit, palette, and transparent images", 848, 0, 0, 0, 0 },
    { "MUI_USE_IMG_RLE", "display", "MUI_USE_IMAGE", "Run-length compressed images", 936, 168, 0, 0, 0 },
    { "MUI_USE_IMG_SCALE", "display", "MUI_USE_IMAGE", "Scaled images", 1180, 0, 0, 0, 0 },
    { "MUI_USE_IMG_NINE", "display", "MUI_USE_IMAGE", "Nine-slice and tiled images", 1176, 0, 0, 0, 0 },
    { "MUI_USE_FONT_CACHE", "display", "", "A cache for fonts in external storage", 472, 160, 0, 0, 0 },
    { "MUI_USE_PAGES", "runtime", "", "`goto`, `back`, `mui_rt_navigate()`, and a bundle of screens", 24552, 1064, 1, MUI_RT_NEED_PAGES, 0 },
    { "MUI_USE_SCRIPTS", "runtime", "MUI_USE_PAGES", "`<script>` and the engine hook", 21044, 884, 1, MUI_RT_NEED_SCRIPTS, 0 },
    { "MUI_USE_TIMERS", "runtime", "MUI_USE_SCRIPTS", "`after()`, `every()`, `cancel()`", 348, 296, 0, 0, MUI_RT_SCRIPT_TIMERS },
    { "MUI_USE_FLOAT", "script", "MUI_USE_SCRIPTS", "The `float` type", 5080, 0, 0, 0, MUI_RT_SCRIPT_FLOAT },
    { "MUI_USE_STRINGS", "script", "MUI_USE_SCRIPTS", "`print`, `format`, `parse_int()`, and the string functions", 1680, 0, 0, 0, MUI_RT_SCRIPT_STRINGS },
    { "MUI_USE_TEMPLATES", "script", "MUI_USE_SCRIPTS", "`template()`, copies of a template, and their parts", 952, 8, 0, 0, MUI_RT_SCRIPT_TEMPLATES },
    { "MUI_USE_ASSETS", "script", "MUI_USE_SCRIPTS", "`asset()` and the functions that read one", 588, 8, 0, 0, MUI_RT_SCRIPT_ASSETS },
};
/* end gen_features.py */

/* The defaults are the values in the headers. `tests/test_rt_feature.c` checks
 * them, and fails if a header has a limit that the table lacks. */
static const mui_rt_target_limit_t g_limits[] = {
    { "MUI_MAX_TABS", "display", "Tabs in one `tabview`", 6, MUI_RT_CHECK_SCREEN, "The screen fails to load, with `MUI_RT_E_ATTR`.", MUI_RT_COST_MEMORY, 8 },
    { "MUI_MAX_CHART_SERIES", "display", "Series in one `chart`", 3, MUI_RT_CHECK_SCREEN, "The chart keeps the first series.", MUI_RT_COST_MEMORY, 2 },
    { "MUI_MAX_GRID", "display", "Rows or columns of one `grid`", 8, MUI_RT_CHECK_SCREEN, "The screen fails to load, with `MUI_RT_E_ATTR`.", MUI_RT_COST_STACK, 4 },
    { "MUI_MAX_ANIMS", "display", "Animations at one time", 8, MUI_RT_CHECK_RUN, "A new animation doesn't start.", MUI_RT_COST_STATIC, 44 },
    { "MUI_MAX_DIRTY", "display", "Changed areas that the library tracks before it draws", 4, MUI_RT_CHECK_RUN, "Areas merge, and more pixels are drawn.", MUI_RT_COST_STATIC, 16 },
    { "MUI_MAX_FONT_RANGES", "display", "Glyph ranges that the library reads from one font", 4, MUI_RT_CHECK_PROJECT, "The extra ranges are ignored, and their glyphs don't draw.", MUI_RT_COST_STATIC, 16 },
    { "MUI_MAX_RLE_STOPS", "display", "Compressed images that keep their place on one line", 2, MUI_RT_CHECK_RUN, "Lines that cross more images get slower: each decodes from the top of the image again.", MUI_RT_COST_STATIC, 80 },
    { "MUI_MAX_CACHED_FONTS", "display", "Fonts that the glyph cache holds", 2, MUI_RT_CHECK_PROJECT, "Text in other fonts draws without the cache, more slowly.", MUI_RT_COST_STATIC, 68 },
    { "MUI_MAX_DEPTH", "runtime", "How deep a screen's elements nest", 16, MUI_RT_CHECK_SCREEN, "The screen fails to load, with `MUI_RT_E_MEMORY` and `depth`.", MUI_RT_COST_STACK, 12 },
    { "MUI_MAX_WINDOW", "runtime", "Bytes of the strings of one element, read from external storage", 288, MUI_RT_CHECK_SCREEN, "The screen fails to load from storage, with `MUI_RT_E_MEMORY` and `window`.", MUI_RT_COST_STACK, 1 },
    { "MUI_MAX_ITEMS", "runtime", "Rows that a script gives one widget", 32, MUI_RT_CHECK_RUN, "The widget keeps the first rows.", MUI_RT_COST_MEMORY, 4 },
    { "MUI_MAX_BACK", "runtime", "Pages that `back()` can return to", 4, MUI_RT_CHECK_RUN, "The oldest page is forgotten.", MUI_RT_COST_STATIC, 24 },
    { "MUI_MAX_PAGE_NAME", "runtime", "Bytes of a page's name, with the final zero", 24, MUI_RT_CHECK_PROJECT, "`navigate()` to that page fails.", MUI_RT_COST_STATIC, 6 },
    { "MUI_MAX_TIMERS", "runtime", "Timers that run at one time", 8, MUI_RT_CHECK_RUN, "`after()` and `every()` fail, and return 0.", MUI_RT_COST_STATIC, 36 },
    { "MUI_MAX_TIMER_NAME", "runtime", "Bytes of the name of a function that a timer calls, with the final zero", 24, MUI_RT_CHECK_SCRIPT, "The timer fails to start.", MUI_RT_COST_STATIC, 8 },
    { "MUI_MAX_CALL_DEPTH", "script", "How deep script calls go", 16, MUI_RT_CHECK_RUN, "The script stops with `MUI_SC_E_STACK`.", MUI_RT_COST_STACK, 16 },
    { "MUI_MAX_VALUES", "script", "Values that expressions and arguments hold at once", 48, MUI_RT_CHECK_RUN, "The script stops with `MUI_SC_E_STACK`.", MUI_RT_COST_STATIC, 4 },
    { "MUI_MAX_SCRIPT_TEXT", "script", "Bytes of an element's text that a script reads or writes, with the final zero", 64, MUI_RT_CHECK_RUN, "A longer text is cut to fit.", MUI_RT_COST_STACK, 1 },
    { "MUI_MAX_SCRIPT_ID", "script", "Bytes of an `id` that a script finds, with the final zero", 32, MUI_RT_CHECK_SCREEN, "The script doesn't find the element.", MUI_RT_COST_STATIC, 3 },
    { "", "runtime", "Copies of templates that exist at one time", 4095, MUI_RT_CHECK_RUN, "Numbers come round again, and skip copies that still exist.", MUI_RT_COST_NONE, 0 },
    { "MUI_RT_MEM_SCREEN_SIZE", "runtime", "Bytes of the screen's block, with `MUI_RT_MEM_SCREEN` static: the largest page, with its template copies", 4096, MUI_RT_CHECK_PROJECT, "A screen that doesn't fit fails to load, with `MUI_RT_E_MEMORY`, and the page before it comes back.", MUI_RT_COST_STATIC, 1 },
    { "MUI_RT_MEM_IMAGE_SIZE", "runtime", "Bytes of the image rows, with `MUI_RT_MEM_IMAGE` static", 640, MUI_RT_CHECK_PROJECT, "An image that needs more is skipped, and `MUI_ERR_NO_MEMORY` is reported.", MUI_RT_COST_STATIC, 1 },
    { "MUI_RT_MEM_DISPLAY_SIZE", "runtime", "Bytes of the band buffers, with `MUI_RT_MEM_DISPLAY` static", 4096, MUI_RT_CHECK_PROJECT, "`mui_rt_mem_setup()` fails, and reports `MUI_ERR_NO_MEMORY`.", MUI_RT_COST_STATIC, 1 },
    { "MUI_RT_MEM_STORAGE_SIZE", "runtime", "Bytes of the storage buffer", 512, MUI_RT_CHECK_PROJECT, "Assets read in more pieces.", MUI_RT_COST_STATIC, 1 },
    { "MUI_RT_MEM_SCRIPT_SIZE", "runtime", "Bytes of the script engine's block, with no memory in `mui_rt_sc_config_t`", 1024, MUI_RT_CHECK_PROJECT, "`mui_rt_sc_start()` fails with `MUI_SC_E_MEMORY`.", MUI_RT_COST_STATIC, 1 },
    { "", "firmware", "Bytes of the script memory, from `mui_rt_sc_config_t.memory_size`", 0, MUI_RT_CHECK_PROJECT, "`mui_rt_sc_start()` fails, with `MUI_SC_E_MEMORY`.", MUI_RT_COST_NONE, 0 },
    { "", "compiler", "Bytes of the text inside an element, and of one string", 255, MUI_RT_CHECK_SCREEN, "The compiler cuts it.", MUI_RT_COST_NONE, 0 },
    { "", "compiler", "Bytes of all the strings of one element", 288, MUI_RT_CHECK_SCREEN, "The compiler refuses the element.", MUI_RT_COST_NONE, 0 },
    { "", "compiler", "Points of one series of a `chart`", 1024, MUI_RT_CHECK_SCREEN, "The compiler keeps the first points.", MUI_RT_COST_NONE, 0 },
    { "", "compiler", "Tracks of a `grid`", 16, MUI_RT_CHECK_SCREEN, "The compiler keeps the first tracks.", MUI_RT_COST_NONE, 0 },
    { "MUI_XML_BUF_MAX", "compiler", "Bytes of a tag's name, attribute names, and values", 384, MUI_RT_CHECK_SCREEN, "The compiler refuses the element.", MUI_RT_COST_NONE, 0 },
    { "MUI_XML_ATTR_MAX", "compiler", "Attributes on one element", 16, MUI_RT_CHECK_SCREEN, "The compiler refuses the element.", MUI_RT_COST_NONE, 0 },
    { "MUI_XML_DEPTH_MAX", "compiler", "How deep the markup nests", 16, MUI_RT_CHECK_SCREEN, "The compiler refuses the screen.", MUI_RT_COST_NONE, 0 },
};

/* `rt/tools/size_matrix.py presets --table` measures them and prints these rows */
static const mui_rt_target_preset_t g_presets[] = {
    { "Minimal", "Screens of labels, buttons, and simple controls, handled in C: no scripts, pages, or animation",
      "MUI_USE_ANIM MUI_USE_ARC MUI_USE_ASSETS MUI_USE_CHART MUI_USE_CHECKBOX MUI_USE_COMBOBOX MUI_USE_DIALOG "
      "MUI_USE_FLICK MUI_USE_FLOAT MUI_USE_FONT_CACHE MUI_USE_GESTURES MUI_USE_GRID MUI_USE_IMG_NINE MUI_USE_IMG_RLE "
      "MUI_USE_IMG_SCALE MUI_USE_KEYBOARD MUI_USE_LISTBOX MUI_USE_MULTITOUCH MUI_USE_OPACITY MUI_USE_PAGES "
      "MUI_USE_RADIO MUI_USE_ROLLER MUI_USE_SCRIPTS MUI_USE_SCROLLBAR MUI_USE_SCROLLVIEW MUI_USE_SHADOW "
      "MUI_USE_SPINNER MUI_USE_STRINGS MUI_USE_TABVIEW MUI_USE_TEMPLATES MUI_USE_TEXTAREA MUI_USE_TEXTFIELD "
      "MUI_USE_TIMERS MUI_USE_TOOLTIP MUI_USE_TOUCH_EXTRAS", 0, 20428, 496 },
    { "Standard", "Most products: scripts with whole numbers, pages, and the common widgets",
      "MUI_USE_ARC MUI_USE_CHART MUI_USE_FLICK MUI_USE_FLOAT MUI_USE_IMG_NINE MUI_USE_IMG_SCALE MUI_USE_KEYBOARD "
      "MUI_USE_ROLLER MUI_USE_SCROLLBAR MUI_USE_SHADOW MUI_USE_SPINNER MUI_USE_TEXTAREA MUI_USE_TOOLTIP", 1, 53740, 2336 },
    { "Full", "Every widget and feature", "", 1, 75516, 2352 },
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

/* The memory profiles, the default first: the modes that `mui_rt.h` sets for each,
 * 0 for `MUI_RT_MEM_STATIC` and 1 for `MUI_RT_MEM_ALLOC`. A test checks them. */
static const mui_rt_target_mem_profile_t g_mem_profiles[] = {
    { "Standard", "MUI_RT_MEM_STANDARD",
      "A board with a heap: screens and image rows take what they need from it, and the display, storage, and "
      "script blocks are fixed",
      1, 1, 0, 0, 0 },
    { "Constrained", "MUI_RT_MEM_CONSTRAINED",
      "A small board with no heap: every block is placed when you build, and the firmware links no allocator",
      0, 0, 0, 0, 0 },
    { "Dynamic", "MUI_RT_MEM_DYNAMIC",
      "A large board, or a PC: every block comes from your allocator, sized as the product runs",
      1, 1, 1, 1, 1 },
};

const mui_rt_target_mem_profile_t *mui_rt_target_mem_profiles(unsigned *count)
{
    *count = (unsigned)(sizeof g_mem_profiles / sizeof g_mem_profiles[0]);
    return g_mem_profiles;
}

const mui_rt_target_preset_t *mui_rt_target_presets(unsigned *count)
{
    *count = (unsigned)(sizeof g_presets / sizeof g_presets[0]);
    return g_presets;
}

const mui_rt_target_limit_t *mui_rt_target_limits(unsigned *count)
{
    *count = (unsigned)(sizeof g_limits / sizeof g_limits[0]);
    return g_limits;
}
