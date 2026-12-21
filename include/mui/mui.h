/* SPDX-License-Identifier: Apache-2.0 */
/* mUI: a small user interface library for microcontrollers.
 *
 * The library is written in C99, uses integer math only, and draws the screen
 * in horizontal bands, so it doesn't need a full framebuffer.
 *
 * Calling context: the library has one global instance, and it isn't
 * reentrant. Call every function from a single context, such as your main loop
 * or one RTOS task. The comments in this file call it the main context. Event
 * callbacks, the error handler, and widget class functions run in the main
 * context too, so they can call the library. Unless a comment says otherwise, a
 * function belongs to the main context and you must not call it from an
 * interrupt.
 *
 * The only exceptions are the four functions that report the end of a
 * transfer. They are interrupt-safe, and you can also call them from the main
 * context:
 *
 *   mui_display_flush_done(), mui_display_flush_failed(),
 *   mui_storage_read_done(),  mui_storage_read_failed()
 *
 * With `MUI_USE_SCAN`, a second context can draw. `mui_scan_t` has its rules.
 */
#ifndef MUI_H
#define MUI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mui_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- basic types */

/* A color as 0x00RRGGBB. The library converts it to the build's pixel format. */
typedef uint32_t mui_color_t;
#define MUI_RGB(r, g, b) (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))

typedef struct { int16_t x, y, w, h; } mui_rect_t;

#if MUI_FORMAT == MUI_FMT_MONO1
#define MUI_BPP 1
#elif MUI_FORMAT == MUI_FMT_GRAY4
#define MUI_BPP 4
#elif MUI_FORMAT == MUI_FMT_GRAY8
#define MUI_BPP 8
#elif MUI_FORMAT == MUI_FMT_RGB565
#define MUI_BPP 16
#elif MUI_FORMAT == MUI_FMT_RGB888
#define MUI_BPP 24
#elif MUI_FORMAT == MUI_FMT_ARGB8888
#define MUI_BPP 32
#else
#error "Unknown MUI_FORMAT"
#endif

/* Number of bytes in one row of `w` pixels. */
#define MUI_STRIDE(w) ((((uint32_t)(w) * MUI_BPP) + 7u) / 8u)

/* ------------------------------------------------------------ system services */

/* Errors that the library reports through the error handler. */
typedef enum {
    MUI_ERR_NO_MEMORY,          /* An allocation failed. */
    MUI_ERR_DISPLAY_TIMEOUT,    /* A display transfer didn't finish in time. */
    MUI_ERR_DISPLAY_FAILED,     /* The driver reported a failed display transfer. */
    MUI_ERR_STORAGE_TIMEOUT,    /* A storage read didn't finish in time. */
    MUI_ERR_STORAGE_FAILED,     /* The driver reported a failed storage read. */
    MUI_ERR_NO_HEAP             /* Something needs memory that you gave no buffer for, and there is no `alloc`. */
#if MUI_USE_SCAN
    , MUI_ERR_NOT_LOCKED        /* An object changed without `mui_scan_lock()`. */
#endif
} mui_error_t;

typedef void (*mui_error_cb_t)(mui_error_t error, void *user);

/* Sets the function that the library calls to report an error. The handler
 * runs in the context that called into the library, never in an interrupt.
 * After a display or storage error the library carries on. It doesn't redraw
 * the lost band, so call `mui_invalidate_all()` if you want to retry. Pass NULL
 * to remove the handler. */
void mui_set_error_handler(mui_error_cb_t handler, void *user);

/* Sets the millisecond counter that the library uses for timeouts. The counter
 * can wrap around. Call this before `mui_init()` if any driver sets
 * `timeout_ms`. */
void mui_set_clock(uint32_t (*now_ms)(void));

/* What an allocation is for. The allocator gets it, so it can take each kind
 * from a different place, such as images from external RAM. */
#define MUI_MEM_SCREEN 0            /* Widgets and their data. */
#define MUI_MEM_IMAGE 1             /* Rows that an image takes while it draws. */
#define MUI_MEM_DISPLAY 2           /* The band buffers. */
#define MUI_MEM_STORAGE 3           /* The storage buffer. */
#define MUI_MEM_SCRIPT 4            /* The runtime's variables and stack of the scripts. */

/* Sets the allocator, such as the heap of your RTOS. Both functions get the
 * kind of the memory (`MUI_MEM_*`) and `ctx`. Call this before `mui_init()`,
 * and don't change it while the library holds memory. Without an allocator,
 * the library has no memory and `mui_init()` fails, unless you build with
 * `MUI_CFG_STDLIB_ALLOC=1`, which uses `malloc` and `free`. A buffer that you
 * give, such as `mui_display_t.bands`, never reaches the allocator. */
void mui_set_allocator(void *(*alloc)(size_t n, uint8_t kind, void *ctx),
                       void (*release)(void *p, uint8_t kind, void *ctx), void *ctx);

/* Allocates zeroed memory of a kind (`MUI_MEM_*`). Returns NULL and reports
 * `MUI_ERR_NO_MEMORY` when the allocation fails. */
void *mui_malloc_as(uint8_t kind, size_t n);
/* Frees memory from `mui_malloc_as()`, with the same kind. NULL does nothing. */
void mui_free_as(uint8_t kind, void *p);
/* Allocates and frees memory of the kind `MUI_MEM_SCREEN`. */
#define mui_malloc(n) mui_malloc_as(MUI_MEM_SCREEN, (n))
#define mui_free(p) mui_free_as(MUI_MEM_SCREEN, (p))

/* ---------------------------------------------------- 2D operations and hooks */

typedef struct {
    uint8_t *pixels;            /* Pixels in the build's format. */
    uint32_t stride;            /* Bytes from one row to the next. */
    int16_t w, h;
} mui_surface_t;

/* Hooks for a 2D accelerator, such as DMA2D or a blitter.
 *
 * The library passes a rectangle that it already clipped to `dst`. A hook
 * returns true if it took the operation, even if the hardware is still
 * running, and false to let the software path do the work.
 *
 * If a hook returns before the hardware finishes, `wait()` must block until
 * the hardware is idle. The library calls `wait()` before the CPU touches
 * pixels, before it reuses a source buffer, and before it sends a buffer to
 * the display. Don't start a second operation in a hook while the first is
 * running unless your hardware queues them.
 *
 * A hook never sees an operation that covers fewer than `min_pixels` pixels.
 * Small operations cost more to start in hardware than to run on the CPU. */
typedef struct {
    bool (*fill)(void *ctx, const mui_surface_t *dst, const mui_rect_t *r, mui_color_t color, uint8_t alpha);
    /* Copies pixels that are already in the build's format. `src` points at
     * the first row, and `src_x` is the first pixel within that row. */
    bool (*copy)(void *ctx, const mui_surface_t *dst, const mui_rect_t *r,
                 const uint8_t *src, uint32_t src_stride, int16_t src_x);
    /* Paints `color` through a 1-, 2-, 4-, or 8-bit coverage mask, as used for
     * text and icons. */
    bool (*blend_mask)(void *ctx, const mui_surface_t *dst, const mui_rect_t *r,
                       const uint8_t *src, uint32_t src_stride, int16_t src_x,
                       uint8_t mask_bpp, mui_color_t color);
    /* Blends ARGB8888 pixels (bytes B, G, R, A) over `dst`. */
    bool (*blend_argb)(void *ctx, const mui_surface_t *dst, const mui_rect_t *r,
                       const uint8_t *src, uint32_t src_stride, int16_t src_x);
    void (*wait)(void *ctx);
    void *ctx;
    uint16_t min_pixels;        /* 0 sends every operation to the hooks. */
} mui_gfx_ops_t;

/* Installs the hooks. Pass NULL to use software only. */
void mui_set_gfx_ops(const mui_gfx_ops_t *ops);

/* The functions below also work on your own buffers. Each one clips to `dst`.
 *
 * `mui_2d_copy()` is safe when the source and destination overlap in one
 * buffer, in every pixel format. A hook that can't handle overlap returns
 * false. */
void mui_2d_fill(const mui_surface_t *dst, mui_rect_t r, mui_color_t color, uint8_t alpha);
void mui_2d_copy(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t src_stride, int16_t src_x);
void mui_2d_blend_mask(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t src_stride,
                       int16_t src_x, uint8_t mask_bpp, mui_color_t color);
void mui_2d_blend_argb(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t src_stride, int16_t src_x);

/* Waits until the accelerator finishes. The library calls this for you. */
void mui_2d_sync(void);

/* ------------------------------------------------- storage (asset streaming) */

/* Describes external storage that the CPU can't address directly, such as SPI
 * flash or an SD card. */
typedef struct {
    /* Starts reading `len` bytes at `addr` into `dst` and returns at once.
     * Call `mui_storage_read_done()` when the read completes, usually from the
     * DMA interrupt. It's also fine to call it from inside `read_async`. */
    void (*read_async)(void *ctx, uint32_t addr, void *dst, uint32_t len);
    /* Optional. The library calls this while it waits, so you can sleep. */
    void (*idle)(void *ctx);
    /* Optional. The library calls this after a timeout, so you can cancel the
     * transfer. After `abort` returns, the transfer must not call
     * `mui_storage_read_done()` any more. */
    void (*abort)(void *ctx);
    void *ctx;
    uint32_t timeout_ms;        /* 0 waits forever. Needs `mui_set_clock()`. */
} mui_storage_t;

