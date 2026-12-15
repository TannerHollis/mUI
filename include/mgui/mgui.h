/* mgui - a small UI library for microcontrollers. C99, integer only.
 *
 * One UI instance per program. All functions must be called from one context,
 * except the two *_done() functions, which are meant for interrupts. */
#ifndef MGUI_H
#define MGUI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mg_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ types */

typedef uint32_t mg_color_t;    /* 0x00RRGGBB, converted to the build format */
#define MG_RGB(r, g, b) (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))

typedef struct { int16_t x, y, w, h; } mg_rect_t;

#if MG_CFG_FORMAT == MG_FMT_MONO1
#define MG_BPP 1
#elif MG_CFG_FORMAT == MG_FMT_GRAY4
#define MG_BPP 4
#elif MG_CFG_FORMAT == MG_FMT_GRAY8
#define MG_BPP 8
#elif MG_CFG_FORMAT == MG_FMT_RGB565
#define MG_BPP 16
#elif MG_CFG_FORMAT == MG_FMT_RGB888
#define MG_BPP 24
#elif MG_CFG_FORMAT == MG_FMT_ARGB8888
#define MG_BPP 32
#else
#error "Unknown MG_CFG_FORMAT"
#endif

/* Bytes needed for one row of w pixels */
#define MG_STRIDE(w) ((((uint32_t)(w) * MG_BPP) + 7u) / 8u)

/* ----------------------------------------------------------------- memory */

void mg_set_allocator(void *(*alloc)(size_t, void *), void (*release)(void *, void *), void *ctx);
void *mg_malloc(size_t n);      /* returns zeroed memory, or NULL */
void mg_free(void *p);

/* --------------------------------------------------- 2D operations + hooks */

typedef struct {
    uint8_t *pixels;            /* MG_CFG_FORMAT */
    uint32_t stride;            /* bytes per row */
    int16_t w, h;
} mg_surface_t;

/* Optional 2D accelerator (DMA2D, PXP, blitter, ...).
 *
 * The rectangle is already clipped to dst. Return true if the operation was
 * taken (it may still be running), false to let the software path do it.
 * If a hook returns before finishing, wait() must block until it has. The
 * library calls wait() before the CPU touches pixels, before a source buffer
 * is reused and before a buffer is sent to the display. */
typedef struct {
    bool (*fill)(void *ctx, const mg_surface_t *dst, const mg_rect_t *r, mg_color_t color, uint8_t alpha);
    /* Opaque copy of pixels already in the build format. src points at the
     * first row; src_x is the first pixel within that row. */
    bool (*copy)(void *ctx, const mg_surface_t *dst, const mg_rect_t *r,
                 const uint8_t *src, uint32_t src_stride, int16_t src_x);
    /* Paint color through a 1/2/4/8-bit coverage mask (text, icons) */
    bool (*blend_mask)(void *ctx, const mg_surface_t *dst, const mg_rect_t *r,
                       const uint8_t *src, uint32_t src_stride, int16_t src_x,
                       uint8_t mask_bpp, mg_color_t color);
    /* Blend ARGB8888 source (bytes B,G,R,A) over dst */
    bool (*blend_argb)(void *ctx, const mg_surface_t *dst, const mg_rect_t *r,
                       const uint8_t *src, uint32_t src_stride, int16_t src_x);
    void (*wait)(void *ctx);
    void *ctx;
} mg_gfx_ops_t;

void mg_set_gfx_ops(const mg_gfx_ops_t *ops);   /* NULL = software only */

/* Usable on any surface, including your own buffers. All clip to dst.
 * copy() is safe for overlapping regions of one buffer in software; a hook
 * that cannot handle overlap should return false. */
void mg_2d_fill(const mg_surface_t *dst, mg_rect_t r, mg_color_t color, uint8_t alpha);
void mg_2d_copy(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t src_stride, int16_t src_x);
void mg_2d_blend_mask(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t src_stride,
                      int16_t src_x, uint8_t mask_bpp, mg_color_t color);
