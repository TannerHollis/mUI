/* Compile-time configuration.
 *
 * Override any value with -D on the compiler command line, or set
 * MG_CONFIG_FILE to the name of your own header. The library includes that
 * header before it applies the defaults below. */
#ifndef MG_CONFIG_H
#define MG_CONFIG_H

#ifdef MG_CONFIG_FILE
#include MG_CONFIG_FILE
#endif

/* Pixel formats. Each build uses one. */
#define MG_FMT_MONO1    1   /* 1 bpp. The most significant bit is the leftmost pixel, and 1 is light. */
#define MG_FMT_GRAY4    2   /* 4 bpp. The high nibble is the leftmost pixel. */
#define MG_FMT_GRAY8    3   /* 8 bpp. */
#define MG_FMT_RGB565   4   /* 16 bpp. */
#define MG_FMT_RGB888   5   /* 24 bpp, byte order R, G, B. */
#define MG_FMT_ARGB8888 6   /* 32 bpp, as a uint32_t 0xAARRGGBB. */

#ifndef MG_CFG_FORMAT
#define MG_CFG_FORMAT MG_FMT_RGB565
#endif

/* RGB565 only: set to 1 to swap the two bytes of each pixel, as many SPI
 * panels need. */
#ifndef MG_CFG_RGB565_SWAP
#define MG_CFG_RGB565_SWAP 0
#endif

/* Set to 1 to use the standard malloc and free until you call
 * mg_set_allocator(). Set to 0 to leave the standard library out. */
#ifndef MG_CFG_STDLIB_ALLOC
#define MG_CFG_STDLIB_ALLOC 1
#endif

/* The number of changed rectangles that the library tracks. It merges
 * rectangles when it runs out. */
#ifndef MG_CFG_DIRTY_MAX
#define MG_CFG_DIRTY_MAX 4
#endif

/* The largest number of rows or columns in a grid. */
#ifndef MG_CFG_GRID_MAX
#define MG_CFG_GRID_MAX 8
#endif

/* Image and font features. Set a value to 0 to leave a decoder out of the
 * build. An asset that needs a decoder you left out isn't drawn. Fonts and
 * mask images (a1, a2, a4, a8) are always available. */
#ifndef MG_CFG_IMG_ARGB
#define MG_CFG_IMG_ARGB 1       /* 32-bit ARGB images. */
#endif
#ifndef MG_CFG_IMG_PALETTE
#define MG_CFG_IMG_PALETTE 1    /* 1-, 2-, 4-, and 8-bit indexed images. */
#endif
#ifndef MG_CFG_IMG_ALPHA
#define MG_CFG_IMG_ALPHA 1      /* Native pixels with an 8-bit alpha plane. */
#endif
#ifndef MG_CFG_IMG_RLE
#define MG_CFG_IMG_RLE 1        /* Run-length compressed images. */
#endif
/* Set to 1 to draw an image at a whole-number scale (`mg_draw_image_scaled()`).
 * It needs a temporary row buffer from `mg_malloc()`. */
#ifndef MG_CFG_IMG_SCALE
#define MG_CFG_IMG_SCALE 1
#endif
/* Set to 1 for part, tiled and nine-slice drawing of images. */
#ifndef MG_CFG_IMG_NINE
#define MG_CFG_IMG_NINE 1
#endif
#ifndef MG_CFG_FONT_KERNING
#define MG_CFG_FONT_KERNING 1   /* Kerning pairs in fonts. */
#endif

/* The most glyph ranges that the library reads from a font. A font with more
 * ranges still works, but the extra ranges are ignored. */
#ifndef MG_CFG_FONT_RANGES_MAX
#define MG_CFG_FONT_RANGES_MAX 4
#endif

/* Set to 1 to draw an outline around the focused widget, and a double outline
 * while an encoder adjusts it. The outline is visible in every pixel format.
 * Set it to 0 for touch-only products. */
#ifndef MG_CFG_FOCUS_OUTLINE
#define MG_CFG_FOCUS_OUTLINE 1
#endif

/* Font cache. Fonts in external storage cost many small reads, so the library
 * can keep font headers, glyph descriptors, and recent glyph bitmaps in RAM.
 * Set MG_CFG_FONT_CACHE to 0 to leave the cache out. When it is on, you give
 * the library a RAM buffer with mg_font_cache_init(). Fonts in addressable
 * memory never use the cache. */
