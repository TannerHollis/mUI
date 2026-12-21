/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_TEXTAREA

typedef struct {
    mui_obj_t o;
    const mui_font_t *font;
    char *text;
    const char *placeholder;
    uint16_t cap, len, caret, blink;
    int16_t scroll, dragged;
    bool cursor;
#if MUI_USE_STYLES
    int8_t letter, line;
#endif
#if MUI_USE_FLICK
    mui_kinetic_t kin;
#endif
} area_t;

/* A line of text: [s, end) are its characters, and the next line starts at
 * `next`. The gap between `end` and `next` is a newline or the spaces at a
 * wrap. */
typedef struct { const char *s, *end, *next; } line_t;
typedef struct { const char *s; uint8_t state; } iter_t;     /* 0 running, 1 empty last line, 2 done */

#define PAD_X 4
#define PAD_Y 2

#if MUI_USE_STYLES
static mui_text_spacing_t spacing_on(const area_t *a)
{
    const mui_style_t *s = mui_obj_style(&a->o);
    mui_text_spacing_t sp;
    sp.letter = (int8_t)(s->letter_spacing + a->letter);
    sp.line = (int8_t)(s->line_spacing + a->line);
    return mui_set_text_spacing(sp);
}
#define SPACING_ON(a) mui_text_spacing_t saved_spacing = spacing_on(a)
#define SPACING_OFF() mui_set_text_spacing(saved_spacing)
#else
#define SPACING_ON(a) (void)0
#define SPACING_OFF() (void)0
#endif

static const mui_font_t *font_of(const area_t *a) { return a->font ? a->font : mui_obj_style(&a->o)->font; }
static int text_width(const area_t *a) { return a->o.rect.w - 2 * PAD_X; }
static int view_height(const area_t *a) { return a->o.rect.h - 2 * PAD_Y; }
/* At least 1, because a tap divides by it, and without a font it would be 0 */
static int pitch(const area_t *a)
{
    int p = mui_font_line_pitch(font_of(a));
    return p > 0 ? p : 1;
}

static bool iter_next(const area_t *a, iter_t *it, line_t *l)
{
    if (it->state == 2) return false;
    if (it->state == 1) {
        l->s = l->end = l->next = it->s;
        it->state = 2;
        return true;
    }
    l->s = it->s;
    mui_text_line(font_of(a), it->s, (int16_t)text_width(a), &l->end, &l->next);
    if (*l->next == 0) {
        if (*l->end == '\n') { it->s = l->next; it->state = 1; }   /* a newline ends the text: one more, empty line */
        else it->state = 2;
    } else {
        it->s = l->next;
    }
    return true;
}

static int line_count(const area_t *a)
{
    iter_t it = { a->text, 0 };
    line_t l;
    int n = 0;
    while (iter_next(a, &it, &l)) n++;
    return n;
}

/* Finds the line that holds the caret, and the caret's x in that line */
static int locate(const area_t *a, uint16_t caret, line_t *out, int *x)
{
    iter_t it = { a->text, 0 };
    line_t l;
    int i = 0;
    const char *p = a->text + caret;
    while (iter_next(a, &it, &l)) {
        if (p < l.next || it.state == 2) {
            const char *stop = p < l.end ? p : l.end;
            if (out) *out = l;
            if (x) *x = mui_text_width_n(font_of(a), l.s, (size_t)(stop - l.s));
            return i;
        }
        i++;
    }
    return i;
}

static const char *char_after(const char *p)
{
    do p++; while (((uint8_t)*p & 0xC0u) == 0x80u);
    return p;
}

static uint16_t char_before(const area_t *a, uint16_t off)
{
    while (off && ((uint8_t)a->text[--off] & 0xC0u) == 0x80u) {}
    return off;
}

/* The caret offset in `l` whose x is closest to `x` */
static uint16_t offset_in_line(const area_t *a, const line_t *l, int x)
{
    const char *best = l->s, *p = l->s;
    int best_d = x < 0 ? -x : x;
    while (p < l->end) {
        p = char_after(p);
        if (p > l->end) p = l->end;
        int w = mui_text_width_n(font_of(a), l->s, (size_t)(p - l->s));
        int d = w > x ? w - x : x - w;
        if (d < best_d) { best_d = d; best = p; }
    }
    return (uint16_t)(best - a->text);
}

static void clamp_scroll(area_t *a)
{
    int max = line_count(a) * pitch(a) - view_height(a);
    a->scroll = mui_clamp16(a->scroll, 0, max > 0 ? max : 0);
}

static void set_scroll(area_t *a, int v)
{
    int16_t old = a->scroll;
    a->scroll = (int16_t)v;
    clamp_scroll(a);
    if (a->scroll != old) mui_obj_invalidate(&a->o);
}