/* Installs the driver with a streaming buffer of `buf_size` bytes. Give `buf`
 * to place the buffer yourself, or NULL to allocate it. The library splits it
 * into two halves, so it can read one half while it draws from the other.
 * Returns false if the parameters are invalid or memory runs out. */
bool mui_storage_init(const mui_storage_t *drv, void *buf, uint32_t buf_size);

/* Tells the library that the current read finished. Interrupt-safe. */
void mui_storage_read_done(void);

/* Tells the library that the current read failed. The library fills the
 * destination with zeros and reports `MUI_ERR_STORAGE_FAILED`. Interrupt-safe. */
void mui_storage_read_failed(void);

/* An asset is either in memory that the CPU can address (`mem`), or in
 * storage (`addr`). */
typedef struct {
    const uint8_t *mem;
    uint32_t addr;
} mui_asset_t;

#define MUI_ASSET_MEM(p) { (p), 0u }
#define MUI_ASSET_EXT(a) { NULL, (a) }

/* Image types that `mui_bake` produces. */
#define MUI_IMG_NATIVE  0       /* Pixels in the build's format. */
#define MUI_IMG_A1      1       /* Coverage masks, tinted when drawn. */
#define MUI_IMG_A2      2
#define MUI_IMG_A4      4
#define MUI_IMG_A8      8
#define MUI_IMG_ARGB    32      /* 32-bit ARGB. */
#define MUI_IMG_NATIVE_A 33     /* Native pixels plus an 8-bit alpha plane. */
#define MUI_IMG_P1      0x41    /* Indexed colors with a palette. */
#define MUI_IMG_P2      0x42
#define MUI_IMG_P4      0x44
#define MUI_IMG_P8      0x48

/* Checks an asset's size and CRC-32. The library already checks the header of
 * every asset that it draws, which catches a wrong pixel format, a wrong RGB565
 * byte order, and a wrong kind of asset. This function reads the whole asset,
 * so it also catches truncation and flipped bits. Call it once at start-up, or
 * after you update the flash. Call it after `mui_storage_init()` if the asset is
 * in external storage. Returns true if the asset is intact. */
bool mui_asset_verify(const mui_asset_t *asset);

/* Reads `len` bytes at `offset` into `dst`, waiting for external storage. This
 * blocks, so call it from the main loop and not from an interrupt. */
void mui_asset_read(const mui_asset_t *a, uint32_t offset, void *dst, uint32_t len);

/* -------------------------------------------------------------------- display */

typedef struct {
    int16_t width, height;
    uint16_t band_lines;        /* Buffer size is MUI_STRIDE(width) * band_lines. */
    bool double_buffer;         /* Draws the next band while one is being sent. */
    bool shared_bus;            /* The display and storage use the same bus. */
    /* Starts sending one band and returns at once. `pixels` stays valid until
     * you call `mui_display_flush_done()`, usually from the DMA interrupt. Rows
     * are `MUI_STRIDE(area->w)` bytes apart. */
    void (*flush)(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len);
    /* Optional. The library calls this while it waits, so you can sleep. */
    void (*idle)(void *ctx);
    /* Optional. The library calls this after a timeout, so you can cancel the
     * transfer. After `abort` returns, the transfer must not call
     * `mui_display_flush_done()` any more. */
    void (*abort)(void *ctx);
    void *ctx;
    uint32_t timeout_ms;        /* 0 waits forever. Needs `mui_set_clock()`. */

    /* Some controllers accept only windows that start and end on a multiple of
     * a number of pixels, for example 8 rows on an SSD1306. The library grows
     * every band to these multiples. 0 and 1 mean no restriction. Use powers
     * of two. In 1-bit and 4-bit builds, `x_align` is at least one byte. */
    uint8_t x_align, y_align;

    /* Optional. The library calls this before the first band of each frame, so
     * you can wait for the vertical blank or the tearing-effect line. It may
     * block. */
    void (*frame_start)(void *ctx);
    /* Optional. The library calls this after the last band of a frame reaches
     * the display, so you can, for example, swap buffers or release a lock. */
    void (*frame_done)(void *ctx);

    /* Optional. Direct mode: if this isn't NULL, it points to a framebuffer of
     * `MUI_STRIDE(width) * height` bytes. The library draws into it and never
     * calls `flush`. `band_lines`, `double_buffer`, and `flush` are ignored,
     * and `frame_done` tells you that a frame is complete. */
    uint8_t *framebuffer;

    /* Optional. Band buffers that you give, of `MUI_STRIDE(width) *
     * band_lines` bytes each, so that they don't come from the allocator.
     * `bands[1]` is needed only with `double_buffer`. Leave `bands[0]` NULL to
     * allocate them. */
    uint8_t *bands[2];

    /* Optional. Memory that drawing uses in place of the allocator, so that
     * images need no allocator. Compressed and scaled images take one
     * decoded row plus one row at the scaled width, with one byte more for
     * each pixel of a transparent image. A palette image in external storage
     * takes 4 bytes for each color. If it is too small, the image is skipped
     * and `MUI_ERR_NO_MEMORY` is reported. Leave it NULL to use the allocator. */
    void *work;
    uint32_t work_size;
} mui_display_t;

/* Initializes the library and sizes the screen object. Returns false if the
 * parameters are invalid, a timeout is set without a clock, or memory runs
 * out. */
bool mui_init(const mui_display_t *display);

/* Deletes all objects and frees every buffer. */
void mui_deinit(void);

/* Tells the library that the current band reached the display. Interrupt-safe. */
void mui_display_flush_done(void);

/* Tells the library that the current band failed. The library reports
 * `MUI_ERR_DISPLAY_FAILED`. Interrupt-safe. */
void mui_display_flush_failed(void);

/* Draws at most one band and returns true while work remains. The function
 * doesn't wait for the display unless it needs the buffer back, so you can call
 * it from a main loop. */
bool mui_refresh_step(void);

/* Draws everything that changed and waits for the last transfer. */
void mui_refresh(void);

/* --------------------------------------------------------------------- canvas */

typedef struct {
    mui_surface_t surf;
    int16_t ox, oy;             /* Screen position of pixel (0, 0) in `surf`. */
    mui_rect_t clip;            /* In screen coordinates. */
} mui_canvas_t;

typedef struct { mui_asset_t asset; } mui_font_t;

/* ------------------------------------------------------------------- start-up */

/* A buffer that you give, such as `MUI_MEM(screen_ram)` for an array. */
typedef struct {
    void *ptr;
    uint32_t size;              /* In bytes. */
} mui_mem_t;
#define MUI_MEM(array) { (array), (uint32_t)sizeof (array) }

/* The bytes of `lines` lines of the display, for the size of `memory.bands`. */
#define MUI_BAND_BYTES(width, lines) (MUI_STRIDE(width) * (uint32_t)(lines))

/* Everything that the library needs from you. Set `width`, `height`, and `flush`,
 * and give the memory: buffers, `alloc` and `free`, or both. Leave the rest 0. */
typedef struct {
    /* The display. */
    int16_t width, height;
    uint16_t band_lines;        /* The lines of a band that comes from `alloc`. 0 means 16. */
    bool double_buffer;         /* Draws the next band while one is being sent. */
    bool shared_bus;            /* The display and the storage use the same bus. */
    /* Starts sending one band and returns at once. `pixels` stays valid until
     * you call `mui_display_flush_done()`, usually from the DMA interrupt. Rows
     * are `MUI_STRIDE(area->w)` bytes apart. */
    void (*flush)(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len);
    void (*idle)(void *ctx);    /* Called while the library waits, so that you can sleep. */
    void (*abort)(void *ctx);   /* Cancels a transfer after a timeout. It must not call `mui_display_flush_done()` any more. */
    void *ctx;                  /* Every function of the driver gets it. */
    uint32_t timeout_ms;        /* The longest transfer. 0 waits forever. */
    uint8_t x_align, y_align;   /* The display takes only windows that start and end on a multiple of these pixels: powers of two. */
    void (*frame_start)(void *ctx);     /* Before the first band of a frame, to wait for the vertical blank. */
    void (*frame_done)(void *ctx);      /* After the last band of a frame has reached the display. */
    uint8_t *framebuffer;       /* `MUI_STRIDE(width) * height` bytes to draw into, in place of bands and `flush`. */
#if MUI_USE_SCAN
    bool video;                 /* Your video code asks for lines: see `mui_scan_lines()`. The driver above isn't used. */
#endif

    /* The rest of the program. */
    const mui_font_t *font;     /* The font of the widgets. */
    const mui_storage_t *storage;   /* A driver for fonts and images that the CPU can't address. */
    /* The milliseconds since some moment. It can wrap around. Only a driver with a
     * `timeout_ms` needs it. */
    uint32_t (*clock)(void);
    mui_error_cb_t error;       /* See `mui_set_error_handler()`. */
    void *error_user;

    /* Your allocator, such as `pvPortMalloc` and `vPortFree`, or `malloc` and
     * `free`. The library uses it only for memory that you leave out below, and
     * calls it from the main context. Without it, nothing is allocated. */
    void *(*alloc)(size_t size);
    void (*free)(void *ptr);

    /* Your buffers. The library uses each one for its purpose only, until
     * `mui_deinit()`. */
    struct {
        mui_mem_t screen;       /* The widgets and their texts. Each block takes one pointer's size more. `mui_mem_peak()` says how much your screens need. */
        mui_mem_t bands;        /* The lines being drawn: `MUI_BAND_BYTES()`, twice with `double_buffer`. It sets the number of lines. */
        mui_mem_t images;       /* One decoded row of a compressed image, plus one row at its scaled width, with a byte more for each pixel of a transparent image. An image that needs more isn't drawn, and `MUI_ERR_NO_MEMORY` is reported. */
        mui_mem_t storage;      /* What is read ahead from `storage`. 512 bytes if you leave it out. */
        mui_mem_t font_cache;   /* Glyphs of the fonts in `storage`. With no buffer, there is no cache. See `mui_font_cache_init()`. */
    } memory;
} mui_config_t;