#ifndef MG_CFG_FONT_CACHE
#define MG_CFG_FONT_CACHE 1
#endif

/* The number of external fonts whose headers the cache remembers. */
#ifndef MG_CFG_FONT_CACHE_FONTS
#define MG_CFG_FONT_CACHE_FONTS 2
#endif

/* Shape and style features. Each one adds code and, for some, a few bytes of
 * RAM for each object, so turn off the ones that your product doesn't use. */

/* Set to 1 to anti-alias the edges of rounded shapes and arcs. A 1-bit display
 * never uses it. */
#ifndef MG_CFG_AA
#define MG_CFG_AA 1
#endif

/* Set to 1 for `mg_draw_border()` and the border in a style. */
#ifndef MG_CFG_BORDER
#define MG_CFG_BORDER 1
#endif

/* Set to 1 for `mg_draw_gradient()` and the gradient in a style. */
#ifndef MG_CFG_GRADIENT
#define MG_CFG_GRADIENT 1
#endif

/* Set to 1 for `mg_draw_shadow()` and the shadow in a style. Soft shadows
 * need `MG_CFG_AA` and `MG_CFG_BORDER` to look smooth. */
#ifndef MG_CFG_SHADOW
#define MG_CFG_SHADOW 1
#endif

/* Set to 1 for opacity: `mg_set_draw_alpha()` and `mg_obj_set_opacity()`.
 * Every drawing operation then blends with a global alpha, and objects cost
 * one more byte of RAM each. A hook in `mg_gfx_ops_t` is skipped while the
 * alpha is below 255, except for fills. */
#ifndef MG_CFG_OPACITY
#define MG_CFG_OPACITY 1
#endif

/* Set to 1 so that each object can have its own style with
 * `mg_obj_set_style()`. Each object costs one pointer of RAM. With 0, every
 * widget uses the global style. */
#ifndef MG_CFG_OBJ_STYLE
#define MG_CFG_OBJ_STYLE 1
#endif

/* Set to 1 to draw a light line on the top edge of a button and a dark line on
 * the bottom edge, and to move the text down by one pixel while it is pressed. */
#ifndef MG_CFG_BUTTON_DEPTH
#define MG_CFG_BUTTON_DEPTH 1
#endif

/* Set to 1 for a panel that draws nothing, so that it only groups, clips, and
 * lays out its children: `mg_panel_set_box()`. It costs one byte of RAM for
 * each panel, which alignment can round up to four. */
#ifndef MG_CFG_PANEL_NONE
#define MG_CFG_PANEL_NONE 1
#endif

/* Animation. Each part has its own switch. */

/* Set to 1 for the animator: `mg_anim_start()`, `mg_obj_animate()`, and the
 * easing curves. `MG_CFG_ANIM_MAX` is how many animations can run at once, and
 * each one takes about 40 bytes of RAM. */
#ifndef MG_CFG_ANIM
#define MG_CFG_ANIM 1
#endif
#ifndef MG_CFG_ANIM_MAX
#define MG_CFG_ANIM_MAX 8
#endif

/* Set to 1 for the overshoot and bounce curves. The basic curves are always
 * there when `MG_CFG_ANIM` is on. */
#ifndef MG_CFG_EASING_EXTRA
#define MG_CFG_EASING_EXTRA 1
#endif

/* Set to 1 to fade widget colors when the pointer enters, the focus moves, or a
 * press starts. It turns itself off when `MG_CFG_ANIM` is 0, and it costs one
 * byte of RAM for each object. `MG_CFG_STATE_ANIM_MS` is how long a fade takes,
 * in milliseconds. */
#ifndef MG_CFG_STATE_ANIM
#define MG_CFG_STATE_ANIM 1
#endif
#ifndef MG_CFG_STATE_ANIM_MS
#define MG_CFG_STATE_ANIM_MS 120
#endif

/* Set to 1 so that the scroll view and list box keep moving after a flick.
 * `MG_CFG_KINETIC_DECAY_MS` is the time that the speed takes to fall by about
 * two thirds. It needs `mg_tick()`, and it costs 16 bytes of RAM for each
 * scroll view and list box. */
#ifndef MG_CFG_KINETIC
#define MG_CFG_KINETIC 1
#endif
#ifndef MG_CFG_KINETIC_DECAY_MS
#define MG_CFG_KINETIC_DECAY_MS 300
#endif

/* Gestures. Each one is a separate switch. */

