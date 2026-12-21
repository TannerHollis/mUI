/* SPDX-License-Identifier: Apache-2.0 */
/* Compile-time configuration.
 *
 * Override any value with -D on the compiler command line, or set
 * MUI_CONFIG_FILE to the name of your own header. The library includes that
 * header before it applies the defaults below. */
#ifndef MUI_CONFIG_H
#define MUI_CONFIG_H

#ifdef MUI_CONFIG_FILE
#include MUI_CONFIG_FILE
#endif

/* Pixel formats. Each build uses one. */
#define MUI_FMT_MONO1   1   /* 1 bpp. The most significant bit is the leftmost pixel, and 1 is light. */
#define MUI_FMT_GRAY4   2   /* 4 bpp. The high nibble is the leftmost pixel. */
#define MUI_FMT_GRAY8   3   /* 8 bpp. */
#define MUI_FMT_RGB565  4   /* 16 bpp. */
#define MUI_FMT_RGB888  5   /* 24 bpp, byte order R, G, B. */
#define MUI_FMT_ARGB8888 6  /* 32 bpp, as a uint32_t 0xAARRGGBB. */

#ifndef MUI_CFG_FORMAT
#define MUI_CFG_FORMAT MUI_FMT_RGB565
#endif

/* RGB565 only: set to 1 to swap the two bytes of each pixel, as many SPI
 * panels need. */
#ifndef MUI_CFG_RGB565_SWAP
#define MUI_CFG_RGB565_SWAP 0
#endif

/* Where memory comes from. 0, the default, links no malloc(): without the runtime,
 * give your own allocator with mui_set_allocator() before mui_init(). Set to 1
 * to use the standard malloc and free until you call it, as a program on a PC
 * usually does. With the runtime, a feature set to MUI_RT_MEM_ALLOC
 * uses malloc() when this is 1 and you give no heap. */
#ifndef MUI_CFG_STDLIB_ALLOC
#define MUI_CFG_STDLIB_ALLOC 0
#endif

/* The number of changed rectangles that the library tracks. It merges
 * rectangles when it runs out. */
#ifndef MUI_CFG_DIRTY_MAX
#define MUI_CFG_DIRTY_MAX 4
#endif

/* The largest number of rows or columns in a grid. */
#ifndef MUI_CFG_GRID_MAX
#define MUI_CFG_GRID_MAX 8
#endif

/* Image and font features. Set a value to 0 to leave a decoder out of the
 * build. An asset that needs a decoder you left out isn't drawn. Fonts and
 * mask images (a1, a2, a4, a8) are always available. */
#ifndef MUI_CFG_IMG_ARGB
#define MUI_CFG_IMG_ARGB 1      /* 32-bit ARGB images. */
#endif
#ifndef MUI_CFG_IMG_PALETTE
#define MUI_CFG_IMG_PALETTE 1   /* 1-, 2-, 4-, and 8-bit indexed images. */
#endif
#ifndef MUI_CFG_IMG_ALPHA
#define MUI_CFG_IMG_ALPHA 1     /* Native pixels with an 8-bit alpha plane. */
#endif
#ifndef MUI_CFG_IMG_RLE
#define MUI_CFG_IMG_RLE 1       /* Run-length compressed images. */
#endif
/* Set to 1 to draw an image at a whole-number scale (`mui_draw_image_scaled()`).
 * It needs a temporary row buffer from `mui_malloc()`. */
#ifndef MUI_CFG_IMG_SCALE
#define MUI_CFG_IMG_SCALE 1
#endif
/* Set to 1 for part, tiled and nine-slice drawing of images. */
#ifndef MUI_CFG_IMG_NINE
#define MUI_CFG_IMG_NINE 1
#endif
/* Set to 1 so that images draw with the `work` buffer of `mui_display_t`, if
 * you give one, in place of the allocator. 0 saves about 240 bytes of flash
 * and 12 bytes of RAM. Video output always uses its work buffer. */
#ifndef MUI_CFG_IMG_WORK
#define MUI_CFG_IMG_WORK 1
#endif
#ifndef MUI_CFG_FONT_KERNING
#define MUI_CFG_FONT_KERNING 1  /* Kerning pairs in fonts. */
#endif

/* The most glyph ranges that the library reads from a font. A font with more
 * ranges still works, but the extra ranges are ignored. */
#ifndef MUI_CFG_FONT_RANGES_MAX
#define MUI_CFG_FONT_RANGES_MAX 4
#endif

/* Set to 1 to draw an outline around the focused widget, and a double outline
 * while an encoder adjusts it. The outline is visible in every pixel format.
 * Set it to 0 for touch-only products. */
#ifndef MUI_CFG_FOCUS_OUTLINE
#define MUI_CFG_FOCUS_OUTLINE 1
#endif

