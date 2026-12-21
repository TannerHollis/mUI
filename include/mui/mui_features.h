/* SPDX-License-Identifier: Apache-2.0 */
/* Made by tools/gen_features.py from its table: change the table, not this file. */
/* What is in your build. Each switch is 1 for in and 0 for out. Put your choices in
 * your own header, and give its name in `MUI_CONFIG_FILE`:
 *
 *   #define MUI_USE_CHART 0         leave one out, and keep the rest
 *
 * or list what you want:
 *
 *   #define MUI_USE_ALL 0
 *   #define MUI_USE_LABEL 1
 *   #define MUI_USE_COMBOBOX 1      this also turns on the list box
 *
 * A switch that you set to 1 turns on what it needs. A switch that you don't set
 * is on, unless `MUI_USE_ALL` is 0 or it needs one that is off. */
#ifndef MUI_FEATURES_H
#define MUI_FEATURES_H

/* ------------------------------------------- what your choices turn on */

#if defined MUI_USE_ASSETS && MUI_USE_ASSETS
#ifndef MUI_USE_SCRIPTS
#define MUI_USE_SCRIPTS 1
#elif !MUI_USE_SCRIPTS
#error "MUI_USE_ASSETS needs MUI_USE_SCRIPTS, which you set to 0"
#endif
#endif

#if defined MUI_USE_TEMPLATES && MUI_USE_TEMPLATES
#ifndef MUI_USE_SCRIPTS
#define MUI_USE_SCRIPTS 1
#elif !MUI_USE_SCRIPTS
#error "MUI_USE_TEMPLATES needs MUI_USE_SCRIPTS, which you set to 0"
#endif
#endif

#if defined MUI_USE_STRINGS && MUI_USE_STRINGS
#ifndef MUI_USE_SCRIPTS
#define MUI_USE_SCRIPTS 1
#elif !MUI_USE_SCRIPTS
#error "MUI_USE_STRINGS needs MUI_USE_SCRIPTS, which you set to 0"
#endif
#endif

#if defined MUI_USE_FLOAT && MUI_USE_FLOAT
#ifndef MUI_USE_SCRIPTS
#define MUI_USE_SCRIPTS 1
#elif !MUI_USE_SCRIPTS
#error "MUI_USE_FLOAT needs MUI_USE_SCRIPTS, which you set to 0"
#endif
#endif

#if defined MUI_USE_TIMERS && MUI_USE_TIMERS
#ifndef MUI_USE_SCRIPTS
#define MUI_USE_SCRIPTS 1
#elif !MUI_USE_SCRIPTS
#error "MUI_USE_TIMERS needs MUI_USE_SCRIPTS, which you set to 0"
#endif
#endif

#if defined MUI_USE_SCRIPTS && MUI_USE_SCRIPTS
#ifndef MUI_USE_PAGES
#define MUI_USE_PAGES 1
#elif !MUI_USE_PAGES
#error "MUI_USE_SCRIPTS needs MUI_USE_PAGES, which you set to 0"
#endif
#endif

#if defined MUI_USE_IMG_NINE && MUI_USE_IMG_NINE
#ifndef MUI_USE_IMAGE
#define MUI_USE_IMAGE 1
#elif !MUI_USE_IMAGE
#error "MUI_USE_IMG_NINE needs MUI_USE_IMAGE, which you set to 0"
#endif
#endif

#if defined MUI_USE_IMG_SCALE && MUI_USE_IMG_SCALE
#ifndef MUI_USE_IMAGE
#define MUI_USE_IMAGE 1
#elif !MUI_USE_IMAGE
#error "MUI_USE_IMG_SCALE needs MUI_USE_IMAGE, which you set to 0"
#endif
#endif

#if defined MUI_USE_IMG_RLE && MUI_USE_IMG_RLE
#ifndef MUI_USE_IMAGE
#define MUI_USE_IMAGE 1
#elif !MUI_USE_IMAGE
#error "MUI_USE_IMG_RLE needs MUI_USE_IMAGE, which you set to 0"
#endif
#endif

#if defined MUI_USE_IMG_FORMATS && MUI_USE_IMG_FORMATS
#ifndef MUI_USE_IMAGE
#define MUI_USE_IMAGE 1
#elif !MUI_USE_IMAGE
#error "MUI_USE_IMG_FORMATS needs MUI_USE_IMAGE, which you set to 0"
#endif
#endif

#if defined MUI_USE_SHADOW && MUI_USE_SHADOW
#ifndef MUI_USE_STYLES
#define MUI_USE_STYLES 1
#elif !MUI_USE_STYLES
#error "MUI_USE_SHADOW needs MUI_USE_STYLES, which you set to 0"
#endif
#endif

#if defined MUI_USE_DIALOG && MUI_USE_DIALOG
#ifndef MUI_USE_LABEL
#define MUI_USE_LABEL 1
#elif !MUI_USE_LABEL
#error "MUI_USE_DIALOG needs MUI_USE_LABEL, which you set to 0"
#endif
#ifndef MUI_USE_BUTTON
#define MUI_USE_BUTTON 1
#elif !MUI_USE_BUTTON
#error "MUI_USE_DIALOG needs MUI_USE_BUTTON, which you set to 0"
#endif
#endif

