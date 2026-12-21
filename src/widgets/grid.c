/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_GRID

typedef struct {
    mui_obj_t o;
    const int16_t *rows, *cols;
    uint8_t nrows, ncols, gap;
} grid_t;

/* start[i] is the offset of track i; start[n] is one gap past the end */
static void tracks(const int16_t *size, int n, int total, int gap, int16_t *start)
{
    int32_t fixed = 0, weight = 0, before_fixed = 0, before_weight = 0;
    for (int i = 0; i < n; i++) {
        if (size[i] >= 0) fixed += size[i];
        else weight -= size[i];
    }
    int32_t spare = total - fixed - gap * (n - 1);
    if (spare < 0) spare = 0;
    for (int i = 0; i <= n; i++) {
        /* cumulative rounding, so shares add up with no lost pixels */
        start[i] = (int16_t)(before_fixed + (weight ? spare * before_weight / weight : 0) + gap * i);
        if (i == n) break;
        if (size[i] >= 0) before_fixed += size[i];
        else before_weight -= size[i];
    }
}

static void layout(mui_obj_t *o)
{
    grid_t *g = (grid_t *)o;
    int16_t x[MUI_CFG_GRID_MAX + 1], y[MUI_CFG_GRID_MAX + 1];
    tracks(g->cols, g->ncols, o->rect.w, g->gap, x);
    tracks(g->rows, g->nrows, o->rect.h, g->gap, y);
    for (mui_obj_t *c = o->child; c; c = c->next) {
        int col = c->col < g->ncols ? c->col : g->ncols - 1;
        int row = c->row < g->nrows ? c->row : g->nrows - 1;
        int ce = col + (c->col_span ? c->col_span : 1), re = row + (c->row_span ? c->row_span : 1);
        if (ce > g->ncols) ce = g->ncols;
        if (re > g->nrows) re = g->nrows;
        int cx = x[col], cy = y[row], cw = x[ce] - g->gap - cx, ch = y[re] - g->gap - cy;
        if (c->align != MUI_ALIGN_FILL) {
            int w = c->rect.w, h = c->rect.h, a = c->align;
            bool left = a == MUI_ALIGN_LEFT || a == MUI_ALIGN_TOP_LEFT || a == MUI_ALIGN_BOTTOM_LEFT;
            bool right = a == MUI_ALIGN_RIGHT || a == MUI_ALIGN_TOP_RIGHT || a == MUI_ALIGN_BOTTOM_RIGHT;
            bool top = a == MUI_ALIGN_TOP || a == MUI_ALIGN_TOP_LEFT || a == MUI_ALIGN_TOP_RIGHT;
            bool bottom = a == MUI_ALIGN_BOTTOM || a == MUI_ALIGN_BOTTOM_LEFT || a == MUI_ALIGN_BOTTOM_RIGHT;
            cx += left ? 0 : right ? cw - w : (cw - w) / 2;
            cy += top ? 0 : bottom ? ch - h : (ch - h) / 2;
            cw = w;
            ch = h;
        }
        mui_obj_set_pos(c, (int16_t)cx, (int16_t)cy);
        mui_obj_set_size(c, (int16_t)cw, (int16_t)ch);
    }
}
static const mui_class_t cls = { .through = true, .layout = layout };

bool mui_is_grid(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_grid_create(mui_obj_t *parent, const int16_t *rows, uint8_t nrows, const int16_t *cols, uint8_t ncols)
{
    if (!parent || !rows || !cols || !nrows || !ncols || nrows > MUI_CFG_GRID_MAX || ncols > MUI_CFG_GRID_MAX)
        return NULL;
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(grid_t));
    if (!o) return NULL;
    grid_t *g = (grid_t *)o;
    g->rows = rows;
    g->cols = cols;
    g->nrows = nrows;
    g->ncols = ncols;
    mui_obj_set_size(o, parent->rect.w, parent->rect.h);
    o->flags |= MUI_F_FILL;     /* follows the parent until the size is set explicitly */
    return o;
}
void mui_grid_set_gap(mui_obj_t *o, uint8_t gap)
{
    if (!mui_is_grid(o)) return;
    ((grid_t *)o)->gap = gap;
    mui_request_layout();
}
void mui_grid_place_span(mui_obj_t *c, uint8_t row, uint8_t col, uint8_t row_span, uint8_t col_span, mui_align_t align)
{
    if (!c || (c->flags & MUI_F_DEAD)) return;
    c->row = row;
    c->col = col;
    c->row_span = row_span;
    c->col_span = col_span;
    c->align = (uint8_t)align;
    mui_request_layout();
}
void mui_grid_place(mui_obj_t *child, uint8_t row, uint8_t col, mui_align_t align)
{
    mui_grid_place_span(child, row, col, 1, 1, align);
}

#else
typedef int mui_unused_t;
#endif
