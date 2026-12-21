/* SPDX-License-Identifier: Apache-2.0 */
/* Made by tools/gen_features.py from its table: change the table, not this file. */
/* The built-in tags. One whose widget is off is NULL. */
#include "mui_rt_internal.h"

const mui_rt_tag_t *const mui_rt_tags[MUI_RT_TAG_COUNT] = {
    [MUI_RT_TAG_MUI] = &mui_rt_tag_mui,
#if MUI_USE_LABEL
    [MUI_RT_TAG_LABEL] = &mui_rt_tag_label,
#endif
#if MUI_USE_BUTTON
    [MUI_RT_TAG_BUTTON] = &mui_rt_tag_button,
#endif
#if MUI_USE_IMAGE
    [MUI_RT_TAG_IMAGE] = &mui_rt_tag_image,
#endif
#if MUI_USE_PANEL
    [MUI_RT_TAG_PANEL] = &mui_rt_tag_panel,
#endif
#if MUI_USE_SEPARATOR
    [MUI_RT_TAG_SEPARATOR] = &mui_rt_tag_separator,
#endif
#if MUI_USE_PROGRESS
    [MUI_RT_TAG_PROGRESS] = &mui_rt_tag_progress,
#endif
#if MUI_USE_SLIDER
    [MUI_RT_TAG_SLIDER] = &mui_rt_tag_slider,
#endif
#if MUI_USE_TOGGLE
    [MUI_RT_TAG_TOGGLE] = &mui_rt_tag_toggle,
#endif
#if MUI_USE_CHECKBOX
    [MUI_RT_TAG_CHECKBOX] = &mui_rt_tag_checkbox,
#endif
#if MUI_USE_RADIO
    [MUI_RT_TAG_RADIO] = &mui_rt_tag_radio,
#endif
#if MUI_USE_TEXTFIELD
    [MUI_RT_TAG_TEXTFIELD] = &mui_rt_tag_textfield,
#endif
#if MUI_USE_TEXTAREA
    [MUI_RT_TAG_TEXTAREA] = &mui_rt_tag_textarea,
#endif
#if MUI_USE_KEYBOARD
    [MUI_RT_TAG_KEYBOARD] = &mui_rt_tag_keyboard,
#endif
#if MUI_USE_LISTBOX
    [MUI_RT_TAG_LISTBOX] = &mui_rt_tag_listbox,
#endif
#if MUI_USE_COMBOBOX
    [MUI_RT_TAG_COMBOBOX] = &mui_rt_tag_combobox,
#endif
#if MUI_USE_ROLLER
    [MUI_RT_TAG_ROLLER] = &mui_rt_tag_roller,
#endif
#if MUI_USE_SCROLLVIEW
    [MUI_RT_TAG_SCROLLVIEW] = &mui_rt_tag_scrollview,
#endif
#if MUI_USE_SCROLLBAR
    [MUI_RT_TAG_SCROLLBAR] = &mui_rt_tag_scrollbar,
#endif
#if MUI_USE_GRID
    [MUI_RT_TAG_GRID] = &mui_rt_tag_grid,
#endif
#if MUI_USE_FLEX
    [MUI_RT_TAG_ROW] = &mui_rt_tag_row,
    [MUI_RT_TAG_COLUMN] = &mui_rt_tag_column,
#endif
#if MUI_USE_TABVIEW
    [MUI_RT_TAG_TABVIEW] = &mui_rt_tag_tabview,
    [MUI_RT_TAG_TAB] = &mui_rt_tag_tab,
#endif
#if MUI_USE_DIALOG
    [MUI_RT_TAG_DIALOG] = &mui_rt_tag_dialog,
#endif
#if MUI_USE_TOOLTIP
    [MUI_RT_TAG_TOOLTIP] = &mui_rt_tag_tooltip,
#endif
#if MUI_USE_ARC
    [MUI_RT_TAG_ARC] = &mui_rt_tag_arc,
#endif
#if MUI_USE_SPINNER
    [MUI_RT_TAG_SPINNER] = &mui_rt_tag_spinner,
#endif
#if MUI_USE_CHART
    [MUI_RT_TAG_CHART] = &mui_rt_tag_chart,
#endif
};