/* Starts the library. Returns false if a value is wrong, a timeout has no clock,
 * or memory is missing or too small, which `error` hears about too. Call it again
 * to start over: it deletes every object first. The structure and what it holds can go
 * away after the call, but the buffers, the font, and the framebuffer must stay. */
bool mui_begin(const mui_config_t *config);

/* The bytes of screen memory in use, and the most since `mui_begin()`, with what
 * each block adds. To size `memory.screen`, show your largest screen, read the
 * peak, and add a margin: freed blocks can leave gaps. */
size_t mui_mem_used(void);
size_t mui_mem_peak(void);

/* How many times screen memory has run out. It wraps around. Compare it before and after you
 * build a screen, to know whether the screen is complete. */
uint16_t mui_mem_failures(void);
typedef struct { mui_asset_t asset; } mui_image_t;

#define MUI_FONT_MEM(p)  { MUI_ASSET_MEM(p) }
#define MUI_FONT_EXT(a)  { MUI_ASSET_EXT(a) }
#define MUI_IMAGE_MEM(p) { MUI_ASSET_MEM(p) }
#define MUI_IMAGE_EXT(a) { MUI_ASSET_EXT(a) }

/* The drawing functions take screen coordinates and clip to the canvas. */
void mui_draw_fill(mui_canvas_t *c, mui_rect_t r, mui_color_t color);
void mui_draw_frame(mui_canvas_t *c, mui_rect_t r, mui_color_t color);
void mui_draw_round(mui_canvas_t *c, mui_rect_t r, int16_t radius, mui_color_t color);
void mui_draw_line(mui_canvas_t *c, int16_t x0, int16_t y0, int16_t x1, int16_t y1, mui_color_t color);

/* Corner radii in pixels. A radius that is too big for the shape is reduced. */
typedef struct { uint8_t tl, tr, br, bl; } mui_corners_t;
#define MUI_CORNERS(r) { (r), (r), (r), (r) }

/* Fills a rectangle with a separate radius for each corner. */
void mui_draw_corners(mui_canvas_t *c, mui_rect_t r, mui_corners_t radii, mui_color_t color);

#if MUI_USE_STYLES
/* Draws the inside edge of a rounded rectangle, `width` pixels wide. */
void mui_draw_border(mui_canvas_t *c, mui_rect_t r, mui_corners_t radii, uint8_t width, mui_color_t color);
#endif

#if MUI_USE_STYLES
/* Fills a rounded rectangle with a vertical gradient from `top` to `bottom`. */
void mui_draw_gradient(mui_canvas_t *c, mui_rect_t r, mui_corners_t radii, mui_color_t top, mui_color_t bottom);
#endif

#if MUI_USE_SHADOW
/* Draws a soft shadow for a rounded rectangle of the given radius. The shadow
 * is offset by (dx, dy) and spreads `blur` pixels beyond that. `alpha` is its
 * strongest value. Draw it before the shape that casts it. Objects clip their
 * drawing to their parent, so a shadow shows only inside the parent. */
void mui_draw_shadow(mui_canvas_t *c, mui_rect_t r, uint8_t radius, uint8_t blur, int8_t dx, int8_t dy,
                     mui_color_t color, uint8_t alpha);
#endif

#if MUI_USE_OPACITY
/* Sets the alpha that every later drawing operation uses, from 0 (invisible)
 * to 255 (opaque), and returns the previous value. Restore the old value when
 * you are done. Objects with `mui_obj_set_opacity()` do this for you. */
uint8_t mui_set_draw_alpha(uint8_t alpha);
#endif

/* Draws a solid arrow head in a box. `dir` is 0 for up, 1 for right, 2 for
 * down, and 3 for left. */
void mui_draw_arrow(mui_canvas_t *c, mui_rect_t r, int dir, mui_color_t color);

#if MUI_USE_ARC || MUI_USE_SPINNER
/* Draws a ring segment inside `r`, which should be square. It runs `sweep`
 * degrees clockwise from `start`, and it is `width` pixels thick. Angles are in
 * degrees, with 0 at the right. `MUI_USE_AA` smooths the edges. */
void mui_draw_arc(mui_canvas_t *c, mui_rect_t r, int16_t start, int16_t sweep, uint8_t width, mui_color_t color);
#endif
/* Draws an image with its top-left corner at (x, y). `tint` is the color of a
 * mask image, and other image types ignore it. */
void mui_draw_image(mui_canvas_t *c, int16_t x, int16_t y, const mui_image_t *img, mui_color_t tint);

#if MUI_USE_IMG_SCALE
/* Draws an image with every pixel repeated `scale` times in each direction.
 * A scale of 0 or 1 draws it at its own size. Each source row of an image in
 * external storage must fit in the stream buffer. */
void mui_draw_image_scaled(mui_canvas_t *c, int16_t x, int16_t y, const mui_image_t *img, mui_color_t tint, uint8_t scale);
#endif

#if MUI_USE_IMG_NINE
/* The sizes of the four fixed borders of a nine-slice image, in pixels. */
typedef struct { uint8_t left, top, right, bottom; } mui_insets_t;

/* Draws the part `src` of an image with its top-left corner at (x, y). */
void mui_draw_image_part(mui_canvas_t *c, int16_t x, int16_t y, const mui_image_t *img, mui_rect_t src, mui_color_t tint);

/* Repeats an image across an area, starting at the area's top-left corner. */
void mui_draw_image_tiled(mui_canvas_t *c, mui_rect_t area, const mui_image_t *img, mui_color_t tint);

/* Fills `r` with an image that has fixed borders. The four corners keep their
 * size, the edges repeat along the sides, and the middle repeats to fill the
 * rest. Make the middle of the image a pattern that repeats without a seam,
 * such as a flat color, because nothing stretches. */
void mui_draw_image_nine(mui_canvas_t *c, mui_rect_t r, const mui_image_t *img, mui_insets_t insets, mui_color_t tint);
#endif

/* Draws UTF-8 text with its top-left corner at (x, y) and returns the width. */
int16_t mui_draw_text(mui_canvas_t *c, int16_t x, int16_t y, const mui_font_t *font,
                      const char *text, mui_color_t color);
/* Returns the width of UTF-8 text in pixels. */
int16_t mui_text_width(const mui_font_t *font, const char *text);

#if MUI_USE_STYLES
/* Extra pixels after every character, and between lines. Both can be negative.
 * The text functions use the values that are set when you call them, so a
 * widget's `draw` function sets them before it measures or draws text, and
 * puts the old values back afterward. */
typedef struct { int8_t letter, line; } mui_text_spacing_t;

/* Sets the spacing and returns the previous spacing. */
mui_text_spacing_t mui_set_text_spacing(mui_text_spacing_t spacing);
#endif

/* Returns the width of the first `bytes` bytes of a string. */
int16_t mui_text_width_n(const mui_font_t *font, const char *text, size_t bytes);

/* Draws the first `bytes` bytes of a string, like `mui_draw_text()`. */
int16_t mui_draw_text_n(mui_canvas_t *c, int16_t x, int16_t y, const mui_font_t *font,
                        const char *text, size_t bytes, mui_color_t color);

/* Returns the distance between the tops of two lines of text: the font's
 * height plus the line spacing. */
int16_t mui_font_line_pitch(const mui_font_t *font);

/* Finds the line that starts at `text` when text wraps at `width` pixels. It
 * breaks at a newline, at the last space that fits, or inside a word that is
 * too long. It returns the line's width. `*end` is the end of the line's
 * characters, and `*next` is where the next line starts, after a newline or
 * the spaces at the break. At the end of the text, `*next` points to the
 * terminator. Either pointer may be NULL. Without a usable font, the whole text
 * is one line of width 0. */
int16_t mui_text_line(const mui_font_t *font, const char *text, int16_t width, const char **end, const char **next);

typedef enum { MUI_TEXT_LEFT, MUI_TEXT_CENTER, MUI_TEXT_RIGHT } mui_text_align_t;

typedef enum {
    MUI_WRAP_NONE,              /* One line. The box clips the text. */
    MUI_WRAP_ELLIPSIS,          /* One line. Text that doesn't fit ends in "...". */
    MUI_WRAP_WORDS              /* Several lines. Breaks at spaces and at '\n'. */
} mui_wrap_t;

