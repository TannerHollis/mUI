/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_CHART

typedef struct {
    mui_obj_t o;
    int16_t *data;              /* series after series */
    uint16_t points;
    uint8_t series, type, grid, colored;    /* `colored`: bit i is set if series i has its own color */
    int16_t min, max;
    mui_color_t color[MUI_CFG_CHART_SERIES_MAX];
} chart_t;

static int y_of(const chart_t *c, mui_rect_t r, int v)
{
    int span = c->max - c->min;
    if (v < c->min) v = c->min;
    if (v > c->max) v = c->max;
    return r.y + r.h - 1 - (span > 0 ? (int)((int32_t)(v - c->min) * (r.h - 1) / span) : 0);
}

static void draw(mui_obj_t *o, mui_canvas_t *cv, mui_rect_t r)
{
    chart_t *c = (chart_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    mui_draw_fill(cv, r, s->surface);
    mui_rect_t plot = mui_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2);
    mui_rect_t seen = plot;
    if (plot.w <= 0 || plot.h <= 0 || !mui_rect_intersect(&seen, cv->clip)) {
        mui_draw_frame(cv, r, s->control);
        return;
    }
    for (int g = 1; g <= c->grid; g++)
        mui_draw_fill(cv, mui_rect(plot.x, plot.y + (plot.h - 1) * g / (c->grid + 1), plot.w, 1), s->control);
    for (int k = 0; k < c->series; k++) {
        const int16_t *d = c->data + (size_t)k * c->points;
        mui_color_t color = (c->colored >> k) & 1u ? c->color[k] : k == 0 ? s->accent : k == 1 ? s->text : s->disabled;
        for (int i = 0; i < c->points; i++) {
            if (c->type == MUI_CHART_BAR) {
                int x0 = plot.x + i * plot.w / c->points, x1 = plot.x + (i + 1) * plot.w / c->points;
                int w = x1 - x0 - (x1 - x0 > 3 ? 1 : 0), y = y_of(c, plot, d[i]);
                mui_draw_fill(cv, mui_rect(x0, y, w, plot.y + plot.h - y), color);
            } else if (i > 0) {
                int xa = plot.x + (i - 1) * (plot.w - 1) / (c->points - 1), xb = plot.x + i * (plot.w - 1) / (c->points - 1);
                mui_draw_line(cv, (int16_t)xa, (int16_t)y_of(c, plot, d[i - 1]), (int16_t)xb, (int16_t)y_of(c, plot, d[i]), color);
            }
        }
    }
    mui_draw_frame(cv, r, s->control);
}

static void destroy(mui_obj_t *o) { mui_free(((chart_t *)o)->data); }
static const mui_class_t cls = { .through = true, .draw = draw, .destroy = destroy };

bool mui_is_chart(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_chart_create(mui_obj_t *parent, uint16_t points, uint8_t series)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(chart_t));
    if (!o) return NULL;
    chart_t *c = (chart_t *)o;
    c->points = points < 2 ? 2 : points;
    c->series = series < 1 ? 1 : series > MUI_CFG_CHART_SERIES_MAX ? MUI_CFG_CHART_SERIES_MAX : series;
    c->max = 100;
    c->data = (int16_t *)mui_malloc((size_t)c->points * c->series * sizeof(int16_t));
    if (!c->data) { mui_obj_delete(o); return NULL; }
    memset(c->data, 0, (size_t)c->points * c->series * sizeof(int16_t));
    mui_obj_set_size(o, 120, 60);
    return o;
}

#define CHART(o) chart_t *c = (chart_t *)(o); if (!mui_is_chart(o)) return

void mui_chart_set_type(mui_obj_t *o, mui_chart_type_t type) { CHART(o); c->type = (uint8_t)type; mui_obj_invalidate(o); }
void mui_chart_set_range(mui_obj_t *o, int16_t min, int16_t max)
{
    CHART(o);
    c->min = min;
    c->max = max > min ? max : min;
    mui_obj_invalidate(o);
}
void mui_chart_set_grid(mui_obj_t *o, uint8_t lines) { CHART(o); c->grid = lines; mui_obj_invalidate(o); }
void mui_chart_set_color(mui_obj_t *o, uint8_t series, mui_color_t color)
{
    CHART(o);
    if (series >= c->series) return;
    c->color[series] = color;
    c->colored = (uint8_t)(c->colored | (1u << series));
    mui_obj_invalidate(o);
}
void mui_chart_push(mui_obj_t *o, uint8_t series, int16_t value)
{
    CHART(o);
    if (series >= c->series) return;
    int16_t *d = c->data + (size_t)series * c->points;
    memmove(d, d + 1, (size_t)(c->points - 1) * sizeof(int16_t));
    d[c->points - 1] = value;
    mui_obj_invalidate(o);
}
void mui_chart_set(mui_obj_t *o, uint8_t series, uint16_t index, int16_t value)
{
    CHART(o);
    if (series >= c->series || index >= c->points) return;
    c->data[(size_t)series * c->points + index] = value;
    mui_obj_invalidate(o);
}
int16_t mui_chart_value(const mui_obj_t *o, uint8_t series, uint16_t index)
{
    const chart_t *c = (const chart_t *)o;
    if (!mui_is_chart(o) || series >= c->series || index >= c->points) return 0;
    return c->data[(size_t)series * c->points + index];
}

#else
typedef int mui_unused_t;
#endif