void mg_2d_blend_argb(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t src_stride, int16_t src_x);
void mg_2d_sync(void);

/* ------------------------------------------------- storage (asset stream) */

/* External, non memory-mapped storage (SPI flash, SD card, ...). */
typedef struct {
    /* Start reading len bytes at addr into dst and return at once. Call
     * mg_storage_read_done() when complete (typically from the DMA ISR).
     * Calling it from inside read_async is also allowed. */
    void (*read_async)(void *ctx, uint32_t addr, void *dst, uint32_t len);
    void (*idle)(void *ctx);    /* optional, called while waiting (e.g. WFI) */
    void *ctx;
} mg_storage_t;

/* buf_size is split into two halves so one can fill while the other is drawn */
bool mg_storage_init(const mg_storage_t *drv, uint32_t buf_size);
void mg_storage_read_done(void);

/* An asset lives either in addressable memory (mem) or in storage (addr) */
typedef struct {
    const uint8_t *mem;
    uint32_t addr;
} mg_asset_t;

#define MG_ASSET_MEM(p)  { (p), 0u }
#define MG_ASSET_EXT(a)  { NULL, (a) }

/* Image formats produced by mg_bake */
#define MG_IMG_NATIVE 0
#define MG_IMG_A1     1
#define MG_IMG_A2     2
#define MG_IMG_A4     4
#define MG_IMG_A8     8
#define MG_IMG_ARGB   32

/* ---------------------------------------------------------------- display */

typedef struct {
    int16_t width, height;
    uint16_t band_lines;        /* buffer size = MG_STRIDE(width) * band_lines */
    bool double_buffer;         /* draw the next band while one is being sent  */
    bool shared_bus;            /* display and storage use the same bus        */
    /* Start sending one band. pixels stays valid until
     * mg_display_flush_done() is called (typically from the DMA ISR).
     * Rows are MG_STRIDE(area->w) bytes apart. */
    void (*flush)(void *ctx, const mg_rect_t *area, const uint8_t *pixels, uint32_t len);
    void (*idle)(void *ctx);    /* optional */
    void *ctx;
} mg_display_t;

bool mg_init(const mg_display_t *display);
void mg_deinit(void);
void mg_display_flush_done(void);

/* Draw at most one band. Returns true while there is more to do; never blocks
 * on the display, so it can live in a main loop. */
bool mg_refresh_step(void);
/* Draw everything that is invalid and wait for the last transfer */
void mg_refresh(void);

/* ----------------------------------------------------------------- canvas */

typedef struct {
    mg_surface_t surf;
    int16_t ox, oy;             /* screen position of surf pixel (0,0) */
    mg_rect_t clip;             /* screen coordinates */
} mg_canvas_t;

typedef struct { mg_asset_t asset; } mg_font_t;
typedef struct { mg_asset_t asset; } mg_image_t;

#define MG_FONT_MEM(p)   { MG_ASSET_MEM(p) }
#define MG_FONT_EXT(a)   { MG_ASSET_EXT(a) }
#define MG_IMAGE_MEM(p)  { MG_ASSET_MEM(p) }
#define MG_IMAGE_EXT(a)  { MG_ASSET_EXT(a) }

/* All coordinates are screen coordinates; drawing is clipped */
void mg_draw_fill(mg_canvas_t *c, mg_rect_t r, mg_color_t color);
void mg_draw_frame(mg_canvas_t *c, mg_rect_t r, mg_color_t color);
void mg_draw_round(mg_canvas_t *c, mg_rect_t r, int16_t radius, mg_color_t color);
void mg_draw_line(mg_canvas_t *c, int16_t x0, int16_t y0, int16_t x1, int16_t y1, mg_color_t color);
/* Solid arrow head in a box; dir: 0 up, 1 right, 2 down, 3 left */
void mg_draw_arrow(mg_canvas_t *c, mg_rect_t r, int dir, mg_color_t color);
void mg_draw_image(mg_canvas_t *c, int16_t x, int16_t y, const mg_image_t *img, mg_color_t tint);
/* Draws UTF-8 text with its top-left corner at x,y. Returns the width. */
int16_t mg_draw_text(mg_canvas_t *c, int16_t x, int16_t y, const mg_font_t *font,
                     const char *text, mg_color_t color);
