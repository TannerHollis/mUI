#include "../mg_internal.h"

#if MG_USE_CHART

typedef struct {
    mg_obj_t o;
    int16_t *data;              /* series after series */
    uint16_t points;
    uint8_t series, type, grid, colored;    /* `colored`: bit i is set if series i has its own color */
    int16_t min, max;
    mg_color_t color[MG_CFG_CHART_SERIES_MAX];
} chart_t;

static int y_of(const chart_t *c, mg_rect_t r, int v)
{
    int span = c->max - c->min;
    if (v < c->min) v = c->min;
    if (v > c->max) v = c->max;
    return r.y + r.h - 1 - (span > 0 ? (int)((int32_t)(v - c->min) * (r.h - 1) / span) : 0);
}

static void draw(mg_obj_t *o, mg_canvas_t *cv, mg_rect_t r)
{
    chart_t *c = (chart_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    mg_draw_fill(cv, r, s->surface);
    mg_rect_t plot = mg_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2);
    mg_rect_t seen = plot;
    if (plot.w <= 0 || plot.h <= 0 || !mg_rect_intersect(&seen, cv->clip)) {
        mg_draw_frame(cv, r, s->control);
        return;
    }
    for (int g = 1; g <= c->grid; g++)
        mg_draw_fill(cv, mg_rect(plot.x, plot.y + (plot.h - 1) * g / (c->grid + 1), plot.w, 1), s->control);
    for (int k = 0; k < c->series; k++) {
        const int16_t *d = c->data + (size_t)k * c->points;
        mg_color_t color = (c->colored >> k) & 1u ? c->color[k] : k == 0 ? s->accent : k == 1 ? s->text : s->disabled;
        for (int i = 0; i < c->points; i++) {
            if (c->type == MG_CHART_BAR) {
                int x0 = plot.x + i * plot.w / c->points, x1 = plot.x + (i + 1) * plot.w / c->points;
                int w = x1 - x0 - (x1 - x0 > 3 ? 1 : 0), y = y_of(c, plot, d[i]);
                mg_draw_fill(cv, mg_rect(x0, y, w, plot.y + plot.h - y), color);
            } else if (i > 0) {
                int xa = plot.x + (i - 1) * (plot.w - 1) / (c->points - 1), xb = plot.x + i * (plot.w - 1) / (c->points - 1);
                mg_draw_line(cv, (int16_t)xa, (int16_t)y_of(c, plot, d[i - 1]), (int16_t)xb, (int16_t)y_of(c, plot, d[i]), color);
            }
        }
    }
    mg_draw_frame(cv, r, s->control);
}

static void destroy(mg_obj_t *o) { mg_free(((chart_t *)o)->data); }
static const mg_class_t cls = { .draw = draw, .destroy = destroy };

bool mg_is_chart(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_chart_create(mg_obj_t *parent, uint16_t points, uint8_t series)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(chart_t));
    if (!o) return NULL;
    chart_t *c = (chart_t *)o;
    c->points = points < 2 ? 2 : points;
    c->series = series < 1 ? 1 : series > MG_CFG_CHART_SERIES_MAX ? MG_CFG_CHART_SERIES_MAX : series;
    c->max = 100;
    c->data = (int16_t *)mg_malloc((size_t)c->points * c->series * sizeof(int16_t));
    if (!c->data) { mg_obj_delete(o); return NULL; }
    memset(c->data, 0, (size_t)c->points * c->series * sizeof(int16_t));
    mg_obj_set_size(o, 120, 60);
    return o;
}

#define CHART(o) chart_t *c = (chart_t *)(o); if (!mg_is_chart(o)) return

void mg_chart_set_type(mg_obj_t *o, mg_chart_type_t type) { CHART(o); c->type = (uint8_t)type; mg_obj_invalidate(o); }
void mg_chart_set_range(mg_obj_t *o, int16_t min, int16_t max)
{
    CHART(o);
    c->min = min;
    c->max = max > min ? max : min;
    mg_obj_invalidate(o);
}
void mg_chart_set_grid(mg_obj_t *o, uint8_t lines) { CHART(o); c->grid = lines; mg_obj_invalidate(o); }
void mg_chart_set_color(mg_obj_t *o, uint8_t series, mg_color_t color)
{
    CHART(o);
    if (series >= c->series) return;
    c->color[series] = color;
    c->colored = (uint8_t)(c->colored | (1u << series));
    mg_obj_invalidate(o);
}
void mg_chart_push(mg_obj_t *o, uint8_t series, int16_t value)
{
    CHART(o);
    if (series >= c->series) return;
    int16_t *d = c->data + (size_t)series * c->points;
    memmove(d, d + 1, (size_t)(c->points - 1) * sizeof(int16_t));
    d[c->points - 1] = value;
    mg_obj_invalidate(o);
}
void mg_chart_set(mg_obj_t *o, uint8_t series, uint16_t index, int16_t value)
{
    CHART(o);
    if (series >= c->series || index >= c->points) return;
    c->data[(size_t)series * c->points + index] = value;
    mg_obj_invalidate(o);
}
int16_t mg_chart_value(const mg_obj_t *o, uint8_t series, uint16_t index)
{
    const chart_t *c = (const chart_t *)o;
    if (!mg_is_chart(o) || series >= c->series || index >= c->points) return 0;
    return c->data[(size_t)series * c->points + index];
}

#else
typedef int mg_unused_t;
#endif