/* Font cache. Fonts in external storage cost many small reads, so the library
 * can keep font headers, glyph descriptors, and recent glyph bitmaps in RAM.
 * Set MUI_CFG_FONT_CACHE to 0 to leave the cache out. When it is on, you give
 * the library a RAM buffer with mui_font_cache_init(). Fonts in addressable
 * memory never use the cache. */
#ifndef MUI_CFG_FONT_CACHE
#define MUI_CFG_FONT_CACHE 1
#endif

/* The number of external fonts whose headers the cache remembers. */
#ifndef MUI_CFG_FONT_CACHE_FONTS
#define MUI_CFG_FONT_CACHE_FONTS 2
#endif

/* Shape and style features. Each one adds code and, for some, a few bytes of
 * RAM for each object, so turn off the ones that your product doesn't use. */

/* Set to 1 to anti-alias the edges of rounded shapes and arcs. A 1-bit display
 * never uses it. */
#ifndef MUI_CFG_AA
#define MUI_CFG_AA 1
#endif

/* Set to 1 for `mui_draw_border()` and the border in a style. */
#ifndef MUI_CFG_BORDER
#define MUI_CFG_BORDER 1
#endif

/* Set to 1 for `mui_draw_gradient()` and the gradient in a style. */
#ifndef MUI_CFG_GRADIENT
#define MUI_CFG_GRADIENT 1
#endif

/* Set to 1 for `mui_draw_shadow()` and the shadow in a style. Soft shadows
 * need `MUI_CFG_AA` and `MUI_CFG_BORDER` to look smooth. */
#ifndef MUI_CFG_SHADOW
#define MUI_CFG_SHADOW 1
#endif

/* Set to 1 for opacity: `mui_set_draw_alpha()` and `mui_obj_set_opacity()`.
 * Every drawing operation then blends with a global alpha, and objects cost
 * one more byte of RAM each. A hook in `mui_gfx_ops_t` is skipped while the
 * alpha is below 255, except for fills. */
#ifndef MUI_CFG_OPACITY
#define MUI_CFG_OPACITY 1
#endif

/* Set to 1 so that each object can have its own style with
 * `mui_obj_set_style()`. Each object costs one pointer of RAM. With 0, every
 * widget uses the global style. */
#ifndef MUI_CFG_OBJ_STYLE
#define MUI_CFG_OBJ_STYLE 1
#endif

/* Set to 1 to draw a light line on the top edge of a button and a dark line on
 * the bottom edge, and to move the text down by one pixel while it is pressed. */
#ifndef MUI_CFG_BUTTON_DEPTH
#define MUI_CFG_BUTTON_DEPTH 1
#endif

/* Set to 1 for a panel that draws nothing, so that it only groups, clips, and
 * lays out its children: `mui_panel_set_box()`. It costs one byte of RAM for
 * each panel, which alignment can round up to four. */
#ifndef MUI_CFG_PANEL_NONE
#define MUI_CFG_PANEL_NONE 1
#endif

/* Animation. Each part has its own switch. */

/* Set to 1 for the animator: `mui_anim_start()`, `mui_obj_animate()`, and the
 * easing curves. `MUI_CFG_ANIM_MAX` is how many animations can run at once, and
 * each one takes about 40 bytes of RAM. */
#ifndef MUI_CFG_ANIM
#define MUI_CFG_ANIM 1
#endif
#ifndef MUI_CFG_ANIM_MAX
#define MUI_CFG_ANIM_MAX 8
#endif

/* Set to 1 for the overshoot and bounce curves. The basic curves are always
 * there when `MUI_CFG_ANIM` is on. */
#ifndef MUI_CFG_EASING_EXTRA
#define MUI_CFG_EASING_EXTRA 1
#endif

/* Set to 1 to fade widget colors when the pointer enters, the focus moves, or a
 * press starts. It turns itself off when `MUI_CFG_ANIM` is 0, and it costs one
 * byte of RAM for each object. `MUI_CFG_STATE_ANIM_MS` is how long a fade takes,
 * in milliseconds. */
#ifndef MUI_CFG_STATE_ANIM
#define MUI_CFG_STATE_ANIM 1
#endif
#ifndef MUI_CFG_STATE_ANIM_MS
#define MUI_CFG_STATE_ANIM_MS 120
#endif

/* Set to 1 so that the scroll view and list box keep moving after a flick.
 * `MUI_CFG_KINETIC_DECAY_MS` is the time that the speed takes to fall by about
 * two thirds. It needs `mui_tick()`, and it costs 16 bytes of RAM for each
 * scroll view and list box. */