#if defined MUI_USE_TABVIEW && MUI_USE_TABVIEW
#ifndef MUI_USE_PANEL
#define MUI_USE_PANEL 1
#elif !MUI_USE_PANEL
#error "MUI_USE_TABVIEW needs MUI_USE_PANEL, which you set to 0"
#endif
#endif

#if defined MUI_USE_COMBOBOX && MUI_USE_COMBOBOX
#ifndef MUI_USE_LISTBOX
#define MUI_USE_LISTBOX 1
#elif !MUI_USE_LISTBOX
#error "MUI_USE_COMBOBOX needs MUI_USE_LISTBOX, which you set to 0"
#endif
#endif

/* ------------------------------------------------------- the rest */

/* The value of each switch that you don't set */
#ifndef MUI_USE_ALL
#define MUI_USE_ALL 1
#endif

/* Text */
#ifndef MUI_USE_LABEL
#define MUI_USE_LABEL MUI_USE_ALL
#endif

/* A button */
#ifndef MUI_USE_BUTTON
#define MUI_USE_BUTTON MUI_USE_ALL
#endif

/* An image */
#ifndef MUI_USE_IMAGE
#define MUI_USE_IMAGE MUI_USE_ALL
#endif

/* A box that holds other widgets */
#ifndef MUI_USE_PANEL
#define MUI_USE_PANEL MUI_USE_ALL
#endif

/* A line between widgets */
#ifndef MUI_USE_SEPARATOR
#define MUI_USE_SEPARATOR MUI_USE_ALL
#endif

/* A progress bar */
#ifndef MUI_USE_PROGRESS
#define MUI_USE_PROGRESS MUI_USE_ALL
#endif

/* A slider */
#ifndef MUI_USE_SLIDER
#define MUI_USE_SLIDER MUI_USE_ALL
#endif

/* An on/off switch */
#ifndef MUI_USE_TOGGLE
#define MUI_USE_TOGGLE MUI_USE_ALL
#endif

/* A check box */
#ifndef MUI_USE_CHECKBOX
#define MUI_USE_CHECKBOX MUI_USE_ALL
#endif

/* A radio button */
#ifndef MUI_USE_RADIO
#define MUI_USE_RADIO MUI_USE_ALL
#endif

/* One line of text that the user edits */
#ifndef MUI_USE_TEXTFIELD
#define MUI_USE_TEXTFIELD MUI_USE_ALL
#endif

/* Several lines of text that the user edits */
#ifndef MUI_USE_TEXTAREA
#define MUI_USE_TEXTAREA MUI_USE_ALL
#endif

/* An on-screen keyboard */
#ifndef MUI_USE_KEYBOARD
#define MUI_USE_KEYBOARD MUI_USE_ALL
#endif

/* A list that scrolls */
#ifndef MUI_USE_LISTBOX
#define MUI_USE_LISTBOX MUI_USE_ALL
#endif

/* A wheel of choices */
#ifndef MUI_USE_ROLLER
#define MUI_USE_ROLLER MUI_USE_ALL
#endif

/* A view that scrolls its content */
#ifndef MUI_USE_SCROLLVIEW
#define MUI_USE_SCROLLVIEW MUI_USE_ALL
#endif

/* A scroll bar */
#ifndef MUI_USE_SCROLLBAR
#define MUI_USE_SCROLLBAR MUI_USE_ALL
#endif

/* Rows and columns of widgets */
#ifndef MUI_USE_GRID
#define MUI_USE_GRID MUI_USE_ALL
#endif

/* A row or a column that places its widgets */
#ifndef MUI_USE_FLEX
#define MUI_USE_FLEX MUI_USE_ALL
#endif

/* A hint next to a widget */
#ifndef MUI_USE_TOOLTIP
#define MUI_USE_TOOLTIP MUI_USE_ALL
#endif

/* A round gauge or dial */
#ifndef MUI_USE_ARC
#define MUI_USE_ARC MUI_USE_ALL
#endif

/* A turning busy mark */
#ifndef MUI_USE_SPINNER
#define MUI_USE_SPINNER MUI_USE_ALL
#endif

/* A chart of lines or bars */
#ifndef MUI_USE_CHART
#define MUI_USE_CHART MUI_USE_ALL
#endif

/* A style for each object, borders, gradients, text spacing, `class`, and themes */
#ifndef MUI_USE_STYLES
#define MUI_USE_STYLES MUI_USE_ALL
#endif

/* Widgets that let what is behind them show: `opacity` */
#ifndef MUI_USE_OPACITY
#define MUI_USE_OPACITY MUI_USE_ALL
#endif

/* Smooth edges on rounded shapes and arcs */
#ifndef MUI_USE_AA
#define MUI_USE_AA MUI_USE_ALL
#endif

/* Animations, `animate()` in scripts, and fades between a widget's states */
#ifndef MUI_USE_ANIM
#define MUI_USE_ANIM MUI_USE_ALL
#endif