int16_t mg_text_width(const mg_font_t *font, const char *text);
int16_t mg_font_height(const mg_font_t *font);
bool mg_image_size(const mg_image_t *img, int16_t *w, int16_t *h);

/* ------------------------------------------------------------------ style */

typedef struct {
    mg_color_t background, surface, control, accent, accent_hover, text, disabled;
    uint8_t radius;
    const mg_font_t *font;      /* default font */
} mg_style_t;

mg_style_t *mg_style(void);     /* edit in place, then mg_invalidate_all() */

/* ---------------------------------------------------------------- objects */

typedef struct mg_obj mg_obj_t;

typedef enum {
    MG_EV_CLICKED,
    MG_EV_CHANGED,              /* value, check state or selection */
    MG_EV_SUBMIT                /* enter pressed in a text field   */
} mg_event_t;

typedef void (*mg_event_cb_t)(mg_obj_t *obj, mg_event_t ev, void *user);

/* Internal input messages delivered to widget classes */
typedef enum { MG_IN_PRESS, MG_IN_DRAG, MG_IN_RELEASE, MG_IN_WHEEL, MG_IN_KEY } mg_in_type_t;
typedef struct {
    mg_in_type_t type;
    int16_t x, y;               /* screen coordinates */
    int16_t dx, dy;             /* drag delta, or wheel in dy */
    uint32_t key;
    bool inside;                /* release happened over the object */
    int16_t travel;             /* drag: distance from the press point */
} mg_input_t;

#define MG_FOCUS_NONE   0
#define MG_FOCUS_CLICK  1       /* reacts to enter                  */
#define MG_FOCUS_ADJUST 2       /* enter lets an encoder change it  */

/* Implement one of these to make your own widget */
typedef struct {
    void (*draw)(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r);
    bool (*input)(mg_obj_t *o, const mg_input_t *in);   /* true = handled */
    void (*layout)(mg_obj_t *o);
    void (*tick)(mg_obj_t *o, uint32_t ms);
    void (*destroy)(mg_obj_t *o);
    uint8_t focus;              /* MG_FOCUS_* */
    void (*forget)(mg_obj_t *o, const mg_obj_t *dead);  /* drop references */
} mg_class_t;

#define MG_F_HIDDEN   0x01u
#define MG_F_DISABLED 0x02u
#define MG_F_PRESSED  0x04u
#define MG_F_HOVERED  0x08u
#define MG_F_FOCUSED  0x10u
#define MG_F_OVERLAY  0x20u     /* screen children only: drawn on top */

struct mg_obj {
    const mg_class_t *cls;
    mg_obj_t *parent, *child, *next;
    mg_event_cb_t cb;
    void *user;
    mg_rect_t rect;             /* relative to parent */
    uint8_t flags;
    uint8_t row, col, row_span, col_span, align;        /* grid placement */
};

extern const mg_class_t mg_plain_class;

mg_obj_t *mg_screen(void);
/* Allocates size bytes (struct starting with mg_obj_t) and links it to parent */
mg_obj_t *mg_obj_new(mg_obj_t *parent, const mg_class_t *cls, size_t size);
/* Do not delete an object from inside its own event callback */
void mg_obj_delete(mg_obj_t *o);
void mg_obj_set_pos(mg_obj_t *o, int16_t x, int16_t y);
void mg_obj_set_size(mg_obj_t *o, int16_t w, int16_t h);
void mg_obj_set_hidden(mg_obj_t *o, bool hidden);
void mg_obj_set_enabled(mg_obj_t *o, bool enabled);
void mg_obj_set_callback(mg_obj_t *o, mg_event_cb_t cb, void *user);
mg_rect_t mg_obj_screen_rect(const mg_obj_t *o);
void mg_obj_invalidate(mg_obj_t *o);
void mg_invalidate(mg_rect_t screen_rect);
void mg_invalidate_all(void);
void mg_request_layout(void);
void mg_emit(mg_obj_t *o, mg_event_t ev);
/* A popup draws above everything and gets input first */
void mg_popup_set(mg_obj_t *o);
void mg_focus(mg_obj_t *o);
mg_obj_t *mg_focused(void);