/* Set to 1 to send `MG_EV_LONG_PRESS` when a press stays in place for
 * `MG_CFG_LONG_PRESS_MS`. The release after a long press isn't a click. It
 * needs `mg_tick()`. */
#ifndef MG_CFG_LONG_PRESS
#define MG_CFG_LONG_PRESS 1
#endif
#ifndef MG_CFG_LONG_PRESS_MS
#define MG_CFG_LONG_PRESS_MS 500
#endif
/* How far, in pixels, a press can move and still count as staying in place. */
#ifndef MG_CFG_TOUCH_SLOP
#define MG_CFG_TOUCH_SLOP 10
#endif

/* Set to 1 to send `MG_EV_SWIPE` when a press ends after a quick move of at
 * least `MG_CFG_SWIPE_MIN` pixels at `MG_CFG_SWIPE_SPEED` pixels per second or
 * more. The speed needs the clock that `mg_tick()` keeps. */
#ifndef MG_CFG_SWIPE
#define MG_CFG_SWIPE 1
#endif
#ifndef MG_CFG_SWIPE_MIN
#define MG_CFG_SWIPE_MIN 30
#endif
#ifndef MG_CFG_SWIPE_SPEED
#define MG_CFG_SWIPE_SPEED 250
#endif

/* Set to 1 for a second touch point and the pinch gesture
 * (`mg_input_pointer2()`). */
#ifndef MG_CFG_MULTITOUCH
#define MG_CFG_MULTITOUCH 1
#endif

#if MG_CFG_STATE_ANIM && !MG_CFG_ANIM          /* state fades need the animator */
#undef MG_CFG_STATE_ANIM
#define MG_CFG_STATE_ANIM 0
#endif

/* Flex layout. `MG_USE_FLEX` is the widget switch, like the other widgets. */
#ifndef MG_USE_FLEX
#define MG_USE_FLEX 1
#endif

/* Set to 1 so that a flex container can wrap its children onto more lines. */
#ifndef MG_CFG_FLEX_WRAP
#define MG_CFG_FLEX_WRAP 1
#endif

/* Set to 1 so that a flex container can size itself to its children. */
#ifndef MG_CFG_FLEX_AUTOSIZE
#define MG_CFG_FLEX_AUTOSIZE 1
#endif

/* Text. */

/* Set to 1 for letter spacing and line spacing: the `letter_spacing` and
 * `line_spacing` fields of a style, and `mg_label_set_spacing()`. */
#ifndef MG_CFG_TEXT_SPACING
#define MG_CFG_TEXT_SPACING 1
#endif

/* Widgets. Set a value to 0 to leave that widget out of the build. With
 * `-ffunction-sections` and `--gc-sections`, the linker also drops a widget that
 * your program never creates. */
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
#define MG_USE_COMBOBOX 1       /* Needs MG_USE_LISTBOX. */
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
#ifndef MG_USE_TEXTAREA
#define MG_USE_TEXTAREA 1
#endif
/* The most data series that one chart can hold. Each series is a line or a set
 * of bars. */
#ifndef MG_CFG_CHART_SERIES_MAX
#define MG_CFG_CHART_SERIES_MAX 3
#endif
#ifndef MG_USE_ARC
#define MG_USE_ARC 1
#endif
#ifndef MG_USE_SPINNER
#define MG_USE_SPINNER 1
#endif
#ifndef MG_USE_ROLLER
#define MG_USE_ROLLER 1
#endif
#ifndef MG_USE_CHART
#define MG_USE_CHART 1
#endif
#ifndef MG_USE_DIALOG
#define MG_USE_DIALOG 1
#endif
#ifndef MG_USE_TABVIEW
#define MG_USE_TABVIEW 1
#endif
#ifndef MG_USE_KEYBOARD
#define MG_USE_KEYBOARD 1
#endif
#ifndef MG_USE_SCROLLVIEW
#define MG_USE_SCROLLVIEW 1
#endif

/* The most tabs that one tab view can hold. */
#ifndef MG_CFG_TABS_MAX
#define MG_CFG_TABS_MAX 6
#endif

/* Some widgets are made of others. They turn themselves off without them. */
#if MG_USE_DIALOG && !(MG_USE_LABEL && MG_USE_BUTTON)
#undef MG_USE_DIALOG
#define MG_USE_DIALOG 0
#endif
#if MG_USE_TABVIEW && !MG_USE_PANEL
#undef MG_USE_TABVIEW
#define MG_USE_TABVIEW 0
#endif

#endif