/* Draws text inside `box` and returns the height that it used. A NULL `font`
 * means the style's font. In the one-line modes the text is centered
 * vertically, and in `MUI_WRAP_WORDS` it starts at the top of the box. */
int16_t mui_draw_text_box(mui_canvas_t *c, mui_rect_t box, const mui_font_t *font, const char *text,
                          mui_color_t color, mui_text_align_t align, mui_wrap_t wrap);

/* Returns the height that `mui_draw_text_box()` needs to show `text` in
 * `MUI_WRAP_WORDS` mode at the given width. */
int16_t mui_text_box_height(const mui_font_t *font, const char *text, int16_t width);
/* Returns the line height of a font in pixels, or 0 if the font is invalid. */
int16_t mui_font_height(const mui_font_t *font);
/* Reads the size of an image. Returns false if the image is invalid. */
bool mui_image_size(const mui_image_t *img, int16_t *w, int16_t *h);

#if MUI_USE_FONT_CACHE
/* Gives the font cache a RAM buffer. Call this after `mui_init()`, because
 * `mui_deinit()` releases the cache. The cache stores the descriptor and bitmap
 * of every glyph that the library draws from an external font. When the buffer
 * is full, the library clears it and starts again, so a buffer that holds your
 * most used glyphs, typically 1 to 4 KB, removes almost every font read.
 *
 * The buffer must stay valid until `mui_deinit()` or `mui_font_cache_init(NULL, 0)`.
 * Returns false if the buffer is too small to hold a single glyph. */
bool mui_font_cache_init(void *buffer, uint32_t size);

/* Forgets every cached item. Call this if the font data in storage changed. */
void mui_font_cache_flush(void);
#endif

/* ---------------------------------------------------------------------- style */

typedef struct {
    mui_color_t background, surface, control, accent, accent_hover, text, disabled;
    uint8_t radius;
    bool outline;               /* Two-color styles: draws bars as an outline with a fill inside. */
    const mui_font_t *font;     /* The default font. */
    /* Shape options. Zero means off, so the presets need no change. */
    uint8_t corners;            /* Rounded corners: a mask of `MUI_CORNER_*`. 0 means all four. */
    uint8_t border;             /* The border width in pixels. Needs `MUI_USE_STYLES`. */
    mui_color_t border_color;
    uint8_t padding;            /* The space inside the object, in pixels. */
    bool gradient;              /* Fills from the object color to `gradient_to`. Needs `MUI_USE_STYLES`. */
    mui_color_t gradient_to;
    uint8_t shadow;             /* The blur radius in pixels. Needs `MUI_USE_SHADOW`. */
    int8_t shadow_dx, shadow_dy;
    uint8_t shadow_alpha;
    mui_color_t shadow_color;
#if MUI_USE_STYLES
    int8_t letter_spacing, line_spacing;    /* Extra pixels for text. Needs `MUI_USE_STYLES`. */
#endif
} mui_style_t;

#define MUI_CORNER_TL 1
#define MUI_CORNER_TR 2
#define MUI_CORNER_BR 4
#define MUI_CORNER_BL 8

/* Returns the global style. Edit it in place, then call `mui_invalidate_all()`.
 * The default style is `mui_style_mono()` in a 1-bit build, and
 * `mui_style_light()` in every other build. */
mui_style_t *mui_style(void);

/* Replace the colors and shape settings with a preset and redraw the screen.
 * The presets keep the font. `mui_style_mono()` uses only black and white, so it
 * stays readable on a 1-bit display. */
void mui_style_light(void);
void mui_style_dark(void);
void mui_style_mono(void);

/* Replace the colors and shape settings with a preset in the colors of the
 * mUI icon, and redraw the screen. The presets keep the font.
 * `mui_style_mui_light()` is dark text on cream, and `mui_style_mui_dark()`
 * is cream text on a dark blue-gray. Both use blue for the accent, and magenta for an
 * object that is hovered, focused, or pressed.
 *
 * On a grayscale display the blue and the magenta are the same gray, so a
 * grayscale build uses a gray that stands apart from the accent in place of
 * the magenta. A 1-bit build has no colors: `mui_style_mui_light()` is
 * `mui_style_mono()`, and `mui_style_mui_dark()` is white on black. */
void mui_style_mui_light(void);
void mui_style_mui_dark(void);

#if MUI_USE_SCAN
/* --------------------------------------------------------------- video output */

/* For a display that has no memory and can't wait, such as VGA, DVI, or a bare
 * RGB panel. Instead of a driver that receives pixels, you have video code that
 * asks for lines. Use these functions in place of `mui_init()` and
 * `mui_refresh()`.
 *
 * Two contexts take turns with the objects:
 *
 * - The application holds them between `mui_scan_lock()` and
 *   `mui_scan_unlock()`. Make every other call to the library there.
 * - The video code holds them between `mui_scan_begin()` and `mui_scan_end()`.
 *   It can be an interrupt, or code on another core of a chip whose cores see
 *   the same memory. Make these calls from one context at a time.
 *
 * Nothing waits in either direction. A frame therefore never shows half of a
 * change. */
typedef struct {
    int16_t width, height;
    /* Memory that drawing uses in place of the allocator. Only compressed and
     * scaled images need it: one decoded row, plus one row at its scaled width.
     * Leave it NULL if you have neither. */
    void *work;
    uint32_t work_size;
} mui_scan_t;

/* Starts the library for video output. The application holds the objects until
 * its first `mui_scan_unlock()`, so you can build the screen. Stop the video code
 * before you call this again, or call `mui_deinit()`. */
bool mui_scan_init(const mui_scan_t *scan);

/* Application: takes the objects. Returns false if a frame is being drawn. Try
 * again later, such as in the next pass of the main loop. */
bool mui_scan_lock(void);
/* Application: finishes the layout, and gives the objects back. */
void mui_scan_unlock(void);

/* Video code: starts a frame. Returns false while the application holds the
 * objects, and sometimes while it tries to take them. Then there is nothing to
 * draw from, so send a plain color for this frame. Call it near the end of the
 * vertical blanking, because the application can work only until then. */
bool mui_scan_begin(void);
/* Video code: draws `count` whole lines, from line `y`, one after the other into
 * `pixels`. They take `count` times `MUI_STRIDE(width)` bytes. Align `pixels` to
 * 4 bytes for speed. You can ask for lines in any order, twice, or not at all.
 * Returns false, and draws nothing, outside a frame or the screen. */
bool mui_scan_lines(int16_t y, int16_t count, void *pixels);
/* Video code: ends the frame. Call it as soon as the last line is drawn. */
void mui_scan_end(void);
#endif

/* --------------------------------------------------------------------- objects */

typedef struct mui_obj mui_obj_t;

typedef enum {
    MUI_EV_CLICKED,
    MUI_EV_CHANGED,             /* A value, check state, or selection changed. */
    MUI_EV_SUBMIT,              /* The user pressed Enter in a text field. */
    MUI_EV_LONG_PRESS,          /* A press stayed in place. See `MUI_USE_GESTURES`. */
    MUI_EV_SWIPE,               /* A quick drag ended. Read it with `mui_gesture()`. */
    MUI_EV_PINCH,               /* Two fingers moved. Read it with `mui_pinch()`. */
    MUI_EV_PINCH_END            /* One of the two fingers lifted. */
} mui_event_t;

/* An event callback may delete any object, including the one it runs for. */
typedef void (*mui_event_cb_t)(mui_obj_t *obj, mui_event_t ev, void *user);

/* Input messages that the library delivers to widget classes. */
typedef enum { MUI_IN_PRESS, MUI_IN_DRAG, MUI_IN_RELEASE, MUI_IN_WHEEL, MUI_IN_KEY } mui_in_type_t;
typedef struct {
    mui_in_type_t type;
    int16_t x, y;               /* Screen coordinates. */
    int16_t dx, dy;             /* The drag distance, or the wheel in `dy`. */
    uint32_t key;
    bool inside;                /* The release happened over the object. */
    int16_t travel;             /* A drag's distance from the press point. */
} mui_input_t;

#define MUI_FOCUS_NONE  0
#define MUI_FOCUS_CLICK 1       /* Reacts to Enter. */
#define MUI_FOCUS_ADJUST 2      /* Enter lets an encoder change the value. */

/* Fill in this structure to make your own widget. */
typedef struct {
    void (*draw)(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r);
    bool (*input)(mui_obj_t *o, const mui_input_t *in); /* Returns true if handled. */
    void (*layout)(mui_obj_t *o);
    void (*tick)(mui_obj_t *o, uint32_t ms);
    void (*destroy)(mui_obj_t *o);
    uint8_t focus;              /* One of MUI_FOCUS_*. */
    bool through;               /* Only shows something. See `MUI_USE_TOUCH_EXTRAS`. */
    bool closed;                /* Clicks on its children stay inside. */
    void (*forget)(mui_obj_t *o, const mui_obj_t *dead); /* Drops references to `dead`. */
    /* Optional. The offset of a `const mui_font_t *` member in your widget
     * structure, found with offsetof(). It lets `mui_obj_set_font()` set the
     * font of your widget. 0 means the widget has no font. */
    size_t font_offset;
} mui_class_t;

