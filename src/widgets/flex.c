/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_FLEX

/* A child keeps its flex settings in the fields that a grid uses for placement:
 * `row` is the grow weight, `col` is the margin, and `align` is the alignment
 * plus one (0 means use the container's). */
typedef struct {
    mui_obj_t o;
    uint8_t dir, gap, pad, justify, align;
#if MUI_CFG_FLEX_WRAP
    bool wrap;
#endif
#if MUI_CFG_FLEX_AUTOSIZE
    bool autosize;
#endif
} flex_t;

static bool is_flex_class(const mui_obj_t *o);    /* the class is defined below */

static bool is_item(const mui_obj_t *c) { return !(c->flags & MUI_F_GONE); }

static mui_obj_t *next_item(mui_obj_t *c)
{
    while (c && !is_item(c)) c = c->next;
    return c;
}

static int main_of(bool col, const mui_obj_t *c) { return col ? c->rect.h : c->rect.w; }
static int cross_of(bool col, const mui_obj_t *c) { return col ? c->rect.w : c->rect.h; }
static int margin_of(const mui_obj_t *c) { return c->col; }

static void place(mui_obj_t *c, bool col, int main_pos, int cross_pos, int main_size, int cross_size)
{
    if (main_size < 0) main_size = 0;
    if (cross_size < 0) cross_size = 0;
    if (col) {
        mui_obj_set_pos(c, (int16_t)cross_pos, (int16_t)main_pos);
        mui_obj_set_size(c, (int16_t)cross_size, (int16_t)main_size);
    } else {
        mui_obj_set_pos(c, (int16_t)main_pos, (int16_t)cross_pos);
        mui_obj_set_size(c, (int16_t)main_size, (int16_t)cross_size);
    }
}

static void layout(mui_obj_t *o)
{
    flex_t *f = (flex_t *)o;
    bool col = f->dir == MUI_FLEX_COLUMN;
    int pad = f->pad, gap = f->gap;

    /* a nested container that sizes itself must know its size first */
    for (mui_obj_t *c = o->child; c; c = c->next)
        if (is_flex_class(c) && is_item(c)) layout(c);

#if MUI_CFG_FLEX_AUTOSIZE
    if (f->autosize) {
        int main = 0, cross = 0, n = 0;
        for (mui_obj_t *c = next_item(o->child); c; c = next_item(c->next), n++) {
            main += main_of(col, c) + 2 * margin_of(c);
            if (cross_of(col, c) + 2 * margin_of(c) > cross) cross = cross_of(col, c) + 2 * margin_of(c);
        }
        main += n > 1 ? gap * (n - 1) : 0;
        mui_obj_set_size(o, (int16_t)((col ? cross : main) + 2 * pad), (int16_t)((col ? main : cross) + 2 * pad));
    }
#endif

    int inner_main = (col ? o->rect.h : o->rect.w) - 2 * pad;
    int inner_cross = (col ? o->rect.w : o->rect.h) - 2 * pad;
    int line_start = pad;               /* where the next line begins across the main axis */
    mui_obj_t *c = next_item(o->child);

    while (c) {
        /* measure one line */
        int n = 0, used = 0, grow_sum = 0, line_cross = 0;
        mui_obj_t *end = c;
        for (; end; end = next_item(end->next)) {
            int need = main_of(col, end) + 2 * margin_of(end);
#if MUI_CFG_FLEX_WRAP
            if (f->wrap && n > 0 && used + gap + need > inner_main) break;
#endif
            used += (n ? gap : 0) + need;
            grow_sum += end->row;
            if (cross_of(col, end) + 2 * margin_of(end) > line_cross) line_cross = cross_of(col, end) + 2 * margin_of(end);
            n++;
        }
        int single = 1;
#if MUI_CFG_FLEX_WRAP
        single = !f->wrap;
#endif
        if (single) line_cross = inner_cross;

        int spare = inner_main - used;
        bool grows = spare > 0 && grow_sum > 0;
        int start_shift = 0, i = 0, pen = pad, grow_done = 0;
        if (!grows && spare > 0) {
            if (f->justify == MUI_FLEX_CENTER) start_shift = spare / 2;
            else if (f->justify == MUI_FLEX_END) start_shift = spare;
        }
        for (mui_obj_t *it = c; it != end; it = next_item(it->next), i++) {
            int m = margin_of(it), size = main_of(col, it), shift = start_shift;
            if (grows) {
                int before = spare * grow_done / grow_sum;
                grow_done += it->row;
                size += spare * grow_done / grow_sum - before;
            } else if (spare > 0 && f->justify == MUI_FLEX_SPACE_BETWEEN) {
                shift = n > 1 ? spare * i / (n - 1) : 0;
            } else if (spare > 0 && f->justify == MUI_FLEX_SPACE_AROUND) {
                shift = spare * (2 * i + 1) / (2 * n);
            }
            int csize = cross_of(col, it), cpos = m;
            int a = it->align ? it->align - 1 : f->align;
            if (a == MUI_FLEX_ALIGN_STRETCH) csize = line_cross - 2 * m;
            else if (a == MUI_FLEX_ALIGN_CENTER) cpos = (line_cross - csize) / 2;
            else if (a == MUI_FLEX_ALIGN_END) cpos = line_cross - csize - m;
            pen += m;
            place(it, col, pen + shift, line_start + cpos, size, csize);
            pen += size + m + gap;
        }
        line_start += line_cross + gap;
        c = end;
    }
}

static const mui_class_t cls = { .through = true, .layout = layout };

static bool is_flex_class(const mui_obj_t *o) { return o->cls == &cls; }
bool mui_is_flex(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_flex_create(mui_obj_t *parent, mui_flex_dir_t dir)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(flex_t));
    if (!o) return NULL;
    ((flex_t *)o)->dir = (uint8_t)dir;
    mui_obj_set_size(o, parent->rect.w, parent->rect.h);
    o->flags |= MUI_F_FILL;     /* follows the parent until the size is set explicitly */
    return o;
}

#define SETTER(name, field, type) \
    void name(mui_obj_t *o, type v) \
    { \
        if (!mui_is_flex(o)) return; \
        ((flex_t *)o)->field = (uint8_t)v; \
        mui_request_layout(); \
    }

SETTER(mui_flex_set_gap, gap, uint8_t)
SETTER(mui_flex_set_padding, pad, uint8_t)
SETTER(mui_flex_set_justify, justify, mui_flex_justify_t)
SETTER(mui_flex_set_align, align, mui_flex_align_t)

#if MUI_CFG_FLEX_WRAP
void mui_flex_set_wrap(mui_obj_t *o, bool wrap)
{
    if (!mui_is_flex(o)) return;
    ((flex_t *)o)->wrap = wrap;
    mui_request_layout();
}
#endif

#if MUI_CFG_FLEX_AUTOSIZE
void mui_flex_set_autosize(mui_obj_t *o, bool autosize)
{
    if (!mui_is_flex(o)) return;
    ((flex_t *)o)->autosize = autosize;
    mui_request_layout();
}
#endif

void mui_flex_item(mui_obj_t *child, uint8_t grow, uint8_t margin, uint8_t align)
{
    if (!child || (child->flags & MUI_F_DEAD)) return;
    child->row = grow;
    child->col = margin;
    child->align = align == MUI_FLEX_SELF_AUTO ? 0 : (uint8_t)(align + 1u);
    mui_request_layout();
}

#else
typedef int mui_unused_t;
#endif
