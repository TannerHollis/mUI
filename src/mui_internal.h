/* SPDX-License-Identifier: Apache-2.0 */
#ifndef MUI_INTERNAL_H
#define MUI_INTERNAL_H

#include <string.h>

#include "mui/mui.h"

/* ------------------------------------------------------------------ start-up */

/* The parts of `mui_begin()`, which fills in what they need. */
typedef struct {
    int16_t width, height;      /* The first members are those of `mui_config_t`. */
    uint16_t band_lines;
    bool double_buffer, shared_bus;
    void (*flush)(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len);
    void (*idle)(void *ctx);
    void (*abort)(void *ctx);
    void *ctx;
    uint32_t timeout_ms;
    uint8_t x_align, y_align;
    void (*frame_start)(void *ctx);
    void (*frame_done)(void *ctx);
    uint8_t *framebuffer;
    uint8_t *bands[2];          /* NULL to allocate them */
    void *work;                 /* for images; NULL to allocate it */
    uint32_t work_size;
} mui_display_t;
bool mui_init(const mui_display_t *display);
void mui_set_allocator(void *(*alloc)(size_t n, uint8_t kind, void *ctx),
                       void (*release)(void *p, uint8_t kind, void *ctx), void *ctx);
void mui_set_clock(uint32_t (*now_ms)(void));
void mui_set_error_handler(mui_error_cb_t handler, void *user);
bool mui_storage_init(const mui_storage_t *drv, void *buf, uint32_t buf_size);   /* a NULL `buf` is allocated */
#if MUI_USE_FONT_CACHE
bool mui_font_cache_init(void *buffer, uint32_t size);
#endif
#if MUI_USE_SCAN
typedef struct {
    int16_t width, height;
    void *work;
    uint32_t work_size;
} mui_scan_t;
bool mui_scan_init(const mui_scan_t *scan);
#endif

static inline int16_t mui_min16(int a, int b) { return (int16_t)(a < b ? a : b); }
static inline int16_t mui_max16(int a, int b) { return (int16_t)(a > b ? a : b); }
int16_t mui_clamp16(int v, int lo, int hi);

static inline mui_rect_t mui_rect(int x, int y, int w, int h)
{
    mui_rect_t r;
    r.x = (int16_t)x; r.y = (int16_t)y; r.w = (int16_t)w; r.h = (int16_t)h;
    return r;
}

/* Cuts `r` to the part that is also in `with`. Returns false if nothing is left. Use
 * `mui_rect_intersect()`. This copy is for the two calls that run for every span of a shape,
 * because each inlined copy costs about 100 bytes. */
static inline bool mui_rect_cut(mui_rect_t *r, mui_rect_t with)
{
    int x0 = r->x > with.x ? r->x : with.x;
    int y0 = r->y > with.y ? r->y : with.y;
    int x1 = mui_min16(r->x + r->w, with.x + with.w);
    int y1 = mui_min16(r->y + r->h, with.y + with.h);
    *r = mui_rect(x0, y0, x1 > x0 ? x1 - x0 : 0, y1 > y0 ? y1 - y0 : 0);
    return r->w > 0 && r->h > 0;
}

bool mui_rect_intersect(mui_rect_t *r, mui_rect_t with);
bool mui_rect_has(mui_rect_t r, int x, int y);
uint32_t mui_isqrt(uint32_t v);

static inline uint16_t mui_rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t mui_rd32(const uint8_t *p) { return (uint32_t)mui_rd16(p) | ((uint32_t)mui_rd16(p + 2) << 16); }

/* Objects that are hidden or deleted take no part in drawing or input. */
#define MUI_F_GONE (MUI_F_HIDDEN | MUI_F_DEAD)

/* system services (mui_sys.c) */
void mui_report(mui_error_t error);
bool mui_has_clock(void);
void *mui_align(void *buf, uint32_t *size);
uint32_t mui_now(void);
bool mui_timed_out(uint32_t start, uint32_t timeout_ms);

/* `mui_draw_fill()` for four numbers. It saves each caller from building a rectangle. */
void mui_draw_fill_at(mui_canvas_t *c, int x, int y, int w, int h, mui_color_t color);

