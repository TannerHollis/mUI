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

/* For each alignment, how many halves of the spare space go to the left of the child, and above it */
#define ALIGN(x, y) ((y) << 2 | (x))
static const uint8_t halves[] = {
    [MUI_ALIGN_CENTER] = ALIGN(1, 1), [MUI_ALIGN_LEFT] = ALIGN(0, 1), [MUI_ALIGN_RIGHT] = ALIGN(2, 1),
    [MUI_ALIGN_TOP] = ALIGN(1, 0), [MUI_ALIGN_BOTTOM] = ALIGN(1, 2), [MUI_ALIGN_TOP_LEFT] = ALIGN(0, 0),
    [MUI_ALIGN_TOP_RIGHT] = ALIGN(2, 0), [MUI_ALIGN_BOTTOM_LEFT] = ALIGN(0, 2), [MUI_ALIGN_BOTTOM_RIGHT] = ALIGN(2, 2),
};

static void layout(mui_obj_t *o)
{
    grid_t *g = (grid_t *)o;
    int16_t x[MUI_MAX_GRID + 1], y[MUI_MAX_GRID + 1];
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
            const int w = c->rect.w, h = c->rect.h;
            const int a = c->align <= MUI_ALIGN_BOTTOM_RIGHT ? halves[c->align] : ALIGN(1, 1);
            cx += (cw - w) * (a & 3) / 2;
            cy += (ch - h) * (a >> 2) / 2;
            cw = w;
            ch = h;
        }
        mui_obj_set_rect(c, cx, cy, cw, ch);
    }
}
static const mui_class_t cls = { .through = true, .layout = layout };

bool mui_is_grid(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_grid_create(mui_obj_t *parent, const int16_t *rows, uint8_t nrows, const int16_t *cols, uint8_t ncols)
{
    if (!parent || !rows || !cols || !nrows || !ncols || nrows > MUI_MAX_GRID || ncols > MUI_MAX_GRID)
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