/* Lists and views that keep moving after a flick, and bounce at their ends */
#ifndef MUI_USE_FLICK
#define MUI_USE_FLICK MUI_USE_ALL
#endif

/* Long press and swipe */
#ifndef MUI_USE_GESTURES
#define MUI_USE_GESTURES MUI_USE_ALL
#endif

/* A second finger, and pinch */
#ifndef MUI_USE_MULTITOUCH
#define MUI_USE_MULTITOUCH MUI_USE_ALL
#endif

/* Touches that pass labels, clicks that reach the parents, and `touch="pass"` */
#ifndef MUI_USE_TOUCH_EXTRAS
#define MUI_USE_TOUCH_EXTRAS MUI_USE_ALL
#endif

/* A cache for fonts in external storage */
#ifndef MUI_USE_FONT_CACHE
#define MUI_USE_FONT_CACHE MUI_USE_ALL
#endif

/* Whole lines on request, for VGA, DVI, and bare RGB panels. It is off unless you turn it on. */
#ifndef MUI_USE_SCAN
#define MUI_USE_SCAN 0
#endif

/* Screens from a bundle, `goto`, `back`, and `mui_rt_navigate()` */
#ifndef MUI_USE_PAGES
#define MUI_USE_PAGES MUI_USE_ALL
#endif

/* A list that drops down */
#ifndef MUI_USE_COMBOBOX
#if MUI_USE_ALL && MUI_USE_LISTBOX
#define MUI_USE_COMBOBOX 1
#else
#define MUI_USE_COMBOBOX 0
#endif
#endif

/* Pages with tabs */
#ifndef MUI_USE_TABVIEW
#if MUI_USE_ALL && MUI_USE_PANEL
#define MUI_USE_TABVIEW 1
#else
#define MUI_USE_TABVIEW 0
#endif
#endif

/* A message with buttons */
#ifndef MUI_USE_DIALOG
#if MUI_USE_ALL && MUI_USE_LABEL && MUI_USE_BUTTON
#define MUI_USE_DIALOG 1
#else
#define MUI_USE_DIALOG 0
#endif
#endif

/* Soft shadows: `shadow` */
#ifndef MUI_USE_SHADOW
#if MUI_USE_ALL && MUI_USE_STYLES
#define MUI_USE_SHADOW 1
#else
#define MUI_USE_SHADOW 0
#endif
#endif

/* 32-bit, palette, and transparent images */
#ifndef MUI_USE_IMG_FORMATS
#if MUI_USE_ALL && MUI_USE_IMAGE
#define MUI_USE_IMG_FORMATS 1
#else
#define MUI_USE_IMG_FORMATS 0
#endif
#endif

/* Run-length compressed images */
#ifndef MUI_USE_IMG_RLE
#if MUI_USE_ALL && MUI_USE_IMAGE
#define MUI_USE_IMG_RLE 1
#else
#define MUI_USE_IMG_RLE 0
#endif
#endif

/* Scaled images */
#ifndef MUI_USE_IMG_SCALE
#if MUI_USE_ALL && MUI_USE_IMAGE
#define MUI_USE_IMG_SCALE 1
#else
#define MUI_USE_IMG_SCALE 0
#endif
#endif

/* Nine-slice and tiled images */
#ifndef MUI_USE_IMG_NINE
#if MUI_USE_ALL && MUI_USE_IMAGE
#define MUI_USE_IMG_NINE 1
#else
#define MUI_USE_IMG_NINE 0
#endif
#endif

/* Scripts: `<script>` */
#ifndef MUI_USE_SCRIPTS
#if MUI_USE_ALL && MUI_USE_PAGES
#define MUI_USE_SCRIPTS 1
#else
#define MUI_USE_SCRIPTS 0
#endif
#endif

/* `after()`, `every()`, `cancel()` */
#ifndef MUI_USE_TIMERS
#if MUI_USE_ALL && MUI_USE_SCRIPTS
#define MUI_USE_TIMERS 1
#else
#define MUI_USE_TIMERS 0
#endif
#endif

/* The `float` type */
#ifndef MUI_USE_FLOAT
#if MUI_USE_ALL && MUI_USE_SCRIPTS
#define MUI_USE_FLOAT 1
#else
#define MUI_USE_FLOAT 0
#endif
#endif

/* `print`, `format`, `parse_int()`, and the string functions */
#ifndef MUI_USE_STRINGS
#if MUI_USE_ALL && MUI_USE_SCRIPTS
#define MUI_USE_STRINGS 1
#else
#define MUI_USE_STRINGS 0
#endif
#endif

/* `template()`, copies of a template, and their parts */
#ifndef MUI_USE_TEMPLATES
#if MUI_USE_ALL && MUI_USE_SCRIPTS
#define MUI_USE_TEMPLATES 1
#else
#define MUI_USE_TEMPLATES 0
#endif
#endif

/* `asset()` and the functions that read one */
#ifndef MUI_USE_ASSETS
#if MUI_USE_ALL && MUI_USE_SCRIPTS
#define MUI_USE_ASSETS 1
#else
#define MUI_USE_ASSETS 0
#endif
#endif

#endif