/* 2D operations that have no accelerator hook */
/* Draws palette-indexed pixels. `pal` holds 4-byte entries (0x00RRGGBB, little
 * endian). Indices equal to `transparent` are skipped; pass -1 for none. */
void mui_2d_blit_indexed(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t stride,
                         int16_t src_x, uint8_t index_bpp, const uint8_t *pal, int transparent);
/* Blends native pixels over dst. Each source row holds `px_stride` bytes of
 * pixels followed by one alpha byte per pixel. */
void mui_2d_blend_native_a(const mui_surface_t *dst, mui_rect_t r, const uint8_t *src, uint32_t stride,
                           int16_t src_x, uint32_t px_stride);
uint32_t mui_crc32(uint32_t crc, const uint8_t *p, uint32_t n);

/* asset access */
void mui_asset_read(const mui_asset_t *a, uint32_t offset, void *dst, uint32_t len);
void mui_storage_wait(void);
void mui_storage_deinit(void);
/* Stream `rows` rows of row_len bytes, stride apart, in buffer-sized chunks */
typedef struct {
    const mui_asset_t *asset;
    uint32_t offset, stride, row_len;
    int rows_left;          /* not yet handed to the caller */
    int pending_rows;       /* rows in the chunk being read ahead */
    int half;
} mui_stream_t;
void mui_stream_begin(mui_stream_t *s, const mui_asset_t *a, uint32_t offset, uint32_t stride,
                      uint32_t row_len, int rows);
/* Returns the next chunk and its row count and row pitch, or NULL at the end */
const uint8_t *mui_stream_next(mui_stream_t *s, int *rows, uint32_t *pitch);
uint32_t mui_stream_capacity(void);     /* largest row_len that can be streamed */

/* time, in milliseconds added up by mui_tick() */
uint32_t mui_ticks(void);
void mui_time_add(uint32_t ms);

/* colors */
mui_color_t mui_color_mix(mui_color_t a, mui_color_t b, uint32_t t); /* t is 0 to 255 */

#if MUI_USE_ANIM
void mui_anim_tick(uint32_t ms);
void mui_anim_reset(void);
#endif

#if MUI_USE_FLICK
/* Flick scrolling. Call `mui_kin_press()` when a press starts, and
 * `mui_kin_drag()` with the finger's movement on each drag. When the finger
 * lifts, `mui_kin_release()` returns true if the content keeps moving. Then
 * `mui_kin_step()` returns how many pixels to move on each tick, with the same
 * sign as the finger's movement. Call `mui_kin_stop()` when the content hits an
 * end.
 *
 * A widget whose offset runs from 0 to `max` uses `mui_kin_pull()` for a drag and
 * `mui_kin_tick()` for a tick instead. They return the new offset, and they bounce
 * at the ends. `page` is the visible height, and `held` is true while the finger
 * holds the widget. */
typedef struct {
    int32_t v;                  /* pixels per second, times 256 */
    int32_t rem;
    uint32_t t_last;
    int16_t acc;
    bool flinging;
    bool over;                  /* past an end */
} mui_kinetic_t;
void mui_kin_press(mui_kinetic_t *k);
void mui_kin_drag(mui_kinetic_t *k, int dy);
bool mui_kin_release(mui_kinetic_t *k);
int mui_kin_step(mui_kinetic_t *k, uint32_t ms);
void mui_kin_stop(mui_kinetic_t *k);
int16_t mui_kin_pull(mui_kinetic_t *k, int pos, int max, int page, int dy);
int16_t mui_kin_tick(mui_kinetic_t *k, int pos, int max, int page, uint32_t ms, bool held);
#endif

/* font cache (mui_image.c) */
void mui_font_cache_release(void);

/* display */
void mui_display_wait(void);
bool mui_display_busy(void);
bool mui_display_shared_bus(void);
int16_t mui_display_width(void);
int16_t mui_display_height(void);

#if MUI_USE_SCAN
/* video output (mui_scan.c) */
void mui_display_scan(int16_t w, int16_t h);
void mui_display_forget_dirty(void);
void mui_scan_deinit(void);
bool mui_scan_unguarded(void);          /* the application doesn't hold the objects */
bool mui_scan_drawing(void);
#endif
/* The driver's work buffer, which images draw with in place of the allocator
 * (mui_image.c). */