#ifndef MUI_CFG_KINETIC
#define MUI_CFG_KINETIC 1
#endif
#ifndef MUI_CFG_KINETIC_DECAY_MS
#define MUI_CFG_KINETIC_DECAY_MS 300
#endif

/* Set to 1 so that the content of a scroll view and a list box can go past its
 * ends and spring back. It needs `MUI_CFG_KINETIC`, and the content moves back
 * only if you call `mui_tick()`. `MUI_CFG_BOUNCE_MS` is the time in which the
 * distance falls by about two thirds. */
#ifndef MUI_CFG_BOUNCE
#define MUI_CFG_BOUNCE 1
#endif
#ifndef MUI_CFG_BOUNCE_MS
#define MUI_CFG_BOUNCE_MS 80
#endif
#if MUI_CFG_BOUNCE && !MUI_CFG_KINETIC
#undef MUI_CFG_BOUNCE
#define MUI_CFG_BOUNCE 0
#endif

/* Touch. Each part has its own switch. */

/* Set to 1 so that an object that only shows something, such as a label or an
 * image, doesn't block a touch on what is under it. It also adds
 * `mui_obj_set_touch()`. It costs one byte of RAM for each object, which usually
 * fits in the padding of the structure. */
#ifndef MUI_CFG_TOUCH_THROUGH
#define MUI_CFG_TOUCH_THROUGH 1
#endif

/* Set to 1 so that a click also goes to the parents of the object that was
 * clicked, and so that a tap on an object that takes no input is a click.
 * It adds `mui_event_source()` and `mui_event_stop()`. */
#ifndef MUI_CFG_CLICK_UP
#define MUI_CFG_CLICK_UP 1
#endif

/* Set to 1 so that a button, check box, radio button, toggle, or combo box stops
 * looking pressed while the finger is outside it. With 0, only the click is
 * canceled. */
#ifndef MUI_CFG_SLIDE_OFF
#define MUI_CFG_SLIDE_OFF 1
#endif

/* Gestures. Each one is a separate switch. */

/* Set to 1 to send `MUI_EV_LONG_PRESS` when a press stays in place for
 * `MUI_CFG_LONG_PRESS_MS`. The release after a long press isn't a click. It
 * needs `mui_tick()`. */
#ifndef MUI_CFG_LONG_PRESS
#define MUI_CFG_LONG_PRESS 1
#endif
#ifndef MUI_CFG_LONG_PRESS_MS
#define MUI_CFG_LONG_PRESS_MS 500
#endif
/* How far, in pixels, a press can move and still count as staying in place. */
#ifndef MUI_CFG_TOUCH_SLOP
#define MUI_CFG_TOUCH_SLOP 10
#endif

/* Set to 1 to send `MUI_EV_SWIPE` when a press ends after a quick move of at
 * least `MUI_CFG_SWIPE_MIN` pixels at `MUI_CFG_SWIPE_SPEED` pixels per second or
 * more. The speed needs the clock that `mui_tick()` keeps. */
#ifndef MUI_CFG_SWIPE
#define MUI_CFG_SWIPE 1
#endif
#ifndef MUI_CFG_SWIPE_MIN
#define MUI_CFG_SWIPE_MIN 30
#endif
#ifndef MUI_CFG_SWIPE_SPEED
#define MUI_CFG_SWIPE_SPEED 250
#endif

/* Set to 1 for a second touch point and the pinch gesture
 * (`mui_input_pointer2()`). */
#ifndef MUI_CFG_MULTITOUCH
#define MUI_CFG_MULTITOUCH 1
#endif

#if MUI_CFG_STATE_ANIM && !MUI_CFG_ANIM        /* state fades need the animator */
#undef MUI_CFG_STATE_ANIM
#define MUI_CFG_STATE_ANIM 0
#endif

/* Flex layout. `MUI_USE_FLEX` is the widget switch, like the other widgets. */
#ifndef MUI_USE_FLEX
#define MUI_USE_FLEX 1
#endif

/* Set to 1 so that a flex container can wrap its children onto more lines. */
#ifndef MUI_CFG_FLEX_WRAP
#define MUI_CFG_FLEX_WRAP 1
#endif

/* Set to 1 so that a flex container can size itself to its children. */
#ifndef MUI_CFG_FLEX_AUTOSIZE
#define MUI_CFG_FLEX_AUTOSIZE 1
#endif

/* Video output. */

/* Set to 1 for `mui_scan_lines()`, which draws whole lines at the moment that
 * your video code needs them, so that the product needs no framebuffer. Use it
 * for a signal that can't wait, such as VGA, DVI, or a bare RGB panel. It also
 * makes one-line fills faster, which costs some flash. */
