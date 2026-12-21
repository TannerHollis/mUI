/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_CHECKBOX

typedef struct {
    mui_marked_t m;
    const mui_image_t *frames;
    uint16_t frame_ms, elapsed;
    uint8_t count, frame;
    bool checked;
} checkbox_t;

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    checkbox_t *b = (checkbox_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    const mui_rect_t box = mui_marked_box(o, r);
    const int size = box.w, x = box.x, y = box.y;
    if (b->frames) {
        mui_draw_image(c, (int16_t)x, (int16_t)y, &b->frames[b->frame], mui_widget_color(o, s->accent));
    } else {
        mui_draw_fill(c, box, s->surface);
        mui_draw_frame(c, box, mui_widget_color(o, s->accent));
        if (b->checked) {
            const int16_t xm = (int16_t)(x + size * 2 / 5);
            for (int i = 0; i < 2; i++) {
                const int16_t ym = (int16_t)(y + size * 7 / 10 + i);
                mui_draw_line(c, (int16_t)(x + size / 5), (int16_t)(y + size / 2 + i), xm, ym, s->text);
                mui_draw_line(c, xm, ym, (int16_t)(x + size * 4 / 5), (int16_t)(y + size / 4 + i), s->text);
            }
        }
    }
    mui_marked_text(o, c, r, size);
}
static void flip(mui_obj_t *o)
{
    checkbox_t *b = (checkbox_t *)o;
    b->checked = !b->checked;
    mui_obj_invalidate(o);
    mui_emit(o, MUI_EV_CHANGED);
}
static bool input(mui_obj_t *o, const mui_input_t *in) { return mui_tap_input(o, in, flip); }
static void tick(mui_obj_t *o, uint32_t ms)
{
    checkbox_t *b = (checkbox_t *)o;
    uint8_t target = b->checked && b->count ? (uint8_t)(b->count - 1) : 0;
    if (!b->frames || b->frame == target) { b->elapsed = 0; return; }
    uint32_t t = b->elapsed + ms;
    while (t >= b->frame_ms && b->frame != target) {
        t -= b->frame_ms;
        b->frame = (uint8_t)(b->frame < target ? b->frame + 1 : b->frame - 1);
        mui_obj_invalidate(o);
    }
    b->elapsed = (uint16_t)t;
}
static const mui_class_t cls = { .draw = draw, .input = input, .tick = tick, .focus = MUI_FOCUS_CLICK,
                                 .font_offset = offsetof(mui_marked_t, font) };

bool mui_is_checkbox(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_checkbox_create(mui_obj_t *parent, const char *text)
{
    return mui_marked_new(parent, &cls, sizeof(checkbox_t), text);
}
void mui_checkbox_set(mui_obj_t *o, bool checked)
{
    checkbox_t *b = (checkbox_t *)o;
    if (!mui_is_checkbox(o)) return;
    b->checked = checked;
    b->frame = checked && b->count ? (uint8_t)(b->count - 1) : 0;
    mui_obj_invalidate(o);
}
bool mui_checkbox_checked(const mui_obj_t *o) { return mui_is_checkbox(o) && ((const checkbox_t *)o)->checked; }
void mui_checkbox_set_animation(mui_obj_t *o, const mui_image_t *frames, uint8_t count, uint16_t frame_ms)
{
    checkbox_t *b = (checkbox_t *)o;
    if (!mui_is_checkbox(o)) return;
    b->frames = count ? frames : NULL;
    b->count = count;
    b->frame_ms = frame_ms ? frame_ms : 1;
    mui_checkbox_set(o, b->checked);
}

#else
typedef int mui_unused_t;
#endif