/* ------------------------------------------------------------------ input */

#define MG_KEY_BACKSPACE 8u
#define MG_KEY_ENTER     13u
#define MG_KEY_ESC       27u
#define MG_KEY_LEFT      0x110000u  /* above the Unicode range */
#define MG_KEY_RIGHT     0x110001u
#define MG_KEY_UP        0x110002u
#define MG_KEY_DOWN      0x110003u
#define MG_KEY_NEXT      0x110004u  /* move focus */
#define MG_KEY_PREV      0x110005u

void mg_input_pointer(int16_t x, int16_t y, bool pressed);  /* touch or mouse */
void mg_input_wheel(int16_t x, int16_t y, int16_t delta);
void mg_input_key(uint32_t key);
void mg_input_encoder(int16_t steps, bool button_clicked);

/* Call once per frame with elapsed milliseconds (animations, repeats) */
void mg_tick(uint32_t ms);

/* ---------------------------------------------------------------- widgets */
/* Constructors return NULL when out of memory; every setter accepts NULL. */

#if MG_USE_LABEL
typedef enum { MG_TEXT_LEFT, MG_TEXT_CENTER, MG_TEXT_RIGHT } mg_text_align_t;
mg_obj_t *mg_label_create(mg_obj_t *parent, const char *text);       /* copies text */
/* The label is sized to its text when created; later changes keep the size */
void mg_label_set_text(mg_obj_t *o, const char *text);
void mg_label_set_text_static(mg_obj_t *o, const char *text);       /* keeps pointer */
const char *mg_label_text(const mg_obj_t *o);
void mg_label_set_font(mg_obj_t *o, const mg_font_t *font);
void mg_label_set_align(mg_obj_t *o, mg_text_align_t align);
#endif

#if MG_USE_BUTTON
mg_obj_t *mg_button_create(mg_obj_t *parent, const char *text);
void mg_button_set_text(mg_obj_t *o, const char *text);
#endif

#if MG_USE_IMAGE
mg_obj_t *mg_image_create(mg_obj_t *parent, const mg_image_t *img);
void mg_image_set_source(mg_obj_t *o, const mg_image_t *img);
void mg_image_set_tint(mg_obj_t *o, mg_color_t tint);               /* mask images */
#endif

#if MG_USE_PANEL
mg_obj_t *mg_panel_create(mg_obj_t *parent);
void mg_panel_set_color(mg_obj_t *o, mg_color_t color);
#endif

#if MG_USE_SEPARATOR
mg_obj_t *mg_separator_create(mg_obj_t *parent);    /* orientation follows size */
#endif

#if MG_USE_PROGRESS
mg_obj_t *mg_progress_create(mg_obj_t *parent);
void mg_progress_set(mg_obj_t *o, int16_t percent);
#endif

#if MG_USE_SLIDER
mg_obj_t *mg_slider_create(mg_obj_t *parent, int16_t min, int16_t max);
void mg_slider_set(mg_obj_t *o, int16_t value);
int16_t mg_slider_value(const mg_obj_t *o);
#endif

#if MG_USE_TOGGLE
mg_obj_t *mg_toggle_create(mg_obj_t *parent);
void mg_toggle_set(mg_obj_t *o, bool on);
bool mg_toggle_on(const mg_obj_t *o);
#endif

#if MG_USE_CHECKBOX
mg_obj_t *mg_checkbox_create(mg_obj_t *parent, const char *text);   /* keeps pointer */
void mg_checkbox_set(mg_obj_t *o, bool checked);
bool mg_checkbox_checked(const mg_obj_t *o);
/* Frames from unchecked (first) to checked (last); array must stay valid */
void mg_checkbox_set_animation(mg_obj_t *o, const mg_image_t *frames, uint8_t count, uint16_t frame_ms);
#endif

