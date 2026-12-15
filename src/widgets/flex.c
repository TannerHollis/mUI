#include "../mg_internal.h"

#if MG_USE_FLEX

/* A child keeps its flex settings in the fields that a grid uses for placement:
 * `row` is the grow weight, `col` is the margin, and `align` is the alignment
 * plus one (0 means use the container's). */
typedef struct {
    mg_obj_t o;
    uint8_t dir, gap, pad, justify, align;
#if MG_CFG_FLEX_WRAP
    bool wrap;
#endif
#if MG_CFG_FLEX_AUTOSIZE
    bool autosize;
#endif
} flex_t;

static bool is_flex_class(const mg_obj_t *o);     /* the class is defined below */

static bool is_item(const mg_obj_t *c) { return !(c->flags & MG_F_GONE); }

static mg_obj_t *next_item(mg_obj_t *c)
{
    while (c && !is_item(c)) c = c->next;
    return c;
}

static int main_of(bool col, const mg_obj_t *c) { return col ? c->rect.h : c->rect.w; }
static int cross_of(bool col, const mg_obj_t *c) { return col ? c->rect.w : c->rect.h; }
static int margin_of(const mg_obj_t *c) { return c->col; }

static void place(mg_obj_t *c, bool col, int main_pos, int cross_pos, int main_size, int cross_size)
{
    if (main_size < 0) main_size = 0;
    if (cross_size < 0) cross_size = 0;
    if (col) {
        mg_obj_set_pos(c, (int16_t)cross_pos, (int16_t)main_pos);
        mg_obj_set_size(c, (int16_t)cross_size, (int16_t)main_size);
    } else {
        mg_obj_set_pos(c, (int16_t)main_pos, (int16_t)cross_pos);
        mg_obj_set_size(c, (int16_t)main_size, (int16_t)cross_size);
    }
}

static void layout(mg_obj_t *o)
{
    flex_t *f = (flex_t *)o;
    bool col = f->dir == MG_FLEX_COLUMN;
    int pad = f->pad, gap = f->gap;

    /* a nested container that sizes itself must know its size first */
    for (mg_obj_t *c = o->child; c; c = c->next)
        if (is_flex_class(c) && is_item(c)) layout(c);

#if MG_CFG_FLEX_AUTOSIZE
    if (f->autosize) {
        int main = 0, cross = 0, n = 0;
        for (mg_obj_t *c = next_item(o->child); c; c = next_item(c->next), n++) {
            main += main_of(col, c) + 2 * margin_of(c);
            if (cross_of(col, c) + 2 * margin_of(c) > cross) cross = cross_of(col, c) + 2 * margin_of(c);
        }
        main += n > 1 ? gap * (n - 1) : 0;
        mg_obj_set_size(o, (int16_t)((col ? cross : main) + 2 * pad), (int16_t)((col ? main : cross) + 2 * pad));
    }
#endif

    int inner_main = (col ? o->rect.h : o->rect.w) - 2 * pad;
    int inner_cross = (col ? o->rect.w : o->rect.h) - 2 * pad;
    int line_start = pad;               /* where the next line begins across the main axis */
    mg_obj_t *c = next_item(o->child);

    while (c) {
        /* measure one line */
        int n = 0, used = 0, grow_sum = 0, line_cross = 0;
        mg_obj_t *end = c;
        for (; end; end = next_item(end->next)) {
            int need = main_of(col, end) + 2 * margin_of(end);
#if MG_CFG_FLEX_WRAP
            if (f->wrap && n > 0 && used + gap + need > inner_main) break;
#endif
            used += (n ? gap : 0) + need;
            grow_sum += end->row;
            if (cross_of(col, end) + 2 * margin_of(end) > line_cross) line_cross = cross_of(col, end) + 2 * margin_of(end);
            n++;
        }
        int single = 1;
#if MG_CFG_FLEX_WRAP
        single = !f->wrap;
#endif
        if (single) line_cross = inner_cross;

        int spare = inner_main - used;
        bool grows = spare > 0 && grow_sum > 0;
        int start_shift = 0, i = 0, pen = pad, grow_done = 0;
        if (!grows && spare > 0) {
            if (f->justify == MG_FLEX_CENTER) start_shift = spare / 2;
            else if (f->justify == MG_FLEX_END) start_shift = spare;
        }
        for (mg_obj_t *it = c; it != end; it = next_item(it->next), i++) {
            int m = margin_of(it), size = main_of(col, it), shift = start_shift;
            if (grows) {
                int before = spare * grow_done / grow_sum;
                grow_done += it->row;
                size += spare * grow_done / grow_sum - before;
            } else if (spare > 0 && f->justify == MG_FLEX_SPACE_BETWEEN) {
                shift = n > 1 ? spare * i / (n - 1) : 0;
            } else if (spare > 0 && f->justify == MG_FLEX_SPACE_AROUND) {
                shift = spare * (2 * i + 1) / (2 * n);
            }
            int csize = cross_of(col, it), cpos = m;
            int a = it->align ? it->align - 1 : f->align;
            if (a == MG_FLEX_ALIGN_STRETCH) csize = line_cross - 2 * m;
            else if (a == MG_FLEX_ALIGN_CENTER) cpos = (line_cross - csize) / 2;
            else if (a == MG_FLEX_ALIGN_END) cpos = line_cross - csize - m;
            pen += m;
            place(it, col, pen + shift, line_start + cpos, size, csize);
            pen += size + m + gap;
        }
        line_start += line_cross + gap;
        c = end;
    }
}

static const mg_class_t cls = { .layout = layout };

static bool is_flex_class(const mg_obj_t *o) { return o->cls == &cls; }
bool mg_is_flex(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_flex_create(mg_obj_t *parent, mg_flex_dir_t dir)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(flex_t));
    if (!o) return NULL;
    ((flex_t *)o)->dir = (uint8_t)dir;
    mg_obj_set_size(o, parent->rect.w, parent->rect.h);
    o->flags |= MG_F_FILL;      /* follows the parent until the size is set explicitly */
    return o;
}

#define SETTER(name, field, type) \
    void name(mg_obj_t *o, type v) \
    { \
        if (!mg_is_flex(o)) return; \
        ((flex_t *)o)->field = (uint8_t)v; \
        mg_request_layout(); \
    }

SETTER(mg_flex_set_gap, gap, uint8_t)
SETTER(mg_flex_set_padding, pad, uint8_t)
SETTER(mg_flex_set_justify, justify, mg_flex_justify_t)
SETTER(mg_flex_set_align, align, mg_flex_align_t)

#if MG_CFG_FLEX_WRAP
void mg_flex_set_wrap(mg_obj_t *o, bool wrap)
{
    if (!mg_is_flex(o)) return;
    ((flex_t *)o)->wrap = wrap;
    mg_request_layout();
}
#endif

#if MG_CFG_FLEX_AUTOSIZE
void mg_flex_set_autosize(mg_obj_t *o, bool autosize)
{
    if (!mg_is_flex(o)) return;
    ((flex_t *)o)->autosize = autosize;
    mg_request_layout();
}
#endif

void mg_flex_item(mg_obj_t *child, uint8_t grow, uint8_t margin, uint8_t align)
{
    if (!child || (child->flags & MG_F_DEAD)) return;
    child->row = grow;
    child->col = margin;
    child->align = align == MG_FLEX_SELF_AUTO ? 0 : (uint8_t)(align + 1u);
    mg_request_layout();
}

#else
typedef int mg_unused_t;
#endif