#ifndef MUI_CFG_SCAN
#define MUI_CFG_SCAN 0
#endif
/* How many run-length compressed images can share a line before the lines get
 * slow. The library remembers where it stopped in each one, which takes about 80
 * bytes of RAM for each image. */
#ifndef MUI_CFG_SCAN_RLE
#define MUI_CFG_SCAN_RLE 2
#endif
/* Band drawing remembers where it stopped in each compressed image, as scanout
 * does, so the next band doesn't decode the image again from its top. It keeps
 * `MUI_CFG_SCAN_RLE` stops. 0 saves about 200 bytes of flash and the stops' RAM. */
#ifndef MUI_CFG_RLE_STOPS
#define MUI_CFG_RLE_STOPS 1
#endif
/* `MUI_CFG_SCAN_BARRIER()` is a full memory barrier. GCC and Clang need no
 * setting. For another compiler, define it as the intrinsic, such as `__DMB()`. */

/* Text. */

/* Set to 1 for letter spacing and line spacing: the `letter_spacing` and
 * `line_spacing` fields of a style, and `mui_label_set_spacing()`. */
#ifndef MUI_CFG_TEXT_SPACING
#define MUI_CFG_TEXT_SPACING 1
#endif

/* Widgets. Set a value to 0 to leave that widget out of the build. With
 * `-ffunction-sections` and `--gc-sections`, the linker also drops a widget that
 * your program never creates. */
#ifndef MUI_USE_LABEL
#define MUI_USE_LABEL 1
#endif
#ifndef MUI_USE_BUTTON
#define MUI_USE_BUTTON 1
#endif
#ifndef MUI_USE_IMAGE
#define MUI_USE_IMAGE 1
#endif
#ifndef MUI_USE_PANEL
#define MUI_USE_PANEL 1
#endif
#ifndef MUI_USE_SEPARATOR
#define MUI_USE_SEPARATOR 1
#endif
#ifndef MUI_USE_PROGRESS
#define MUI_USE_PROGRESS 1
#endif
#ifndef MUI_USE_SLIDER
#define MUI_USE_SLIDER 1
#endif
#ifndef MUI_USE_TOGGLE
#define MUI_USE_TOGGLE 1
#endif
#ifndef MUI_USE_CHECKBOX
#define MUI_USE_CHECKBOX 1
#endif
#ifndef MUI_USE_RADIO
#define MUI_USE_RADIO 1
#endif
#ifndef MUI_USE_TEXTFIELD
#define MUI_USE_TEXTFIELD 1
#endif
#ifndef MUI_USE_LISTBOX
#define MUI_USE_LISTBOX 1
#endif
#ifndef MUI_USE_COMBOBOX
#define MUI_USE_COMBOBOX 1      /* Needs MUI_USE_LISTBOX. */
#endif
#ifndef MUI_USE_SCROLLBAR
#define MUI_USE_SCROLLBAR 1
#endif
#ifndef MUI_USE_TOOLTIP
#define MUI_USE_TOOLTIP 1
#endif
#ifndef MUI_USE_GRID
#define MUI_USE_GRID 1
#endif
#ifndef MUI_USE_TEXTAREA
#define MUI_USE_TEXTAREA 1
#endif
/* The most data series that one chart can hold. Each series is a line or a set
 * of bars. */
#ifndef MUI_CFG_CHART_SERIES_MAX
#define MUI_CFG_CHART_SERIES_MAX 3
#endif
#ifndef MUI_USE_ARC
#define MUI_USE_ARC 1
#endif
#ifndef MUI_USE_SPINNER
#define MUI_USE_SPINNER 1
#endif
#ifndef MUI_USE_ROLLER
#define MUI_USE_ROLLER 1
#endif
#ifndef MUI_USE_CHART
#define MUI_USE_CHART 1
#endif
#ifndef MUI_USE_DIALOG
#define MUI_USE_DIALOG 1
#endif
#ifndef MUI_USE_TABVIEW
#define MUI_USE_TABVIEW 1
#endif
#ifndef MUI_USE_KEYBOARD
#define MUI_USE_KEYBOARD 1
#endif
#ifndef MUI_USE_SCROLLVIEW
#define MUI_USE_SCROLLVIEW 1
#endif

/* The most tabs that one tab view can hold. */
#ifndef MUI_CFG_TABS_MAX
#define MUI_CFG_TABS_MAX 6
#endif

/* Some widgets are made of others. They turn themselves off without them. */
#if MUI_USE_DIALOG && !(MUI_USE_LABEL && MUI_USE_BUTTON)
#undef MUI_USE_DIALOG
#define MUI_USE_DIALOG 0
#endif
#if MUI_USE_TABVIEW && !MUI_USE_PANEL
#undef MUI_USE_TABVIEW
#define MUI_USE_TABVIEW 0
#endif

#endif
