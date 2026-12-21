/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_KEYBOARD

/* Each row is a string. A character is a key, and the control codes below are
 * the special keys. A key's width is 2 units, a special key is 3, and the space is
 * 10, so that every row is at most 20 units wide. */
#define K_SHIFT '\001'
#define K_BACK  '\002'
#define K_MODE  '\003'
#define K_ENTER '\004'
/* special() and the labels in label() need these codes to be 1 to 4, in this order */
typedef char special_keys_in_order[K_SHIFT == 1 && K_BACK == 2 && K_MODE == 3 && K_ENTER == 4 ? 1 : -1];
#define ROWS 4
#define ROW_UNITS 20

static const char *const letters[ROWS] = { "qwertyuiop", "asdfghjkl", "\001zxcvbnm\002", "\003, .\004" };
static const char *const symbols[ROWS] = { "1234567890", "@#$%&*-+()", "!?\":;/\\'\002", "\003, .\004" };

typedef struct {
    mui_obj_t o;
    bool shift, symbols;
    int8_t down_row, down_col;      /* the key that is pressed, or -1 */
} kb_t;

static bool special(char ch) { return ch >= K_SHIFT && ch <= K_ENTER; }
/* What a key types */
static char typed(const kb_t *k, char ch) { return (char)(k->shift && ch >= 'a' && ch <= 'z' ? ch - 32 : ch); }

static int weight(char ch)
{
    return ch == ' ' ? 10 : special(ch) ? 3 : 2;
}

static const char *row_of(const kb_t *k, int row) { return (k->symbols ? symbols : letters)[row]; }

/* Finds the rectangle of key `col` in `row`, in the keyboard's own coordinates */
static mui_rect_t key_rect(const kb_t *k, int row, int col)
{
    const char *s = row_of(k, row);
    int w = k->o.rect.w, h = k->o.rect.h, unit = w / ROW_UNITS, total = 0, before = 0;
    for (int i = 0; s[i]; i++) {
        if (i < col) before += weight(s[i]);
        total += weight(s[i]);
    }
    int x0 = (w - unit * total) / 2;
    return mui_rect(x0 + unit * before, h * row / ROWS, unit * weight(s[col]), h * (row + 1) / ROWS - h * row / ROWS);
}

/* Finds the key at a point. Returns false if there is none. */
static bool key_at(const kb_t *k, int x, int y, int *row, int *col)
{
    int h = k->o.rect.h;
    if (y < 0 || y >= h || x < 0 || x >= k->o.rect.w) return false;
    *row = y * ROWS / h;
    for (int i = 0; row_of(k, *row)[i]; i++) {
        mui_rect_t r = key_rect(k, *row, i);
        if (x >= r.x && x < r.x + r.w) { *col = i; return true; }
    }
    return false;
}

/* The text on a key. `buf` holds that of a key that types. */
static const char *label(const kb_t *k, char ch, char *buf)
{
    static const char *const text[] = { "Aa", "Del", "123", "OK", "abc" };
    if (special(ch)) return text[ch == K_MODE && k->symbols ? 4 : ch - K_SHIFT];
    buf[0] = typed(k, ch);
    buf[1] = 0;
    return buf;
}

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    kb_t *k = (kb_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    mui_draw_fill(c, r, s->background);
    for (int row = 0; row < ROWS; row++) {
        const char *keys = row_of(k, row);
        for (int i = 0; keys[i]; i++) {
            mui_rect_t kr = key_rect(k, row, i);
            kr = mui_inside(mui_rect(kr.x + r.x, kr.y + r.y, kr.w, kr.h));
            bool down = row == k->down_row && i == k->down_col, other = special(keys[i]);
            bool lit = down || (keys[i] == K_SHIFT && k->shift);
            char text[2];
            mui_draw_fill(c, kr, lit ? s->accent : other ? s->control : s->surface);
            mui_draw_frame(c, kr, s->control);
            mui_draw_text_in(c, kr, NULL, label(k, keys[i], text), lit || other ? s->surface : s->text, MUI_TEXT_CENTER);
        }
    }
}

static void press_key(kb_t *k, char ch)
{
    switch (ch) {
    case K_SHIFT: k->shift = !k->shift; break;
    case K_MODE: k->symbols = !k->symbols; k->shift = false; break;
    case K_BACK: mui_input_key(MUI_KEY_BACKSPACE); break;
    case K_ENTER: mui_input_key(MUI_KEY_ENTER); break;
    default:
        mui_input_key((uint8_t)typed(k, ch));
        k->shift = false;                       /* one capital at a time */
        break;
    }
    mui_obj_invalidate(&k->o);
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    kb_t *k = (kb_t *)o;
    mui_rect_t r = mui_obj_screen_rect(o);
    int row = 0, col = 0;
    switch (in->type) {
    case MUI_IN_PRESS:
    case MUI_IN_DRAG:
        if (!key_at(k, in->x - r.x, in->y - r.y, &row, &col)) row = col = -1;
        if (row != k->down_row || col != k->down_col) {
            k->down_row = (int8_t)row;
            k->down_col = (int8_t)col;
            mui_obj_invalidate(o);
        }
        return true;
    case MUI_IN_RELEASE: {
        int8_t dr = k->down_row, dc = k->down_col;
        k->down_row = k->down_col = -1;
        mui_obj_invalidate(o);
        if (in->inside && dr >= 0) press_key(k, row_of(k, dr)[dc]);
        return true;
    }
    default:
        return false;
    }
}
static const mui_class_t cls = { .draw = draw, .input = input };

bool mui_is_keyboard(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_keyboard_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(kb_t));
    if (!o) return NULL;
    ((kb_t *)o)->down_row = ((kb_t *)o)->down_col = -1;
    mui_obj_set_size(o, 160, (int16_t)(ROWS * (mui_row_height() + 4)));
    return o;
}

#else
typedef int mui_unused_t;
#endif
