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

/* Widgets. Set a value to 0 to leave that widget out of the build. */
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
#ifndef MG_USE_SCROLLVIEW
#define MG_USE_SCROLLVIEW 1
#endif

#endif
