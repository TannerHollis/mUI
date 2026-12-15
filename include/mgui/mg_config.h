/* Compile-time configuration. Override any value with -D, or point
 * MG_CONFIG_FILE at your own header. */
#ifndef MG_CONFIG_H
#define MG_CONFIG_H

#ifdef MG_CONFIG_FILE
#include MG_CONFIG_FILE
#endif

/* Pixel formats (one per build) */
#define MG_FMT_MONO1    1   /* 1 bpp, MSB = leftmost, 1 = light */
#define MG_FMT_GRAY4    2   /* 4 bpp, high nibble = leftmost    */
#define MG_FMT_GRAY8    3
#define MG_FMT_RGB565   4
#define MG_FMT_RGB888   5   /* byte order R,G,B                 */
#define MG_FMT_ARGB8888 6   /* uint32_t 0xAARRGGBB              */

#ifndef MG_CFG_FORMAT
#define MG_CFG_FORMAT MG_FMT_RGB565
#endif

/* RGB565 only: swap the two bytes (common for SPI panels) */
#ifndef MG_CFG_RGB565_SWAP
#define MG_CFG_RGB565_SWAP 0
#endif

/* Use stdlib malloc/free until mg_set_allocator() is called */
#ifndef MG_CFG_STDLIB_ALLOC
#define MG_CFG_STDLIB_ALLOC 1
#endif

#ifndef MG_CFG_DIRTY_MAX
#define MG_CFG_DIRTY_MAX 4      /* tracked invalid rectangles      */
#endif
#ifndef MG_CFG_GRID_MAX
#define MG_CFG_GRID_MAX 8       /* max rows or columns in a grid   */
#endif

/* Widgets: set to 0 to leave one out of the build */
#ifndef MG_USE_LABEL
#define MG_USE_LABEL 1
#endif
#ifndef MG_USE_BUTTON
#define MG_USE_BUTTON 1                           
#endif
#ifndef MG_USE_IMAGE
#define MG_USE_IMAGE 1
#endif
#ifndef MG_USE_PANEL
#define MG_USE_PANEL 1
#endif
#ifndef MG_USE_SEPARATOR
#define MG_USE_SEPARATOR 1
#endif
#ifndef MG_USE_PROGRESS
#define MG_USE_PROGRESS 1
#endif
#ifndef MG_USE_SLIDER
#define MG_USE_SLIDER 1
#endif
#ifndef MG_USE_TOGGLE
#define MG_USE_TOGGLE 1
#endif
#ifndef MG_USE_CHECKBOX
#define MG_USE_CHECKBOX 1
#endif
#ifndef MG_USE_RADIO
#define MG_USE_RADIO 1
#endif
#ifndef MG_USE_TEXTFIELD
#define MG_USE_TEXTFIELD 1
#endif
#ifndef MG_USE_LISTBOX
#define MG_USE_LISTBOX 1
#endif
#ifndef MG_USE_COMBOBOX
#define MG_USE_COMBOBOX 1       /* needs LISTBOX */
#endif
#ifndef MG_USE_SCROLLBAR
#define MG_USE_SCROLLBAR 1
#endif
#ifndef MG_USE_TOOLTIP
#define MG_USE_TOOLTIP 1
#endif
#ifndef MG_USE_GRID
#define MG_USE_GRID 1
#endif
#ifndef MG_USE_SCROLLVIEW
#define MG_USE_SCROLLVIEW 1
#endif

#endif
