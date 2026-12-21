/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_FLEX

/* A child keeps its flex settings in the fields that a grid uses for placement:
 * `row` is the grow weight, `col` is the margin, and `align` is the alignment
 * plus one (0 means use the container's). */
typedef struct {
    mui_obj_t o;
    uint8_t dir, gap, pad, justify, align;
    bool wrap;
    bool autosize;
} flex_t;

static bool is_flex_class(const mui_obj_t *o);    /* the class is defined below */

static bool is_item(const mui_obj_t *c) { return !(c->flags & MUI_F_GONE); }

static mui_obj_t *next_item(mui_obj_t *c)
{
    while (c && !is_item(c)) c = c->next;
    return c;
}

/* An item's width, or its height */
static int size_of(const mui_obj_t *c, bool height) { return height ? c->rect.h : c->rect.w; }
/* The same with its margins */
static int room_of(const mui_obj_t *c, bool height) { return size_of(c, height) + 2 * c->col; }

static void place(mui_obj_t *c, bool col, int main_pos, int cross_pos, int main_size, int cross_size)
{
    if (main_size < 0) main_size = 0;
    if (cross_size < 0) cross_size = 0;
    if (col) mui_obj_set_rect(c, cross_pos, main_pos, cross_size, main_size);
    else mui_obj_set_rect(c, main_pos, cross_pos, main_size, cross_size);
}

static void layout(mui_obj_t *o)
{
    flex_t *f = (flex_t *)o;
    bool col = f->dir == MUI_FLEX_COLUMN;
    int pad = f->pad, gap = f->gap;

    /* a nested container that sizes itself must know its size first */
    for (mui_obj_t *c = o->child; c; c = c->next)
        if (is_flex_class(c) && is_item(c)) layout(c);

    if (f->autosize) {
        int main = 0, cross = 0, n = 0;
        for (mui_obj_t *c = next_item(o->child); c; c = next_item(c->next), n++) {
            const int across = room_of(c, !col);
            main += room_of(c, col);
            if (across > cross) cross = across;
        }
        main += n > 1 ? gap * (n - 1) : 0;
        mui_obj_set_size(o, (int16_t)((col ? cross : main) + 2 * pad), (int16_t)((col ? main : cross) + 2 * pad));
    }

    int inner_main = size_of(o, col) - 2 * pad;
    int inner_cross = size_of(o, !col) - 2 * pad;
    int line_start = pad;               /* where the next line begins across the main axis */
    mui_obj_t *c = next_item(o->child);

    while (c) {
        /* measure one line */
        int n = 0, used = 0, grow_sum = 0, line_cross = 0;
        mui_obj_t *end = c;
        for (; end; end = next_item(end->next)) {
            const int need = room_of(end, col), across = room_of(end, !col);
            if (f->wrap && n > 0 && used + gap + need > inner_main) break;
            used += (n ? gap : 0) + need;
            grow_sum += end->row;
            if (across > line_cross) line_cross = across;
            n++;
        }
        if (!f->wrap) line_cross = inner_cross;

        int spare = inner_main - used;
        bool grows = spare > 0 && grow_sum > 0;
        int start_shift = 0, i = 0, pen = pad, grow_done = 0;
        if (!grows && spare > 0) {
            if (f->justify == MUI_FLEX_CENTER) start_shift = spare / 2;
            else if (f->justify == MUI_FLEX_END) start_shift = spare;
        }
        for (mui_obj_t *it = c; it != end; it = next_item(it->next), i++) {
            int m = it->col, size = size_of(it, col), shift = start_shift;
            if (grows) {
                int before = spare * grow_done / grow_sum;
                grow_done += it->row;
                size += spare * grow_done / grow_sum - before;
            } else if (spare > 0 && f->justify == MUI_FLEX_SPACE_BETWEEN) {
                shift = n > 1 ? spare * i / (n - 1) : 0;
            } else if (spare > 0 && f->justify == MUI_FLEX_SPACE_AROUND) {
                shift = spare * (2 * i + 1) / (2 * n);
            }
            int csize = size_of(it, !col), cpos = m;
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

/* Every setting is one byte */
static void set(mui_obj_t *o, size_t at, uint8_t v)
{
    if (!mui_is_flex(o)) return;
    ((uint8_t *)o)[at] = v;
    mui_request_layout();
}

void mui_flex_set_gap(mui_obj_t *o, uint8_t v) { set(o, offsetof(flex_t, gap), v); }
void mui_flex_set_padding(mui_obj_t *o, uint8_t v) { set(o, offsetof(flex_t, pad), v); }
void mui_flex_set_justify(mui_obj_t *o, mui_flex_justify_t v) { set(o, offsetof(flex_t, justify), (uint8_t)v); }
void mui_flex_set_align(mui_obj_t *o, mui_flex_align_t v) { set(o, offsetof(flex_t, align), (uint8_t)v); }
void mui_flex_set_wrap(mui_obj_t *o, bool wrap) { set(o, offsetof(flex_t, wrap), wrap); }
void mui_flex_set_autosize(mui_obj_t *o, bool autosize) { set(o, offsetof(flex_t, autosize), autosize); }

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