#define MUI_F_HIDDEN   0x01u
#define MUI_F_DISABLED 0x02u
#define MUI_F_PRESSED  0x04u
#define MUI_F_HOVERED  0x08u
#define MUI_F_FOCUSED  0x10u
#define MUI_F_OVERLAY  0x20u    /* Screen children only: drawn on top. */
#define MUI_F_DEAD     0x40u    /* Deleted, and waiting to be freed. */
#define MUI_F_FILL     0x80u    /* The size follows the parent's size. */

struct mui_obj {
    const mui_class_t *cls;
    mui_obj_t *parent, *child, *next;
    mui_event_cb_t cb;
    void *user;
    mui_rect_t rect;            /* Relative to the parent. */
    uint8_t flags;
    uint8_t row, col, row_span, col_span, align;        /* Grid placement. */
#if MUI_USE_TOUCH_EXTRAS
    uint8_t touch;              /* A `mui_touch_t`, and `MUI_TOUCH_EMPTY`. */
#endif
#if MUI_USE_STYLES
    const mui_style_t *style;
#endif
#if MUI_USE_OPACITY
    uint8_t fade;               /* 255 minus the opacity, so that 0 is opaque. */
#endif
#if MUI_USE_ANIM
    uint8_t blend;              /* 0 to 255: how far the hover color has faded in. */
#endif
};

extern const mui_class_t mui_plain_class;

/* Returns the root object. It has the size of the display. */
mui_obj_t *mui_screen(void);

/* Allocates `size` bytes for a structure that starts with `mui_obj_t`, and
 * links it to `parent`. Returns NULL when memory runs out. */
mui_obj_t *mui_obj_new(mui_obj_t *parent, const mui_class_t *cls, size_t size);

/* Returns true if `o` is a live object of class `cls`. The widget type checks,
 * such as `mui_is_slider()`, use this function. */
bool mui_obj_is(const mui_obj_t *o, const mui_class_t *cls);

/* Returns true if `o` is an object in the live tree: it hangs under the screen,
 * and `mui_obj_delete()` hasn't deleted it. An object that you deleted from a
 * callback is not valid, even before the library frees it. The function
 * never reads through `o`, so it is safe to pass a pointer that is stale, NULL,
 * or made up. It walks the whole tree, so its time grows with the number of
 * objects. Call it from the main context,
 * and never from an interrupt. Use it when a pointer comes from
 * outside your code, such as a script. */
bool mui_obj_valid(const mui_obj_t *o);

/* Deletes an object and its children. The object disappears at once, and the
 * library frees its memory at the next point where no event handler is
 * running. You can call this from any callback, including the callback of the
 * object itself. Don't use the pointer afterward. */
void mui_obj_delete(mui_obj_t *o);

/* Sets the font of a widget that has text: label, button, checkbox, radio
 * button, text field, text area, list box, combo box, and roller. A NULL font
 * means the style's font. A widget that sizes itself to its text does so when
 * you create it, so set the size yourself, or let a grid do it, after you
 * change the font. */
void mui_obj_set_font(mui_obj_t *o, const mui_font_t *font);

/* Draws a box the way a style describes it: shadow, fill or gradient, and
 * border, with the style's corners. Your own widgets can call it from `draw`. */
void mui_draw_box(mui_canvas_t *c, mui_rect_t r, const mui_style_t *style, mui_color_t fill);

/* Returns the style that an object uses: its own, the nearest one that a
 * parent set, or the global style. */
const mui_style_t *mui_obj_style(const mui_obj_t *o);

#if MUI_USE_STYLES
/* Gives an object, and the objects inside it, a style. The object keeps the
 * pointer, so the style must stay valid. NULL goes back to the parent's style. */
void mui_obj_set_style(mui_obj_t *o, const mui_style_t *style);
#endif

#if MUI_USE_OPACITY
/* Sets how opaque an object and its children are, from 0 to 255. The default
 * is 255. */
void mui_obj_set_opacity(mui_obj_t *o, uint8_t opacity);
/* Returns the object's own opacity from 0 to 255, without its parents'. Returns
 * 255 for NULL or a deleted object. Call it from the main context. */
uint8_t mui_obj_opacity(const mui_obj_t *o);
#endif

/* Sets the position, relative to the parent. */
void mui_obj_set_pos(mui_obj_t *o, int16_t x, int16_t y);

/* Sets the size. An explicit size turns off `MUI_F_FILL`. */
void mui_obj_set_size(mui_obj_t *o, int16_t w, int16_t h);
/* Hides or shows an object and its children. A hidden object gets no input. */
void mui_obj_set_hidden(mui_obj_t *o, bool hidden);
/* Enables or disables an object. A disabled object draws in the style's
 * disabled color and ignores input. */
void mui_obj_set_enabled(mui_obj_t *o, bool enabled);
/* Sets the function that receives the object's events. The library passes
 * `user` back to it. NULL removes the callback. */
void mui_obj_set_callback(mui_obj_t *o, mui_event_cb_t cb, void *user);
#if MUI_USE_TOUCH_EXTRAS
typedef enum {
    MUI_TOUCH_AUTO,             /* The default: decided by the kind of object. */
    MUI_TOUCH_BLOCK,            /* The object keeps a touch from what is under it. */
    MUI_TOUCH_PASS              /* A touch ignores the object, but not its children. */
} mui_touch_t;
/* Set in `touch`, next to the mode, while an object draws nothing of its own. */
#define MUI_TOUCH_EMPTY 0x80u

/* Sets whether a touch on `o` can reach an object that it covers. With
 * `MUI_TOUCH_AUTO`, a touch passes a label, an image, a progress bar, a separator,
 * a spinner, a chart, a flex or grid container, and a panel without a box, unless
 * the object has a callback. A touch that finds nothing else under such an object
 * still belongs to it. */
void mui_obj_set_touch(mui_obj_t *o, mui_touch_t touch);
#endif
/* Returns the object's rectangle in screen coordinates. */
mui_rect_t mui_obj_screen_rect(const mui_obj_t *o);

/* Marks the area of `o` as changed, so the next refresh redraws it. */
void mui_obj_invalidate(mui_obj_t *o);
/* Marks a rectangle, in screen coordinates, as changed. */
void mui_invalidate(mui_rect_t screen_rect);
/* Marks the whole screen as changed. */
void mui_invalidate_all(void);
/* Asks the library to run every container's layout before the next refresh. */
void mui_request_layout(void);

/* Calls the callback of `o`. Widgets call this when something happens. With
 * `MUI_USE_TOUCH_EXTRAS`, `MUI_EV_CLICKED` then goes to each parent that has a
 * callback. It stops at a dialog, which reports only its own choice. */
void mui_emit(mui_obj_t *o, mui_event_t ev);

#if MUI_USE_TOUCH_EXTRAS
/* Returns the object where the current event started, such as the button inside
 * the panel whose callback is running. Call it from an event callback. Returns
 * NULL outside a callback, and after a callback deleted that object. */
mui_obj_t *mui_event_source(void);
/* Keeps the current click from going to the parents. Call it from an event
 * callback. */
void mui_event_stop(void);
#endif

/* Makes `o` a popup. A popup draws above everything and receives input first.
 * Pass NULL to close the current popup. */
void mui_popup_set(mui_obj_t *o);
/* Moves the keyboard focus to `o`. NULL removes the focus. */
void mui_focus(mui_obj_t *o);
/* Returns the focused object, or NULL. */
mui_obj_t *mui_focused(void);

/* ---------------------------------------------------------------------- input */

#define MUI_KEY_BACKSPACE 8u
#define MUI_KEY_ENTER    13u
#define MUI_KEY_ESC      27u
#define MUI_KEY_LEFT     0x110000u  /* Above the Unicode range. */
#define MUI_KEY_RIGHT    0x110001u
#define MUI_KEY_UP       0x110002u
#define MUI_KEY_DOWN     0x110003u
#define MUI_KEY_NEXT     0x110004u  /* Moves the focus forward. */
#define MUI_KEY_PREV     0x110005u  /* Moves the focus back. */
#define MUI_KEY_DELETE   0x110006u  /* Deletes the character after the caret. */
#define MUI_KEY_HOME     0x110007u  /* Moves the caret to the start of the line. */
#define MUI_KEY_END      0x110008u  /* Moves the caret to the end of the line. */

/* Reports a touch or mouse position. Call it whenever the position or the
 * pressed state changes. Don't call it from an interrupt. */
void mui_input_pointer(int16_t x, int16_t y, bool pressed);
/* Reports a scroll wheel. (x, y) is the pointer position, and `delta` is the
 * number of steps. A positive value scrolls toward the start. One step moves a
 * list by a row and a scroll view by 20 pixels. */
void mui_input_wheel(int16_t x, int16_t y, int16_t delta);

#if MUI_USE_MULTITOUCH
/* Reports a second touch point, with the same rules as `mui_input_pointer()`.
 * It has an effect only while the first point is pressed. When the second
 * finger goes down, the press of the first one is cancelled, so it doesn't
 * click, and the pinch starts. */
void mui_input_pointer2(int16_t x, int16_t y, bool pressed);

