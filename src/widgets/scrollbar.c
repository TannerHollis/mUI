#include "../mg_internal.h"

#if MG_USE_SCROLLBAR

#define REPEAT_DELAY 300
#define REPEAT_RATE  60

typedef struct {
    mg_obj_t o;
    mg_obj_t *view;                 /* linked scroll view, if any */
    int16_t total, page, value;
    int16_t grab;                   /* pointer offset inside the thumb */
    int16_t timer;
    int8_t repeat;                  /* -1, 0, +1 while an arrow is held */
    bool dragging;
} bar_t;

typedef struct { int cap, track, thumb, pos; bool vertical; } geom_t;

static geom_t geom(const bar_t *b)
{
    geom_t g;
    g.vertical = b->o.rect.h >= b->o.rect.w;
    int len = g.vertical ? b->o.rect.h : b->o.rect.w;
    g.cap = g.vertical ? b->o.rect.w : b->o.rect.h;
    if (g.cap * 2 > len) g.cap = len / 2;
    g.track = len - 2 * g.cap;
    g.thumb = b->total > b->page ? (int)((int32_t)g.track * b->page / b->total) : g.track;
    if (g.thumb < 8) g.thumb = g.track < 8 ? g.track : 8;
    int range = b->total - b->page;
    g.pos = range > 0 ? (int)((int32_t)(g.track - g.thumb) * b->value / range) : 0;
    return g;
}

static void change(mg_obj_t *o, int32_t v)
{
    bar_t *b = (bar_t *)o;
    int range = b->total - b->page;
    int16_t value = mg_clamp16((int)v, 0, range > 0 ? range : 0);
    if (value == b->value) return;
    b->value = value;
    mg_obj_invalidate(o);
#if MG_USE_SCROLLVIEW
    if (b->view) {
        int16_t x;
        mg_scrollview_offset(b->view, &x, NULL);
        mg_scrollview_set_offset(b->view, x, value);
    }
#endif
    mg_emit(o, MG_EV_CHANGED);
}

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    bar_t *b = (bar_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    geom_t g = geom(b);
    mg_color_t accent = mg_widget_color(o, s->accent);
    mg_draw_fill(c, r, s->control);
    mg_rect_t a = mg_rect(r.x, r.y, g.cap, g.cap), z = a, t = r;
    if (g.vertical) {
        z.y = (int16_t)(r.y + r.h - g.cap);
        t = mg_rect(r.x + 2, r.y + g.cap + g.pos, r.w - 4, g.thumb);
    } else {
        z.x = (int16_t)(r.x + r.w - g.cap);
        t = mg_rect(r.x + g.cap + g.pos, r.y + 2, g.thumb, r.h - 4);
    }
    mg_draw_arrow(c, a, g.vertical ? 0 : 3, s->text);
    mg_draw_arrow(c, z, g.vertical ? 2 : 1, s->text);
    mg_draw_round(c, t, s->radius, accent);
}

static int step_size(const bar_t *b) { return b->page >= 10 ? b->page / 10 : 1; }

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    bar_t *b = (bar_t *)o;
    geom_t g = geom(b);
    mg_rect_t r = mg_obj_screen_rect(o);
    int p = g.vertical ? in->y - r.y : in->x - r.x;
    switch (in->type) {
    case MG_IN_PRESS:
        b->dragging = false;
        b->repeat = 0;
        if (p < g.cap || p >= g.cap + g.track) {
            b->repeat = p < g.cap ? -1 : 1;
            b->timer = REPEAT_DELAY;
            change(o, b->value + b->repeat * step_size(b));
        } else if (p >= g.cap + g.pos && p < g.cap + g.pos + g.thumb) {
            b->dragging = true;
            b->grab = (int16_t)(p - g.cap - g.pos);
        } else {
            change(o, b->value + (p < g.cap + g.pos ? -b->page : b->page));
        }
        return true;
    case MG_IN_DRAG:
        if (b->dragging && g.track > g.thumb)
            change(o, (int32_t)(p - g.cap - b->grab) * (b->total - b->page) / (g.track - g.thumb));
        return true;
    case MG_IN_RELEASE:
        b->repeat = 0;
        b->dragging = false;
        return true;
    case MG_IN_WHEEL:
        change(o, b->value - in->dy * step_size(b));
        return true;
    default:
        if (in->key == MG_KEY_UP || in->key == MG_KEY_LEFT) { change(o, b->value - step_size(b)); return true; }
        if (in->key == MG_KEY_DOWN || in->key == MG_KEY_RIGHT) { change(o, b->value + step_size(b)); return true; }
        return false;
    }
}
static void tick(mg_obj_t *o, uint32_t ms)
{
    bar_t *b = (bar_t *)o;
    if (!b->repeat || !(o->flags & MG_F_PRESSED)) return;
    int32_t t = b->timer - (int32_t)(ms > 1000 ? 1000 : ms);
    while (t <= 0) {
        change(o, b->value + b->repeat * step_size(b));
        t += REPEAT_RATE;
    }
    b->timer = (int16_t)t;
}
static void forget(mg_obj_t *o, const mg_obj_t *dead)
{
    if (((bar_t *)o)->view == dead) ((bar_t *)o)->view = NULL;
}
static const mg_class_t cls = { .draw = draw, .input = input, .tick = tick, .forget = forget, .focus = MG_FOCUS_ADJUST };

bool mg_is_scrollbar(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_scrollbar_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(bar_t));
    if (!o) return NULL;
    ((bar_t *)o)->total = 100;
    ((bar_t *)o)->page = 10;
    mg_obj_set_size(o, 16, 100);
    return o;
}
void mg_scrollbar_set_range(mg_obj_t *o, int16_t total, int16_t page)
{
    bar_t *b = (bar_t *)o;
    if (!mg_is_scrollbar(o) || (b->total == total && b->page == page)) return;
    b->total = total;
    b->page = page;
    b->value = mg_clamp16(b->value, 0, total > page ? total - page : 0);
    mg_obj_invalidate(o);
}
void mg_scrollbar_set(mg_obj_t *o, int16_t value)
{
    bar_t *b = (bar_t *)o;
    if (!mg_is_scrollbar(o)) return;
    int16_t v = mg_clamp16(value, 0, b->total > b->page ? b->total - b->page : 0);
    if (v == b->value) return;
    b->value = v;
    mg_obj_invalidate(o);
}
int16_t mg_scrollbar_value(const mg_obj_t *o) { return mg_is_scrollbar(o) ? ((const bar_t *)o)->value : 0; }
void mg_scrollbar_link(mg_obj_t *bar, mg_obj_t *view) { if (mg_is_scrollbar(bar)) ((bar_t *)bar)->view = view; }

#else
typedef int mg_unused_t;
#endif
