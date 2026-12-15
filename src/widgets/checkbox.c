#include "../mg_internal.h"

#if MG_USE_CHECKBOX

typedef struct {
    mg_obj_t o;
    const mg_font_t *font;
    const char *text;
    const mg_image_t *frames;
    uint16_t frame_ms, elapsed;
    uint8_t count, frame;
    bool checked;
} checkbox_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    checkbox_t *b = (checkbox_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    int size = mg_font_height(s->font);
    int x = r.x + 2, y = r.y + (r.h - size) / 2;
    if (b->frames) {
        mg_draw_image(c, (int16_t)x, (int16_t)y, &b->frames[b->frame], mg_widget_color(o, s->accent));
    } else {
        mg_draw_fill(c, mg_rect(x, y, size, size), s->surface);
        mg_draw_frame(c, mg_rect(x, y, size, size), mg_widget_color(o, s->accent));
        if (b->checked)
            for (int i = 0; i < 2; i++) {
                mg_draw_line(c, (int16_t)(x + size / 5), (int16_t)(y + size / 2 + i), (int16_t)(x + size * 2 / 5),
                             (int16_t)(y + size * 7 / 10 + i), s->text);
                mg_draw_line(c, (int16_t)(x + size * 2 / 5), (int16_t)(y + size * 7 / 10 + i),
                             (int16_t)(x + size * 4 / 5), (int16_t)(y + size / 4 + i), s->text);
            }
    }
    mg_draw_text_in(c, mg_rect(x + size + 6, r.y, r.w - size - 8, r.h), b->font, b->text, s->text, 0);
}
static bool input(mg_obj_t *o, const mg_input_t *in)
{
    if (in->type == MG_IN_PRESS) return true;
    if ((in->type == MG_IN_RELEASE && in->inside) || (in->type == MG_IN_KEY && in->key == MG_KEY_ENTER)) {
        checkbox_t *b = (checkbox_t *)o;
        b->checked = !b->checked;
        mg_obj_invalidate(o);
        mg_emit(o, MG_EV_CHANGED);
        return true;
    }
    return false;
}
static void tick(mg_obj_t *o, uint32_t ms)
{
    checkbox_t *b = (checkbox_t *)o;
    uint8_t target = b->checked && b->count ? (uint8_t)(b->count - 1) : 0;
    if (!b->frames || b->frame == target) { b->elapsed = 0; return; }
    uint32_t t = b->elapsed + ms;
    while (t >= b->frame_ms && b->frame != target) {
        t -= b->frame_ms;
        b->frame = (uint8_t)(b->frame < target ? b->frame + 1 : b->frame - 1);
        mg_obj_invalidate(o);
    }
    b->elapsed = (uint16_t)t;
}
static const mg_class_t cls = { .draw = draw, .input = input, .tick = tick, .focus = MG_FOCUS_CLICK,
                                .font_offset = offsetof(checkbox_t, font) };

bool mg_is_checkbox(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_checkbox_create(mg_obj_t *parent, const char *text)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(checkbox_t));
    if (!o) return NULL;
    ((checkbox_t *)o)->text = text;
    mg_obj_set_size(o, (int16_t)(mg_font_height(mg_style()->font) + mg_text_width(mg_style()->font, text) + 12),
                    mg_row_height());
    return o;
}
void mg_checkbox_set(mg_obj_t *o, bool checked)
{
    checkbox_t *b = (checkbox_t *)o;
    if (!mg_is_checkbox(o)) return;
    b->checked = checked;
    b->frame = checked && b->count ? (uint8_t)(b->count - 1) : 0;
    mg_obj_invalidate(o);
}
bool mg_checkbox_checked(const mg_obj_t *o) { return mg_is_checkbox(o) && ((const checkbox_t *)o)->checked; }
void mg_checkbox_set_animation(mg_obj_t *o, const mg_image_t *frames, uint8_t count, uint16_t frame_ms)
{
    checkbox_t *b = (checkbox_t *)o;
    if (!mg_is_checkbox(o)) return;
    b->frames = count ? frames : NULL;
    b->count = count;
    b->frame_ms = frame_ms ? frame_ms : 1;
    mg_checkbox_set(o, b->checked);
}

#else
typedef int mg_unused_t;
#endif