typedef struct {
    bool active;                /* Two fingers are down. */
    int16_t cx, cy;             /* The point between the fingers. */
    uint16_t distance;          /* The distance between the fingers, in pixels. */
    uint16_t scale;             /* The distance now, compared with the distance at the
                                 * start: 256 means no change, 512 means twice as far. */
} mui_pinch_t;

/* Returns the state of the pinch. `MUI_EV_PINCH` goes to the object under the point
 * between the fingers when the second finger went down. After `MUI_EV_PINCH_END`,
 * `active` is false and `scale` keeps its last value. */
const mui_pinch_t *mui_pinch(void);
#endif

#if MUI_USE_GESTURES
typedef enum { MUI_SWIPE_LEFT, MUI_SWIPE_RIGHT, MUI_SWIPE_UP, MUI_SWIPE_DOWN } mui_swipe_dir_t;

typedef struct {
    mui_swipe_dir_t dir;        /* The direction of the longer side of the move. */
    int16_t dx, dy;             /* The move from the press to the release. */
    uint16_t speed;             /* In pixels per second, along the longer side. */
} mui_gesture_t;

/* Returns the most recent swipe. Read it in the `MUI_EV_SWIPE` callback. */
const mui_gesture_t *mui_gesture(void);
#endif

/* Sends a key. Pass a Unicode code point for text, or one of `MUI_KEY_*`. */
void mui_input_key(uint32_t key);

/* Reports a rotary encoder. `steps` is positive for clockwise turns. */
void mui_input_encoder(int16_t steps, bool button_clicked);

/* Advances animations and timers, and, in a program with the runtime, its scripts
 * and page changes. Call it once per loop with the milliseconds since the previous
 * call. */
void mui_tick(uint32_t ms);
#if MUI_USE_PAGES
/* For the runtime, which sets it: its part of `mui_tick()`. `end` is true at the
 * start of `mui_deinit()`. */
extern void (*mui_rt_hook)(uint32_t ms, bool end);
#endif

/* ------------------------------------------------------------------ animation */

#if MUI_USE_ANIM

typedef enum {
    MUI_EASE_LINEAR,
    MUI_EASE_IN,                /* Starts slowly. */
    MUI_EASE_OUT,               /* Ends slowly. */
    MUI_EASE_IN_OUT
#if MUI_USE_ANIM
    , MUI_EASE_OVERSHOOT        /* Goes past the end, and then settles back. */
    , MUI_EASE_BOUNCE           /* Bounces at the end. */
#endif
} mui_ease_t;

/* Returns the value at time `t` of an animation that lasts `d` milliseconds
 * and goes from `from` to `to`. */
int32_t mui_ease(mui_ease_t ease, int32_t from, int32_t to, uint32_t t, uint32_t d);

/* Receives the animated value. For example, it can set a property of `target`. */
typedef void (*mui_anim_set_t)(void *target, int32_t value);
typedef void (*mui_anim_done_t)(void *target, void *user);

typedef struct {
    void *target;               /* Passed to `set` and `done`. Also the key for cancelling. */
    mui_anim_set_t set;
    int32_t from, to;
    uint16_t duration_ms;
    uint16_t delay_ms;          /* The time to wait before it starts. */
    mui_ease_t ease;
    bool yoyo;                  /* Goes back to `from` after it reaches `to`. */
    int16_t repeat;             /* Extra plays after the first. -1 repeats forever. */
    mui_anim_done_t done;       /* Optional. Runs after the last play. */
    void *user;
} mui_anim_t;

/* Starts an animation. It replaces a running animation that has the same
 * `target` and `set`. Returns false if all `MUI_MAX_ANIMS` slots are busy.
 * The animator runs from `mui_tick()`. Call this from the main context. */
bool mui_anim_start(const mui_anim_t *anim);

/* Stops every animation for `target`. The `done` callbacks don't run.
 * The library calls this for you when an object is deleted. */
void mui_anim_cancel(void *target);

/* Returns true if an animation for `target` is running. */
bool mui_anim_running(const void *target);

typedef enum { MUI_PROP_X, MUI_PROP_Y, MUI_PROP_WIDTH, MUI_PROP_HEIGHT, MUI_PROP_OPACITY } mui_prop_t;

/* Animates one property of an object from its current value to `to`.
 * `MUI_PROP_OPACITY` needs `MUI_USE_OPACITY`. Returns false if the property
 * isn't available or the animator is full. */
bool mui_obj_animate(mui_obj_t *o, mui_prop_t prop, int32_t to, uint16_t duration_ms, mui_ease_t ease);

#endif

/* --------------------------------------------------------------------- widgets */

/* Every constructor returns NULL when memory runs out, and it leaves nothing
 * behind: no object, no child object, and no allocated memory. A setter that
 * needs memory and can't get it keeps the old value. In both cases the library
 * reports `MUI_ERR_NO_MEMORY` to the error handler.
 *
 * Every setter and getter checks the widget type, so a call with an object of
 * another kind, a deleted object, or NULL does nothing, and a getter returns a
 * default value. Each widget has a function such as `mui_is_slider()` that you
 * can use to check a type yourself. */

#if MUI_USE_LABEL
bool mui_is_label(const mui_obj_t *o);
/* Creates a label that copies `text`, and sizes it to the text. Later text
 * changes keep the size. */
mui_obj_t *mui_label_create(mui_obj_t *parent, const char *text);
/* Replaces the text with a copy of `text`. If memory runs out, the label
 * keeps its old text. */
void mui_label_set_text(mui_obj_t *o, const char *text);
/* Keeps the pointer instead of copying the text. */
void mui_label_set_text_static(mui_obj_t *o, const char *text);
/* Returns the text, or "" if `o` isn't a label. */
const char *mui_label_text(const mui_obj_t *o);
/* Sets the label's font. NULL means the style's font. */
void mui_label_set_font(mui_obj_t *o, const mui_font_t *font);
/* Sets where the text sits across the label. The default is left. */
void mui_label_set_align(mui_obj_t *o, mui_text_align_t align);
/* Sets the text color. The default is the style's text color. */
void mui_label_set_color(mui_obj_t *o, mui_color_t color);
/* Sets how the label shows text that is longer than the label. With
 * `MUI_WRAP_WORDS` the label also sets its own height to fit the text at its
 * current width, and again whenever you change the text. */
void mui_label_set_wrap(mui_obj_t *o, mui_wrap_t wrap);
#if MUI_USE_STYLES
/* Adds pixels after every character and between lines, on top of the style's
 * spacing. Both can be negative. */
void mui_label_set_spacing(mui_obj_t *o, int8_t letter, int8_t line);
#endif
#endif

#if MUI_USE_BUTTON
bool mui_is_button(const mui_obj_t *o);
/* Creates a button that copies `text`, and sizes it to the text. It sends
 * `MUI_EV_CLICKED`. */
mui_obj_t *mui_button_create(mui_obj_t *parent, const char *text);
/* Replaces the text with a copy of `text`. The size stays the same. If memory
 * runs out, the button keeps its old text. */
void mui_button_set_text(mui_obj_t *o, const char *text);
/* Returns the button's text, or "" if `o` isn't a button. The pointer is valid
 * until the next `mui_button_set_text()` or until the button is deleted. Call it
 * from the main context. */
const char *mui_button_text(const mui_obj_t *o);
#endif

#if MUI_USE_IMAGE
bool mui_is_image(const mui_obj_t *o);
/* Creates an object that shows `img`, at the image's size. It keeps the
 * pointer, so the `mui_image_t` must outlive the object. */
mui_obj_t *mui_image_create(mui_obj_t *parent, const mui_image_t *img);
/* Shows another image and resizes the object to it. Keeps the pointer. */
void mui_image_set_source(mui_obj_t *o, const mui_image_t *img);
/* Sets the color of mask images. */
void mui_image_set_tint(mui_obj_t *o, mui_color_t tint);
#if MUI_USE_IMG_SCALE
/* Shows the image at a whole-number scale and resizes the object to match. */
void mui_image_set_scale(mui_obj_t *o, uint8_t scale);
#endif
#if MUI_USE_IMG_NINE
/* Draws the image as a nine-slice that fills the object, so you can resize the
 * object freely. Set all four insets to 0 to turn this off. */
void mui_image_set_nine(mui_obj_t *o, mui_insets_t insets);
#endif
#endif

#if MUI_USE_PANEL
bool mui_is_panel(const mui_obj_t *o);
/* Creates a box in the style's surface color. Put other objects inside it. */
mui_obj_t *mui_panel_create(mui_obj_t *parent);
/* Sets the fill color. The default is the style's surface color. */
void mui_panel_set_color(mui_obj_t *o, mui_color_t color);
/* Turns the panel's box on or off. With the box off, the panel draws no fill,
 * border, or shadow, so what is behind it shows through. It still clips and
 * lays out its children, passes its style and opacity to them, and takes
 * input like any other panel. Use it to group objects. The default is on. */
void mui_panel_set_box(mui_obj_t *o, bool on);
/* Returns true if the panel draws its box. Returns false if `o` isn't a panel. */
bool mui_panel_box(const mui_obj_t *o);
#endif

#if MUI_USE_SEPARATOR
bool mui_is_separator(const mui_obj_t *o);
/* The line is horizontal when the object is wider than it is tall. */
mui_obj_t *mui_separator_create(mui_obj_t *parent);
#endif