void mui_image_work(void *buf, uint32_t size);
#if MUI_USE_IMG_RLE
void mui_rle_forget(void);
#endif

/* shared by widgets */
char *mui_strdup(const char *s);
void mui_draw_text_in(mui_canvas_t *c, mui_rect_t r, const mui_font_t *font, const char *text,
                      mui_color_t color, int align);   /* 0 left, 1 centre, 2 right */
mui_color_t mui_widget_color(const mui_obj_t *o, mui_color_t normal);
bool mui_is_disabled(const mui_obj_t *o);
bool mui_hovering(const mui_obj_t *target);
bool mui_is_held(const mui_obj_t *o);   /* the object has the press */
int16_t mui_row_height(void);
/* Clips the canvas to the part of `r` that shows. Returns false, and changes nothing, if there is
 * none. The caller saves the old clip, and puts it back. */
bool mui_clip(mui_canvas_t *c, mui_rect_t r);

/* Parts that several widgets share (mui_widget.c). Each exists only with one of its widgets. */
void mui_draw_well(const mui_obj_t *o, mui_canvas_t *c, mui_rect_t r);  /* the surface, in a frame that shows the focus */
/* The part of `r` inside of that frame */
static inline mui_rect_t mui_inside(mui_rect_t r) { return mui_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2); }
/* The input of a widget that only takes taps. A tap or the enter key calls `act`. */
bool mui_tap_input(mui_obj_t *o, const mui_input_t *in, void (*act)(mui_obj_t *o));
int mui_key_step(uint32_t key);         /* -1 for up and left, 1 for down and right, and 0 for another key */
int16_t mui_add_drag(int16_t dragged, int dy);                  /* how far a finger has moved, up to 1000 */
int mui_utf8_put(char *to, uint32_t key);                       /* writes what a key types: 0 to 4 bytes */
uint16_t mui_text_fit(char *to, const char *text, uint16_t cap);        /* cuts at a whole character. Returns the length */
void mui_blink(mui_obj_t *o, uint16_t *ms, bool *cursor, uint32_t passed);
/* A widget that holds a value in a range starts with these members: the slider and the arc. */
typedef struct { mui_obj_t o; int16_t min, max, value; } mui_ranged_t;
void mui_ranged_set(mui_obj_t *o, int16_t value);
int mui_ranged_part(const mui_obj_t *o, int size);                      /* the value's share of `size` */
/* The input, which is an event if the value changes. A press or a drag sets the value to the share that `part` is of `size`. */
bool mui_ranged_input(mui_obj_t *o, const mui_input_t *in, int32_t part, int32_t size);
/* A widget with a mark to the left of its text starts with these: the check box and the radio button. */
typedef struct { mui_obj_t o; const mui_font_t *font; const char *text; } mui_marked_t;
mui_obj_t *mui_marked_new(mui_obj_t *parent, const mui_class_t *cls, size_t size, const char *text);
mui_rect_t mui_marked_box(const mui_obj_t *o, mui_rect_t r);            /* where the mark goes in `r` */
void mui_marked_text(const mui_obj_t *o, mui_canvas_t *c, mui_rect_t r, int size);     /* `size`: of the mark */

#if MUI_USE_ARC || MUI_USE_SPINNER
/* Integer sine and cosine, in 1/4096, for angles in degrees. `mui_angle_of()`
 * returns the angle of a vector in degrees, from 0 to 359, with 0 at the right
 * and growing clockwise on screen. */
int mui_sin4096(int deg);
int mui_cos4096(int deg);
int mui_angle_of(int dx, int dy);
/* Fills a rectangle with a coverage from 0 to 255. Only the smooth arc uses it. */
void mui_draw_fill_alpha(mui_canvas_t *c, mui_rect_t r, mui_color_t color, uint8_t alpha);
#endif
void mui_scrollbar_link(mui_obj_t *bar, mui_obj_t *view);

/* object tree */
void mui_obj_set_rect(mui_obj_t *o, int x, int y, int w, int h);        /* the position and the size in one step */
void mui_tree_draw(mui_canvas_t *c);
void mui_tree_layout(void);

#endif
