/* SPDX-License-Identifier: Apache-2.0 */
/* A widget of your own: a level meter that draws a bar and turns magenta above
 * a limit. Chapter 12 of the guide explains it. */
#include <mui/mui.h>

#include <stdio.h>
#include <string.h>

/* A widget's structure starts with mui_obj_t. The library frees it with the object. */
typedef struct {
    mui_obj_t o;
    uint8_t value, limit;                   /* 0 to 100 */
} level_t;

static void level_draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const level_t *l = (const level_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    mui_rect_t bar = r;
    bar.w = (int16_t)(r.w * l->value / 100);
    mui_draw_fill(c, r, s->control);        /* the track */
    mui_draw_fill(c, bar, l->value > l->limit ? MUI_RGB(211, 54, 130) : s->accent);
}

static const mui_class_t level_class = { .draw = level_draw };

mui_obj_t *level_create(mui_obj_t *parent, uint8_t limit)
{
    mui_obj_t *o = mui_obj_new(parent, &level_class, sizeof(level_t));
    if (!o) return NULL;                    /* out of memory */
    ((level_t *)o)->limit = limit;          /* the rest is zero */
    mui_obj_set_size(o, 100, 12);
    return o;
}

void level_set(mui_obj_t *o, uint8_t value)
{
    if (!mui_obj_is(o, &level_class)) return;   /* another kind of object, or deleted, or NULL */
    level_t *l = (level_t *)o;
    if (value > 100) value = 100;
    if (value == l->value) return;          /* nothing to redraw */
    l->value = value;
    mui_obj_invalidate(o);
}

/* ---- a check on the PC, with a framebuffer in place of a display ---- */

#define W 120
#define H 20
static uint8_t frame[MUI_STRIDE(W) * H];

static uint32_t pixel(int x, int y)
{
    uint32_t v = 0;
    memcpy(&v, frame + (uint32_t)y * MUI_STRIDE(W) + (uint32_t)x * MUI_BPP / 8, MUI_BPP / 8);
    return v;
}

int main(void)
{
    static uint32_t screen_ram[512];
    const mui_config_t config = {
        .width = W, .height = H, .framebuffer = frame, .memory.screen = MUI_MEM(screen_ram),
    };
    if (!mui_begin(&config)) return 1;

    mui_obj_t *level = level_create(mui_screen(), 80);
    mui_obj_set_pos(level, 10, 4);
    level_set(level, 50);
    mui_refresh();
    uint32_t normal = pixel(20, 8), track = pixel(100, 8);

    level_set(level, 90);
    mui_refresh();
    uint32_t high = pixel(20, 8);

    level_set(mui_screen(), 10);            /* not a level meter: nothing happens */
    level_set(NULL, 10);
    mui_deinit();

    int ok = normal != track && high != normal && high != track;
    puts(ok ? "level meter: ok" : "level meter: wrong pixels");
    return ok ? 0 : 1;
}