static void show_caret(area_t *a)
{
    int i = locate(a, a->caret, NULL, NULL), p = pitch(a);
    int top = i * p, bottom = top + p;
    if (top < a->scroll) set_scroll(a, top);
    else if (bottom > a->scroll + view_height(a)) set_scroll(a, bottom - view_height(a));
    else clamp_scroll(a);
}

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    area_t *a = (area_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    mui_color_t color = mui_is_disabled(o) ? s->disabled : s->text;
    mui_draw_well(o, c, r);

    const mui_rect_t saved = c->clip;
    if (!mui_clip(c, mui_inside(r))) return;
    const mui_rect_t view = c->clip;
    SPACING_ON(a);
    const int p = pitch(a), tall = mui_font_height(font_of(a));
    int y = r.y + PAD_Y - a->scroll, x0 = r.x + PAD_X, caret_x = 0, caret_y = y;
    iter_t it = { a->text, 0 };
    line_t l;
    int caret_line = locate(a, a->caret, NULL, &caret_x), i = 0;
    while (iter_next(a, &it, &l)) {
        int ly = y + i * p;
        if (i == caret_line) caret_y = ly;
        /* letters reach outside their line, by less than the height of a line */
        if (ly + 2 * tall > view.y && ly - tall < view.y + view.h && l.end > l.s)
            mui_draw_text_n(c, (int16_t)x0, (int16_t)ly, font_of(a), l.s, (size_t)(l.end - l.s), color);
        i++;
    }
    if (!a->len && a->placeholder)
        mui_draw_text(c, (int16_t)x0, (int16_t)(r.y + PAD_Y), font_of(a), a->placeholder, s->disabled);
    if ((o->flags & MUI_F_FOCUSED) && a->cursor)
        mui_draw_fill_at(c, x0 + caret_x, caret_y, 1, tall, color);
    SPACING_OFF();
    c->clip = saved;
}

static bool insert(area_t *a, const char *bytes, int n)
{
    if (a->len + n >= a->cap) return false;
    memmove(a->text + a->caret + n, a->text + a->caret, (size_t)(a->len - a->caret + 1));
    memcpy(a->text + a->caret, bytes, (size_t)n);
    a->caret = (uint16_t)(a->caret + n);
    a->len = (uint16_t)(a->len + n);
    return true;
}

static void erase(area_t *a, uint16_t from, uint16_t to)
{
    memmove(a->text + from, a->text + to, (size_t)(a->len - to + 1));
    a->len = (uint16_t)(a->len - (to - from));
    a->caret = from;
}

/* After the caret or the text changed: scrolls to the caret, and draws. The caller set the spacing. */
static void scroll_and_draw(area_t *a)
{
    show_caret(a);
    mui_obj_invalidate(&a->o);
}

/* The same, for the functions that the application calls */
static void caret_moved(area_t *a)
{
    SPACING_ON(a);
    scroll_and_draw(a);
    SPACING_OFF();
}

/* Puts the caret in a line, close to `x`. The caller made sure that the line exists. */
static void caret_to(area_t *a, int row, int x)
{
    iter_t it = { a->text, 0 };
    line_t l = { a->text, a->text, a->text };
    for (; row >= 0; row--) iter_next(a, &it, &l);
    a->caret = offset_in_line(a, &l, x);
}