#if MG_USE_RADIO
/* Radios that share a parent and group number are exclusive */
mg_obj_t *mg_radio_create(mg_obj_t *parent, const char *text, uint8_t group);
void mg_radio_select(mg_obj_t *o);
bool mg_radio_selected(const mg_obj_t *o);
#endif

#if MG_USE_TEXTFIELD
mg_obj_t *mg_textfield_create(mg_obj_t *parent, uint16_t capacity); /* bytes incl. NUL */
void mg_textfield_set(mg_obj_t *o, const char *text);
const char *mg_textfield_text(const mg_obj_t *o);
#endif

#if MG_USE_LISTBOX
mg_obj_t *mg_listbox_create(mg_obj_t *parent);
void mg_listbox_set_items(mg_obj_t *o, const char *const *items, uint16_t count);
void mg_listbox_select(mg_obj_t *o, int16_t index);
int16_t mg_listbox_selected(const mg_obj_t *o);                     /* -1 = none */
#endif

#if MG_USE_COMBOBOX
mg_obj_t *mg_combobox_create(mg_obj_t *parent);
void mg_combobox_set_items(mg_obj_t *o, const char *const *items, uint16_t count);
void mg_combobox_select(mg_obj_t *o, int16_t index);
int16_t mg_combobox_selected(const mg_obj_t *o);
#endif

#if MG_USE_SCROLLBAR
/* Vertical when taller than wide. value ranges over 0 .. total - page */
mg_obj_t *mg_scrollbar_create(mg_obj_t *parent);
void mg_scrollbar_set_range(mg_obj_t *o, int16_t total, int16_t page);
void mg_scrollbar_set(mg_obj_t *o, int16_t value);
int16_t mg_scrollbar_value(const mg_obj_t *o);
#endif

#if MG_USE_TOOLTIP
/* Shows text after the pointer rests on target. Delete with mg_obj_delete. */
mg_obj_t *mg_tooltip_create(mg_obj_t *target, const char *text, uint16_t delay_ms);
#endif

#if MG_USE_GRID
/* Track sizes: a positive value is pixels, MG_FR(n) takes n shares of the rest */
#define MG_FR(n) ((int16_t)-(n))
typedef enum {
    MG_ALIGN_FILL, MG_ALIGN_CENTER, MG_ALIGN_LEFT, MG_ALIGN_RIGHT, MG_ALIGN_TOP,
    MG_ALIGN_BOTTOM, MG_ALIGN_TOP_LEFT, MG_ALIGN_TOP_RIGHT, MG_ALIGN_BOTTOM_LEFT,
    MG_ALIGN_BOTTOM_RIGHT
} mg_align_t;
/* rows and cols are not copied */
mg_obj_t *mg_grid_create(mg_obj_t *parent, const int16_t *rows, uint8_t nrows,
                         const int16_t *cols, uint8_t ncols);
void mg_grid_set_gap(mg_obj_t *o, uint8_t gap);
void mg_grid_place_span(mg_obj_t *child, uint8_t row, uint8_t col, uint8_t row_span,
                        uint8_t col_span, mg_align_t align);
void mg_grid_place(mg_obj_t *child, uint8_t row, uint8_t col, mg_align_t align);
#endif

#if MG_USE_SCROLLVIEW
/* Add children to the returned object; drag or wheel to scroll them */
mg_obj_t *mg_scrollview_create(mg_obj_t *parent);
void mg_scrollview_set_offset(mg_obj_t *o, int16_t x, int16_t y);
void mg_scrollview_offset(const mg_obj_t *o, int16_t *x, int16_t *y);
#if MG_USE_SCROLLBAR
void mg_scrollview_set_bar(mg_obj_t *view, mg_obj_t *vertical_scrollbar);
#endif
#endif

#ifdef __cplusplus
}
#endif
#endif