#if MUI_USE_PROGRESS
bool mui_is_progress(const mui_obj_t *o);
/* Creates a progress bar at 0 percent. */
mui_obj_t *mui_progress_create(mui_obj_t *parent);
/* Sets the value. The library limits it to the range 0 to 100. */
void mui_progress_set(mui_obj_t *o, int16_t percent);
/* Returns the value from 0 to 100, or 0 if `o` isn't a progress bar. Call it
 * from the main context. */
int16_t mui_progress_value(const mui_obj_t *o);
#endif

#if MUI_USE_SLIDER
bool mui_is_slider(const mui_obj_t *o);
/* Creates a slider for values from `min` to `max`. It sends `MUI_EV_CHANGED`
 * when the user moves it. */
mui_obj_t *mui_slider_create(mui_obj_t *parent, int16_t min, int16_t max);
/* Sets the value, limited to the slider's range. It doesn't send an event. */
void mui_slider_set(mui_obj_t *o, int16_t value);
/* Returns the value, or 0 if `o` isn't a slider. */
int16_t mui_slider_value(const mui_obj_t *o);
#endif

#if MUI_USE_TOGGLE
bool mui_is_toggle(const mui_obj_t *o);
/* Creates an on-off switch. It sends `MUI_EV_CHANGED` when the user flips it. */
mui_obj_t *mui_toggle_create(mui_obj_t *parent);
/* Sets the state. It doesn't send an event. */
void mui_toggle_set(mui_obj_t *o, bool on);
/* Returns the state, or false if `o` isn't a toggle. */
bool mui_toggle_on(const mui_obj_t *o);
#endif

#if MUI_USE_CHECKBOX
bool mui_is_checkbox(const mui_obj_t *o);
/* Keeps the `text` pointer, so the string must outlive the checkbox. */
mui_obj_t *mui_checkbox_create(mui_obj_t *parent, const char *text);
/* Sets the state. It doesn't send an event. */
void mui_checkbox_set(mui_obj_t *o, bool checked);
/* Returns the state, or false if `o` isn't a checkbox. */
bool mui_checkbox_checked(const mui_obj_t *o);
/* Plays `frames` from unchecked (first) to checked (last). The array must
 * outlive the checkbox. */
void mui_checkbox_set_animation(mui_obj_t *o, const mui_image_t *frames, uint8_t count, uint16_t frame_ms);
#endif

#if MUI_USE_RADIO
bool mui_is_radio(const mui_obj_t *o);
/* Radio buttons with the same parent and group number exclude each other.
 * Keeps the `text` pointer. */
mui_obj_t *mui_radio_create(mui_obj_t *parent, const char *text, uint8_t group);
/* Selects this radio button and clears the others in its group. */
void mui_radio_select(mui_obj_t *o);
/* Returns true if this radio button is the selected one. */
bool mui_radio_selected(const mui_obj_t *o);
#endif

#if MUI_USE_TEXTFIELD
bool mui_is_textfield(const mui_obj_t *o);
/* `capacity` is the buffer size in bytes, including the terminating NUL. */
mui_obj_t *mui_textfield_create(mui_obj_t *parent, uint16_t capacity);
/* Replaces the text with a copy of `text`, cut to fit the buffer. */
void mui_textfield_set(mui_obj_t *o, const char *text);
/* Returns the text, or "" if `o` isn't a text field. The pointer is valid
 * until the field is deleted. */
const char *mui_textfield_text(const mui_obj_t *o);

#endif
#if MUI_USE_TEXTAREA
/* A multi-line text box. It wraps long lines at spaces, and breaks lines at
 * Enter. It handles typing, Backspace, Delete, the arrow keys, Home, and End,
 * and it scrolls to keep the caret in view. The user can also drag to scroll
 * it, or use the wheel. `capacity` is the size of the text buffer in bytes,
 * including the terminator. */
bool mui_is_textarea(const mui_obj_t *o);
mui_obj_t *mui_textarea_create(mui_obj_t *parent, uint16_t capacity);
/* Replaces the text with a copy of `text`, cut to fit the buffer. */
void mui_textarea_set(mui_obj_t *o, const char *text);
/* Returns the text, or "" if `o` isn't a text area. */
const char *mui_textarea_text(const mui_obj_t *o);
/* Sets the caret as a byte offset into the text, and scrolls to show it. The
 * offset moves back to the start of a character if it points into one. */
void mui_textarea_set_caret(mui_obj_t *o, uint16_t offset);
/* Returns the caret as a byte offset into the text. */
uint16_t mui_textarea_caret(const mui_obj_t *o);
/* Text that shows while the text area is empty. The string isn't copied. */
void mui_textarea_set_placeholder(mui_obj_t *o, const char *text);
#if MUI_USE_STYLES
/* Adds pixels after every character and between lines, on top of the style's
 * spacing. Both can be negative. */
void mui_textarea_set_spacing(mui_obj_t *o, int8_t letter, int8_t line);
#endif
#endif

#if MUI_USE_LISTBOX
bool mui_is_listbox(const mui_obj_t *o);
/* Creates a list of text rows that scrolls. It sends `MUI_EV_CHANGED` when the
 * user selects another row, and `MUI_EV_CLICKED` for a tap or Enter on a row. */
mui_obj_t *mui_listbox_create(mui_obj_t *parent);
/* Keeps the `items` array and strings, so they must outlive the list. */
void mui_listbox_set_items(mui_obj_t *o, const char *const *items, uint16_t count);
/* Selects a row and scrolls to show it. An index that is out of range does
 * nothing. It doesn't send an event. */
void mui_listbox_select(mui_obj_t *o, int16_t index);
/* Returns the selected index, or -1 for none. */
int16_t mui_listbox_selected(const mui_obj_t *o);
#endif

#if MUI_USE_COMBOBOX
bool mui_is_combobox(const mui_obj_t *o);
/* Creates a box that shows one item and opens a list as a popup. It sends
 * `MUI_EV_CHANGED` when the user picks an item. It needs the list box widget. */
mui_obj_t *mui_combobox_create(mui_obj_t *parent);
/* Keeps the `items` array and strings, so they must outlive the combo box.
 * It clears the selection. */
void mui_combobox_set_items(mui_obj_t *o, const char *const *items, uint16_t count);
/* Selects an item. -1 selects none. */
void mui_combobox_select(mui_obj_t *o, int16_t index);
/* Returns the selected index, or -1 for none. */
int16_t mui_combobox_selected(const mui_obj_t *o);
#endif

#if MUI_USE_SCROLLBAR
bool mui_is_scrollbar(const mui_obj_t *o);
/* The scrollbar is vertical when it is taller than it is wide. Its value
 * ranges from 0 to `total - page`. */
mui_obj_t *mui_scrollbar_create(mui_obj_t *parent);
/* Sets the size of the content (`total`) and of the part in view (`page`). */
void mui_scrollbar_set_range(mui_obj_t *o, int16_t total, int16_t page);
/* Sets the value, limited to the range. It doesn't send an event. */
void mui_scrollbar_set(mui_obj_t *o, int16_t value);
/* Returns the value, or 0 if `o` isn't a scrollbar. */
int16_t mui_scrollbar_value(const mui_obj_t *o);
#endif

#if MUI_USE_TOOLTIP
bool mui_is_tooltip(const mui_obj_t *o);
/* Shows `text` after the pointer rests on `target`. Delete it with
 * `mui_obj_delete()`. Keeps the `text` pointer. */
mui_obj_t *mui_tooltip_create(mui_obj_t *target, const char *text, uint16_t delay_ms);
#endif

#if MUI_USE_GRID
/* A positive track size is a number of pixels. `MUI_FR(n)` takes n shares of
 * the space that remains. */
#define MUI_FR(n) ((int16_t)-(n))
typedef enum {
    MUI_ALIGN_FILL, MUI_ALIGN_CENTER, MUI_ALIGN_LEFT, MUI_ALIGN_RIGHT, MUI_ALIGN_TOP,
    MUI_ALIGN_BOTTOM, MUI_ALIGN_TOP_LEFT, MUI_ALIGN_TOP_RIGHT, MUI_ALIGN_BOTTOM_LEFT,
    MUI_ALIGN_BOTTOM_RIGHT
} mui_align_t;
bool mui_is_grid(const mui_obj_t *o);
/* Creates a grid that fills its parent, and keeps filling it when the parent's
 * size changes, until you call `mui_obj_set_size()` on the grid. The library
 * doesn't copy `rows` and `cols`, so they must outlive the grid. */
mui_obj_t *mui_grid_create(mui_obj_t *parent, const int16_t *rows, uint8_t nrows,
                           const int16_t *cols, uint8_t ncols);
/* Sets the space between tracks, in pixels. */
void mui_grid_set_gap(mui_obj_t *o, uint8_t gap);
/* Puts a child of a grid in a cell, or across several cells, with an
 * alignment inside that area. */
void mui_grid_place_span(mui_obj_t *child, uint8_t row, uint8_t col, uint8_t row_span,
                         uint8_t col_span, mui_align_t align);
/* Puts a child of a grid in one cell. */
void mui_grid_place(mui_obj_t *child, uint8_t row, uint8_t col, mui_align_t align);
#endif

#if MUI_USE_FLEX
/* ------------------------------------------------------------------ flex layout */