static bool key(mui_obj_t *o, uint32_t k)
{
    area_t *a = (area_t *)o;
    bool edited = false;
    line_t l;
    int x, i;
    char utf[4];
    switch (k) {
    case MUI_KEY_ENTER: edited = insert(a, "\n", 1); break;
    case MUI_KEY_BACKSPACE:
        if (a->caret) { erase(a, char_before(a, a->caret), a->caret); edited = true; }
        break;
    case MUI_KEY_DELETE:
        if (a->caret < a->len) { erase(a, a->caret, (uint16_t)(char_after(a->text + a->caret) - a->text)); edited = true; }
        break;
    case MUI_KEY_LEFT: a->caret = char_before(a, a->caret); break;
    case MUI_KEY_RIGHT:
        if (a->caret < a->len) a->caret = (uint16_t)(char_after(a->text + a->caret) - a->text);
        break;
    case MUI_KEY_HOME:
    case MUI_KEY_END:
        locate(a, a->caret, &l, NULL);
        a->caret = (uint16_t)((k == MUI_KEY_HOME ? l.s : l.end) - a->text);
        break;
    case MUI_KEY_UP:
    case MUI_KEY_DOWN:
        i = locate(a, a->caret, &l, &x) + (k == MUI_KEY_UP ? -1 : 1);
        if (i < 0) a->caret = 0;
        else if (i >= line_count(a)) a->caret = a->len;
        else caret_to(a, i, x);
        break;
    default:
        i = mui_utf8_put(utf, k);
        if (!i) return false;
        edited = insert(a, utf, i);
    }
    a->blink = 0;
    a->cursor = true;
    scroll_and_draw(a);
    if (edited) mui_emit(o, MUI_EV_CHANGED);
    return true;
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    area_t *a = (area_t *)o;
    bool handled = true;
    SPACING_ON(a);
    switch (in->type) {
    case MUI_IN_PRESS:
        a->dragged = 0;
#if MUI_USE_FLICK
        mui_kin_press(&a->kin);
#endif
        break;
    case MUI_IN_DRAG:
        a->dragged = mui_add_drag(a->dragged, in->dy);
        set_scroll(a, a->scroll - in->dy);
#if MUI_USE_FLICK
        mui_kin_drag(&a->kin, in->dy);
#endif
        break;
    case MUI_IN_RELEASE:
        if (in->inside && a->dragged < 4) {
            mui_rect_t r = mui_obj_screen_rect(o);
            const int row = (in->y - r.y - PAD_Y + a->scroll) / pitch(a), last = line_count(a) - 1;
            caret_to(a, row > last ? last : row < 0 ? 0 : row, in->x - r.x - PAD_X);
            scroll_and_draw(a);
        }
#if MUI_USE_FLICK
        else if (a->dragged >= 4) mui_kin_release(&a->kin);
#endif
        break;
    case MUI_IN_WHEEL:
        set_scroll(a, a->scroll - in->dy * pitch(a));
        break;
    case MUI_IN_KEY:
        handled = key(o, in->key);
        break;
    default:
        handled = false;
    }
    SPACING_OFF();
    return handled;
}

static void tick(mui_obj_t *o, uint32_t ms)
{
    area_t *a = (area_t *)o;
#if MUI_USE_FLICK
    int d = mui_kin_step(&a->kin, ms);
    if (d) {
        int16_t before = a->scroll;
        SPACING_ON(a);
        set_scroll(a, a->scroll - d);
        SPACING_OFF();
        if (a->scroll == before) mui_kin_stop(&a->kin);         /* it hit an end */
    }
#endif
    mui_blink(o, &a->blink, &a->cursor, ms);
}

static void destroy(mui_obj_t *o) { mui_free(((area_t *)o)->text); }
static const mui_class_t cls = { .draw = draw, .input = input, .tick = tick, .destroy = destroy,
                                 .focus = MUI_FOCUS_CLICK, .font_offset = offsetof(area_t, font) };

bool mui_is_textarea(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_textarea_create(mui_obj_t *parent, uint16_t capacity)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(area_t));
    if (!o) return NULL;
    area_t *a = (area_t *)o;
    a->cap = capacity ? capacity : 1;
    a->cursor = true;
    a->text = (char *)mui_malloc(a->cap);
    if (!a->text) { mui_obj_delete(o); return NULL; }
    mui_obj_set_size(o, 140, (int16_t)(4 * mui_row_height()));
    return o;
}

void mui_textarea_set(mui_obj_t *o, const char *text)
{
    area_t *a = (area_t *)o;
    if (!mui_is_textarea(o) || !text) return;
    a->len = a->caret = mui_text_fit(a->text, text, a->cap);
    caret_moved(a);
}

const char *mui_textarea_text(const mui_obj_t *o) { return mui_is_textarea(o) ? ((const area_t *)o)->text : ""; }

void mui_textarea_set_caret(mui_obj_t *o, uint16_t offset)
{
    area_t *a = (area_t *)o;
    if (!mui_is_textarea(o)) return;
    if (offset > a->len) offset = a->len;
    while (offset && ((uint8_t)a->text[offset] & 0xC0u) == 0x80u) offset--;
    a->caret = offset;
    caret_moved(a);
}

uint16_t mui_textarea_caret(const mui_obj_t *o) { return mui_is_textarea(o) ? ((const area_t *)o)->caret : 0; }

void mui_textarea_set_placeholder(mui_obj_t *o, const char *text)
{
    if (!mui_is_textarea(o)) return;
    ((area_t *)o)->placeholder = text;
    mui_obj_invalidate(o);
}

#if MUI_USE_STYLES
void mui_textarea_set_spacing(mui_obj_t *o, int8_t letter, int8_t line)
{
    area_t *a = (area_t *)o;
    if (!mui_is_textarea(o)) return;
    a->letter = letter;
    a->line = line;
    caret_moved(a);
}
#endif

#else
typedef int mui_unused_t;
#endif
