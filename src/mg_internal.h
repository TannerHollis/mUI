#ifndef MG_INTERNAL_H
#define MG_INTERNAL_H

#include <string.h>

#include "mgui/mgui.h"

static inline int16_t mg_min16(int a, int b) { return (int16_t)(a < b ? a : b); }
static inline int16_t mg_max16(int a, int b) { return (int16_t)(a > b ? a : b); }
static inline int16_t mg_clamp16(int v, int lo, int hi) { return (int16_t)(v < lo ? lo : v > hi ? hi : v); }

static inline mg_rect_t mg_rect(int x, int y, int w, int h)
{
    mg_rect_t r;
    r.x = (int16_t)x; r.y = (int16_t)y; r.w = (int16_t)w; r.h = (int16_t)h;
    return r;
}

static inline bool mg_rect_intersect(mg_rect_t *r, mg_rect_t with)
{
    int x0 = r->x > with.x ? r->x : with.x;
    int y0 = r->y > with.y ? r->y : with.y;
    int x1 = mg_min16(r->x + r->w, with.x + with.w);
    int y1 = mg_min16(r->y + r->h, with.y + with.h);
    *r = mg_rect(x0, y0, x1 > x0 ? x1 - x0 : 0, y1 > y0 ? y1 - y0 : 0);
    return r->w > 0 && r->h > 0;
}

static inline bool mg_rect_has(mg_rect_t r, int x, int y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static inline uint16_t mg_rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t mg_rd32(const uint8_t *p) { return (uint32_t)mg_rd16(p) | ((uint32_t)mg_rd16(p + 2) << 16); }

/* Objects that are hidden or deleted take no part in drawing or input. */
#define MG_F_GONE (MG_F_HIDDEN | MG_F_DEAD)

/* system services (mg_sys.c) */
void mg_report(mg_error_t error);
bool mg_has_clock(void);
uint32_t mg_now(void);
bool mg_timed_out(uint32_t start, uint32_t timeout_ms);

/* 2D operations that have no accelerator hook */
/* Draws palette-indexed pixels. `pal` holds 4-byte entries (0x00RRGGBB, little
 * endian). Indices equal to `transparent` are skipped; pass -1 for none. */
void mg_2d_blit_indexed(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t stride,
                        int16_t src_x, uint8_t index_bpp, const uint8_t *pal, int transparent);
/* Blends native pixels over dst. Each source row holds `px_stride` bytes of
 * pixels followed by one alpha byte per pixel. */
void mg_2d_blend_native_a(const mg_surface_t *dst, mg_rect_t r, const uint8_t *src, uint32_t stride,
                          int16_t src_x, uint32_t px_stride);
uint32_t mg_crc32(uint32_t crc, const uint8_t *p, uint32_t n);

/* asset access */
void mg_asset_read(const mg_asset_t *a, uint32_t offset, void *dst, uint32_t len);
void mg_storage_wait(void);
void mg_storage_deinit(void);
/* Stream `rows` rows of row_len bytes, stride apart, in buffer-sized chunks */
typedef struct {
    const mg_asset_t *asset;
    uint32_t offset, stride, row_len;
    int rows_left;          /* not yet handed to the caller */
    int pending_rows;       /* rows in the chunk being read ahead */
    int half;
} mg_stream_t;
void mg_stream_begin(mg_stream_t *s, const mg_asset_t *a, uint32_t offset, uint32_t stride,
                     uint32_t row_len, int rows);
/* Returns the next chunk and its row count and row pitch, or NULL at the end */
const uint8_t *mg_stream_next(mg_stream_t *s, int *rows, uint32_t *pitch);
uint32_t mg_stream_capacity(void);      /* largest row_len that can be streamed */


/* time, in milliseconds added up by mg_tick() */
uint32_t mg_ticks(void);
void mg_time_add(uint32_t ms);

/* colors */
mg_color_t mg_color_mix(mg_color_t a, mg_color_t b, uint32_t t);    /* t is 0 to 255 */

#if MG_CFG_ANIM
void mg_anim_tick(uint32_t ms);
void mg_anim_reset(void);
#endif

#if MG_CFG_KINETIC
/* Flick scrolling. Call `mg_kin_press()` when a press starts, and
 * `mg_kin_drag()` with the finger's movement on each drag. When the finger
 * lifts, `mg_kin_release()` returns true if the content keeps moving. Then
 * `mg_kin_step()` returns how many pixels to move on each tick, with the same
 * sign as the finger's movement. Call `mg_kin_stop()` when the content hits an
 * end. */
typedef struct {
    int32_t v;                  /* pixels per second, times 256 */
    int32_t rem;
    uint32_t t_last;
    int16_t acc;
    bool flinging;
} mg_kinetic_t;
void mg_kin_press(mg_kinetic_t *k);
void mg_kin_drag(mg_kinetic_t *k, int dy);
bool mg_kin_release(mg_kinetic_t *k);
int mg_kin_step(mg_kinetic_t *k, uint32_t ms);
void mg_kin_stop(mg_kinetic_t *k);
#endif

/* font cache (mg_image.c) */
void mg_font_cache_release(void);

/* display */
void mg_display_wait(void);
bool mg_display_busy(void);
bool mg_display_shared_bus(void);
int16_t mg_display_width(void);
int16_t mg_display_height(void);

/* shared by widgets */
char *mg_strdup(const char *s);
void mg_draw_text_in(mg_canvas_t *c, mg_rect_t r, const mg_font_t *font, const char *text,
                     mg_color_t color, int align);     /* 0 left, 1 centre, 2 right */
mg_color_t mg_widget_color(const mg_obj_t *o, mg_color_t normal);
bool mg_is_disabled(const mg_obj_t *o);
bool mg_hovering(const mg_obj_t *target);
int16_t mg_row_height(void);

#if MG_USE_ARC || MG_USE_SPINNER
/* Integer sine and cosine, in 1/4096, for angles in degrees. `mg_angle_of()`
 * returns the angle of a vector in degrees, from 0 to 359, with 0 at the right
 * and growing clockwise on screen. */
int mg_sin4096(int deg);
int mg_cos4096(int deg);
int mg_angle_of(int dx, int dy);
/* Fills a rectangle with a coverage from 0 to 255. Only the smooth arc uses it. */
void mg_draw_fill_alpha(mg_canvas_t *c, mg_rect_t r, mg_color_t color, uint8_t alpha);
#endif
void mg_scrollbar_link(mg_obj_t *bar, mg_obj_t *view);

/* object tree */
void mg_tree_draw(mg_canvas_t *c);
void mg_tree_layout(void);

#endif
