/* SPDX-License-Identifier: Apache-2.0 */
/* Compile-time configuration: which features are in (`mui_features.h`), how the
 * display's pixels look, and the limits.
 *
 * Put your choices in a header of your own, and set MUI_CONFIG_FILE to its name,
 * such as -DMUI_CONFIG_FILE='"mui_conf.h"'. The library includes it before the
 * defaults below. A -D on the compiler's command line works too. */
#ifndef MUI_CONFIG_H
#define MUI_CONFIG_H

#ifdef MUI_CONFIG_FILE
#include MUI_CONFIG_FILE
#endif

#include "mui/mui_features.h"

/* ------------------------------------------------------------------ pixels */

/* Pixel formats. Each build uses one. */
#define MUI_FMT_MONO1   1   /* 1 bpp. The most significant bit is the leftmost pixel, and 1 is light. */
#define MUI_FMT_GRAY4   2   /* 4 bpp. The high nibble is the leftmost pixel. */
#define MUI_FMT_GRAY8   3   /* 8 bpp. */
#define MUI_FMT_RGB565  4   /* 16 bpp. */
#define MUI_FMT_RGB888  5   /* 24 bpp, byte order R, G, B. */
#define MUI_FMT_ARGB8888 6  /* 32 bpp, as a uint32_t 0xAARRGGBB. */

#ifndef MUI_FORMAT
#define MUI_FORMAT MUI_FMT_RGB565
#endif

/* RGB565 only: set to 1 to swap the two bytes of each pixel, as many SPI
 * panels need. */
#ifndef MUI_BYTE_SWAP
#define MUI_BYTE_SWAP 0
#endif

/* ------------------------------------------------------------------ limits */

/* Changed rectangles that the library tracks. It merges them when it runs out. */
#ifndef MUI_MAX_DIRTY
#define MUI_MAX_DIRTY 4
#endif

/* Rows, or columns, in one grid. */
#ifndef MUI_MAX_GRID
#define MUI_MAX_GRID 8
#endif

/* Tabs in one tab view. */
#ifndef MUI_MAX_TABS
#define MUI_MAX_TABS 6
#endif

/* Series in one chart. Each one is a line or a set of bars. */
#ifndef MUI_MAX_CHART_SERIES
#define MUI_MAX_CHART_SERIES 3
#endif

/* Animations that run at once. Each one takes about 40 bytes of RAM. */
#ifndef MUI_MAX_ANIMS
#define MUI_MAX_ANIMS 8
#endif

/* Glyph ranges that the library reads from a font. It ignores the others. */
#ifndef MUI_MAX_FONT_RANGES
#define MUI_MAX_FONT_RANGES 4
#endif

/* Fonts in external storage whose headers the font cache remembers. */
#ifndef MUI_MAX_CACHED_FONTS
#define MUI_MAX_CACHED_FONTS 2
#endif

/* Compressed images that can share a line before drawing gets slow. The library
 * remembers where it stopped in each one, which takes about 80 bytes of RAM. */
#ifndef MUI_MAX_RLE_STOPS
#define MUI_MAX_RLE_STOPS 2
#endif

#if MUI_MAX_DIRTY < 1 || MUI_MAX_GRID < 1 || MUI_MAX_TABS < 1 || MUI_MAX_CHART_SERIES < 1 || MUI_MAX_ANIMS < 1 || \
    MUI_MAX_FONT_RANGES < 1 || MUI_MAX_CACHED_FONTS < 1 || MUI_MAX_RLE_STOPS < 1
#error "Each MUI_MAX_ limit is at least 1. To leave a feature out, set its MUI_USE_ switch to 0"
#endif

/* ------------------------------------------------------- times and distances */

/* How long a widget's color takes to fade when its state changes, in milliseconds. */
#ifndef MUI_FADE_MS
#define MUI_FADE_MS 120
#endif

/* The time that the speed of a flick takes to fall by about two thirds. */
#ifndef MUI_FLICK_MS
#define MUI_FLICK_MS 300
#endif

/* The time that content past its end takes to come back by about two thirds. */
#ifndef MUI_BOUNCE_MS
#define MUI_BOUNCE_MS 80
#endif

/* How long a press stays in place to be a long press. */
#ifndef MUI_LONG_PRESS_MS
#define MUI_LONG_PRESS_MS 500
#endif

/* How far, in pixels, a press can move and still count as staying in place. */
#ifndef MUI_TOUCH_SLOP
#define MUI_TOUCH_SLOP 10
#endif

/* The least distance of a swipe, in pixels, and its least speed, in pixels per second. */
#ifndef MUI_SWIPE_MIN
#define MUI_SWIPE_MIN 30
#endif
#ifndef MUI_SWIPE_SPEED
#define MUI_SWIPE_SPEED 250
#endif

/* `MUI_SCAN_BARRIER()` is a full memory barrier, for `MUI_USE_SCAN`. GCC and Clang
 * need no setting. For another compiler, define it as the intrinsic, such as
 * `__DMB()`. */

#endif
