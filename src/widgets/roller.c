#include "../mg_internal.h"

#if MG_USE_ROLLER

typedef struct {
    mg_obj_t o;
    const mg_font_t *font;
    const char *const *items;
    uint16_t count;
    int16_t selected;
    int32_t pos, target;        /* in pixels: item i is centered at i * row height */
    int16_t dragged;
} roller_t;

static int row_of(const roller_t *r) { return r->selected; }

/* Chooses an item, and starts to move it to the middle */
static void choose(mg_obj_t *o, int index)
{
    roller_t *r = (roller_t *)o;
    int16_t i = mg_clamp16(index, 0, r->count > 0 ? r->count - 1 : 0);
    r->target = (int32_t)i * mg_row_height();
    if (mg_ticks() == 0) r->pos = r->target;            /* nothing ticks: jump */
    mg_obj_invalidate(o);
    if (i != r->selected) {
        r->selected = i;
        mg_emit(o, MG_EV_CHANGED);
    }
}

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    roller_t *l = (roller_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    int h = mg_row_height(), mid = r.y + r.h / 2 - h / 2;
    mg_draw_fill(c, r, s->surface);
    mg_rect_t saved = c->clip, inner = mg_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2);
    if (!mg_rect_intersect(&inner, saved)) return;
    c->clip = inner;
    mg_draw_fill(c, mg_rect(r.x + 1, mid, r.w - 2, h), mg_widget_color(o, s->accent));
    for (int i = 0; i < l->count; i++) {
        int y = mid + i * h - (int)l->pos;
        if (y + h <= inner.y) continue;
        if (y >= inner.y + inner.h) break;
        bool middle = y > mid - h / 2 && y < mid + h / 2;      /* the row on the highlight */
        mg_draw_text_in(c, mg_rect(r.x + 1, y, r.w - 2, h), l->font, l->items[i],
                        middle ? s->surface : s->text, MG_TEXT_CENTER);
    }
    c->clip = saved;
    mg_draw_frame(c, r, mg_widget_color(o, (o->flags & MG_F_FOCUSED) ? s->accent : s->control));
}

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    roller_t *r = (roller_t *)o;
    int h = mg_row_height();
    switch (in->type) {
    case MG_IN_PRESS:
        r->dragged = 0;
        return true;
    case MG_IN_DRAG:
        r->dragged = mg_clamp16(r->dragged + (in->dy < 0 ? -in->dy : in->dy), 0, 1000);
        r->pos -= in->dy;
        if (r->pos < 0) r->pos = 0;
        if (r->pos > (int32_t)(r->count - 1) * h) r->pos = (int32_t)(r->count - 1) * h;
        mg_obj_invalidate(o);
        return true;
    case MG_IN_RELEASE:
        if (r->dragged < 4) {                           /* a tap on a row chooses it */
            mg_rect_t rr = mg_obj_screen_rect(o);
            int off = in->y - (rr.y + rr.h / 2);
            choose(o, row_of(r) + (off >= 0 ? (off + h / 2) / h : -((-off + h / 2) / h)));
        } else {
            choose(o, (int)((r->pos + h / 2) / h));
        }
        return true;
    case MG_IN_WHEEL:
        choose(o, row_of(r) - (in->dy > 0 ? 1 : -1));
        return true;
    case MG_IN_KEY:
        if (in->key == MG_KEY_UP || in->key == MG_KEY_LEFT) { choose(o, row_of(r) - 1); return true; }
        if (in->key == MG_KEY_DOWN || in->key == MG_KEY_RIGHT) { choose(o, row_of(r) + 1); return true; }
        return false;
    default:
        return false;
    }
}

static void tick(mg_obj_t *o, uint32_t ms)
{
    roller_t *r = (roller_t *)o;
    (void)ms;
    if (r->pos == r->target || (o->flags & MG_F_PRESSED)) return;
    int32_t step = (r->target - r->pos) / 4;
    if (!step) step = r->target > r->pos ? 1 : -1;
    r->pos += step;
    mg_obj_invalidate(o);
}
static const mg_class_t cls = { .draw = draw, .input = input, .tick = tick, .focus = MG_FOCUS_ADJUST,
                                .font_offset = offsetof(roller_t, font) };

bool mg_is_roller(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_roller_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(roller_t));
    if (!o) return NULL;
    mg_obj_set_size(o, 80, (int16_t)(3 * mg_row_height() + 2));
    return o;
}

void mg_roller_set_items(mg_obj_t *o, const char *const *items, uint16_t count)
{
    roller_t *r = (roller_t *)o;
    if (!mg_is_roller(o)) return;
    r->items = items;
    r->count = items ? count : 0;
    r->selected = mg_clamp16(r->selected, 0, r->count > 0 ? r->count - 1 : 0);
    r->pos = r->target = (int32_t)r->selected * mg_row_height();
    mg_obj_invalidate(o);
}

void mg_roller_select(mg_obj_t *o, int16_t index)
{
    roller_t *r = (roller_t *)o;
    if (!mg_is_roller(o)) return;
    r->selected = mg_clamp16(index, 0, r->count > 0 ? r->count - 1 : 0);
    r->pos = r->target = (int32_t)r->selected * mg_row_height();
    mg_obj_invalidate(o);
}

int16_t mg_roller_selected(const mg_obj_t *o)
{
    const roller_t *r = (const roller_t *)o;
    return mg_is_roller(o) && r->count ? r->selected : -1;
}

#else
typedef int mg_unused_t;
#endif
