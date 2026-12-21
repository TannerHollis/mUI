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
#define ROWS 4
#define ROW_UNITS 20

static const char *const letters[ROWS] = { "qwertyuiop", "asdfghjkl", "\001zxcvbnm\002", "\003, .\004" };
static const char *const symbols[ROWS] = { "1234567890", "@#$%&*-+()", "!?\":;/\\'\002", "\003, .\004" };

typedef struct {
    mui_obj_t o;
    bool shift, symbols;
    int8_t down_row, down_col;      /* the key that is pressed, or -1 */
} kb_t;

static int weight(char ch)
{
    return ch == ' ' ? 10 : ch >= K_SHIFT && ch <= K_ENTER ? 3 : 2;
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

static void label(const kb_t *k, char ch, char *buf)
{
    const char *text = NULL;
    switch (ch) {
    case K_SHIFT: text = "Aa"; break;
    case K_BACK: text = "Del"; break;
    case K_MODE: text = k->symbols ? "abc" : "123"; break;
    case K_ENTER: text = "OK"; break;
    default: break;
    }
    if (text) {
        while ((*buf++ = *text++) != 0) {}
        return;
    }
    buf[0] = (char)(k->shift && ch >= 'a' && ch <= 'z' ? ch - 32 : ch);
    buf[1] = 0;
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
            kr.x = (int16_t)(kr.x + r.x + 1);
            kr.y = (int16_t)(kr.y + r.y + 1);
            kr.w = (int16_t)(kr.w - 2);
            kr.h = (int16_t)(kr.h - 2);
            bool down = row == k->down_row && i == k->down_col, special = keys[i] >= K_SHIFT && keys[i] <= K_ENTER;
            bool lit = down || (keys[i] == K_SHIFT && k->shift);
            char text[4];
            label(k, keys[i], text);
            mui_draw_fill(c, kr, lit ? s->accent : special ? s->control : s->surface);
            mui_draw_frame(c, kr, s->control);
            mui_draw_text_in(c, kr, NULL, text, lit ? s->surface : special ? s->surface : s->text, MUI_TEXT_CENTER);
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
        mui_input_key((uint32_t)(uint8_t)(k->shift && ch >= 'a' && ch <= 'z' ? ch - 32 : ch));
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