typedef enum { MUI_FLEX_ROW, MUI_FLEX_COLUMN } mui_flex_dir_t;

/* How the children share the main axis when none of them grows. */
typedef enum {
    MUI_FLEX_START, MUI_FLEX_CENTER, MUI_FLEX_END,
    MUI_FLEX_SPACE_BETWEEN,     /* Equal gaps between the children. */
    MUI_FLEX_SPACE_AROUND       /* Equal space around each child. */
} mui_flex_justify_t;

/* How the children sit across the main axis. */
typedef enum { MUI_FLEX_ALIGN_START, MUI_FLEX_ALIGN_CENTER, MUI_FLEX_ALIGN_END, MUI_FLEX_ALIGN_STRETCH } mui_flex_align_t;

/* Creates a container that lays its children out in a row or a column, in the
 * order that you created them. It fills its parent until you set its size. A
 * child's own size is its size along the main axis before it grows. Hidden
 * children take no space. */
mui_obj_t *mui_flex_create(mui_obj_t *parent, mui_flex_dir_t dir);
bool mui_is_flex(const mui_obj_t *o);

void mui_flex_set_gap(mui_obj_t *o, uint8_t gap);               /* Between children, and between lines. */
void mui_flex_set_padding(mui_obj_t *o, uint8_t padding);       /* Inside the container's edge. */
/* Sets how the children share the main axis. The default is `MUI_FLEX_START`. */
void mui_flex_set_justify(mui_obj_t *o, mui_flex_justify_t justify);
/* Sets how the children sit across the main axis. */
void mui_flex_set_align(mui_obj_t *o, mui_flex_align_t align);

/* Starts a new line when the next child doesn't fit. */
void mui_flex_set_wrap(mui_obj_t *o, bool wrap);

/* Sizes the container to fit its children. Growing has no effect then. It
 * turns off the container's fill-the-parent behavior. */
void mui_flex_set_autosize(mui_obj_t *o, bool autosize);

/* Sets how a child of a flex container behaves.
 *   grow:   0 keeps the child's size. Children with a grow value share the
 *           space that is left over, in proportion to their values.
 *   margin: space on every side of the child, in pixels.
 *   align:  overrides the container's alignment for this child, or
 *           `MUI_FLEX_SELF_AUTO`. */
#define MUI_FLEX_SELF_AUTO 0xFFu
void mui_flex_item(mui_obj_t *child, uint8_t grow, uint8_t margin, uint8_t align);
#endif

#if MUI_USE_ARC
/* A round dial or progress ring. The user can drag it to change the value.
 * Angles are in degrees, from 0 at the right (3 o'clock), growing clockwise. */
bool mui_is_arc(const mui_obj_t *o);
mui_obj_t *mui_arc_create(mui_obj_t *parent, int16_t min, int16_t max);
/* Sets the value, limited to the arc's range. It doesn't send an event. */
void mui_arc_set(mui_obj_t *o, int16_t value);
/* Returns the value, or 0 if `o` isn't an arc. */
int16_t mui_arc_value(const mui_obj_t *o);
/* Sets where the track starts and how far it sweeps. The default is a start of
 * 135 and a sweep of 270, which leaves a gap at the bottom. */
void mui_arc_set_angles(mui_obj_t *o, int16_t start, int16_t sweep);
/* Sets the thickness of the ring in pixels. */
void mui_arc_set_width(mui_obj_t *o, uint8_t width);
/* A read-only arc shows a value, without a knob, and ignores input. */
void mui_arc_set_readonly(mui_obj_t *o, bool readonly);
#endif

#if MUI_USE_SPINNER
/* A busy indicator: an arc that turns. It moves only while you call `mui_tick()`. */
bool mui_is_spinner(const mui_obj_t *o);
mui_obj_t *mui_spinner_create(mui_obj_t *parent);
/* Sets the time for one turn. The default is 1000 ms. */
void mui_spinner_set_period(mui_obj_t *o, uint16_t ms);
#endif

#if MUI_USE_ROLLER
/* A vertical picker. The selected item rests in the middle. Drag it, or use the
 * wheel or the up and down keys. It sends `MUI_EV_CHANGED` when the selection changes. */
bool mui_is_roller(const mui_obj_t *o);
mui_obj_t *mui_roller_create(mui_obj_t *parent);
/* Keeps the `items` array and strings, so they must outlive the roller. */
void mui_roller_set_items(mui_obj_t *o, const char *const *items, uint16_t count);
/* Selects an item. The library limits the index to the items. It doesn't
 * send an event. */
void mui_roller_select(mui_obj_t *o, int16_t index);
/* Returns the selected index, or -1 if the roller has no items. */
int16_t mui_roller_selected(const mui_obj_t *o);
#endif

#if MUI_USE_CHART
typedef enum { MUI_CHART_LINE, MUI_CHART_BAR } mui_chart_type_t;

/* A chart of up to `MUI_MAX_CHART_SERIES` data series, with `points` values
 * each. It needs 2 bytes of RAM for each point in each series. */
bool mui_is_chart(const mui_obj_t *o);
mui_obj_t *mui_chart_create(mui_obj_t *parent, uint16_t points, uint8_t series);
/* Chooses lines or bars. The default is lines. */
void mui_chart_set_type(mui_obj_t *o, mui_chart_type_t type);
/* Sets the values at the bottom and top of the chart. The default is 0 to 100. */
void mui_chart_set_range(mui_obj_t *o, int16_t min, int16_t max);
/* Draws this many horizontal lines. The default is none. */
void mui_chart_set_grid(mui_obj_t *o, uint8_t lines);
/* Sets the color of one series. */
void mui_chart_set_color(mui_obj_t *o, uint8_t series, mui_color_t color);
/* Adds a value at the right end, and moves the others one place to the left. */
void mui_chart_push(mui_obj_t *o, uint8_t series, int16_t value);
/* Sets one value in place. */
void mui_chart_set(mui_obj_t *o, uint8_t series, uint16_t index, int16_t value);
/* Returns one value, or 0 if the series or the index is out of range. */
int16_t mui_chart_value(const mui_obj_t *o, uint8_t series, uint16_t index);
#endif

#if MUI_USE_DIALOG
/* A modal message box with a title, a message, and a row of buttons. It needs
 * the label and button widgets. It opens as a popup in the middle of the screen.
 * Pressing a button sends `MUI_EV_CLICKED` and then deletes the dialog, so read
 * `mui_dialog_choice()` inside the callback. Esc closes it too, and with
 * `mui_tick()` running, that sends `MUI_EV_CLICKED` with a choice of -1.
 * The library copies the text. At most 6 buttons fit. */
bool mui_is_dialog(const mui_obj_t *o);
mui_obj_t *mui_dialog_create(const char *title, const char *message, const char *const *buttons, uint8_t count);
/* Returns the index of the button that closed the dialog, or -1. */
int8_t mui_dialog_choice(const mui_obj_t *o);
#endif

#if MUI_USE_TABVIEW
/* A row of tabs above pages. Each page is a panel that fills the area under the
 * tabs, so you add your widgets to the page. It needs the panel widget. Only
 * the selected page is visible. It sends `MUI_EV_CHANGED` when the user picks a tab. */
bool mui_is_tabview(const mui_obj_t *o);
/* Creates a tab view with no tabs. */
mui_obj_t *mui_tabview_create(mui_obj_t *parent);
/* Adds a tab and returns its page. Returns NULL, and adds nothing, when there
 * are `MUI_MAX_TABS` tabs or memory runs out. */
mui_obj_t *mui_tabview_add(mui_obj_t *o, const char *name);
/* Shows the page of a tab. It doesn't send an event. */
void mui_tabview_select(mui_obj_t *o, uint8_t index);
/* Returns the selected tab, or -1 if there are none. */
int16_t mui_tabview_selected(const mui_obj_t *o);
#endif

#if MUI_USE_KEYBOARD
/* An on-screen keyboard with letters, a shift key, digits, symbols, Backspace,
 * and Enter. It sends its keys with `mui_input_key()`, to whatever has the focus,
 * and it doesn't take the focus itself. Put it where you want it, and size it
 * with `mui_obj_set_size()`. The default size is 160 pixels wide. */
bool mui_is_keyboard(const mui_obj_t *o);
mui_obj_t *mui_keyboard_create(mui_obj_t *parent);
#endif

#if MUI_USE_SCROLLVIEW
bool mui_is_scrollview(const mui_obj_t *o);
/* Add children to the returned object. The user can drag or use the wheel to
 * scroll them. */
mui_obj_t *mui_scrollview_create(mui_obj_t *parent);
/* Scrolls to an offset in pixels, limited to the size of the content. */
void mui_scrollview_set_offset(mui_obj_t *o, int16_t x, int16_t y);
/* Returns the offset. Either output pointer can be NULL. While the content
 * bounces, y can be below 0 or past the last offset. */
void mui_scrollview_offset(const mui_obj_t *o, int16_t *x, int16_t *y);
#if MUI_USE_SCROLLBAR
/* Connects a scrollbar, so that each one follows the other. */
void mui_scrollview_set_bar(mui_obj_t *view, mui_obj_t *vertical_scrollbar);
#endif
#endif

#ifdef __cplusplus
}
#endif
#endif
