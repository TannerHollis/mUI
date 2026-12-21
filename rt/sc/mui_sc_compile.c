/* SPDX-License-Identifier: Apache-2.0 */
/* The compiler: a lexer, then one pass that checks types and writes bytecode as
 * it parses, after a first look at every function's signature. All state is in
 * `comp_t`, so it is reentrant. After an error it skips to the next statement and
 * goes on, to report as many errors as it can. */
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_sc.h"
#include "../src/mui_sc_bc.h"

#define MAX_DIAGS   50
#define MAX_NESTING 100
#define MAX_GLOBALS 0x1000000u

enum { T_VOID, T_INT, T_FLOAT, T_BOOL, T_CHAR, T_ELEM, T_STRUCT, T_PTR };
#define MAX_FIELDS 32
#define MAX_STRUCTS 64
enum { TK_EOF, TK_NAME, TK_INT, TK_FLOAT, TK_CHARLIT, TK_STRING, TK_PUNCT };

typedef struct {
    uint8_t kind;
    int unit, line, col, len;
    const char *s;
    uint32_t ival;              /* a number, or the bits of a float */
} tok_t;

typedef struct {
    uint8_t base;
    bool array, is_const;
    int32_t len;                /* of a fixed array, or -1 */
    uint8_t tag;                /* of an element: an index in `tags`, 0 for any */
    uint8_t to;                 /* of a pointer: what it points at. `is_const` is about that. */
    uint8_t sdef;               /* of a struct, or a pointer to one: an index in `structs` */
    int32_t cols;               /* of an array of arrays: the values in a row, else 0. `len` counts the rows. */
} type_t;

typedef struct { const tok_t *name; type_t t; uint32_t offset; } field_t;
typedef struct {
    const tok_t *name;
    uint32_t size, align, hash;     /* `hash` tells one layout from another */
    unsigned n;
    field_t field[MAX_FIELDS];
} struct_t;

/* What an expression left: a value, the address of a value, an array as address and length, or nothing */
/* `V_MEMBER`: an element is on the stack. `V_GRID`: an array of arrays, as address and rows. It is a kind of
 * its own, so whatever takes a `V_ARRAY` refuses it. */
enum { V_VALUE, V_LVALUE, V_ARRAY, V_VOID, V_MEMBER, V_GRID };
typedef struct {
    type_t t;
    uint8_t kind;
    bool literal;               /* a number that fits in a char */
    uint8_t prop;               /* of a `V_MEMBER` */
} val_t;

typedef struct {
    const tok_t *name;
    type_t t;
    uint8_t screen;
    bool local, ref;            /* `ref`: the slot holds an address and a length */
    uint32_t addr;
} sym_t;

typedef struct {
    const tok_t *name;
    uint8_t ret, nparams, cells, screen;
    bool board, defined;
    type_t params[MUI_SC_PARAMS];
    uint32_t code, frame, index;
} func_t;

typedef struct { uint8_t *p; size_t n, cap; } buf_t;
typedef struct { uint32_t key, addr, size; } persist_t;
typedef struct { uint32_t from, to; } call_t;       /* one function of `fn` calls another */

typedef struct {
    mui_sc_result_t *out;
    const mui_sc_input_t *in;
    uint8_t screen;             /* of the script being compiled */
    /* For each screen: what sets its texts, what sets its variables, its functions,
     * and its texts. The root's functions are in `code`, and its texts in `pool[0]`. */
    buf_t texts[256], enter[256], seg[256], pool[256], binds[256];
    bool present[256];          /* the screen has code */
    size_t diag_cap;
    jmp_buf *jmp;               /* where the current error goes */
    bool floats;                /* the program uses `float` */
    uint16_t needs;             /* `MUI_SC_NEEDS_*` of what it uses, besides `float` */
    jmp_buf fatal;

    tok_t *tok;
    size_t ntok, tok_cap, pos;

    sym_t *sym;
    size_t nsym, sym_cap;
    func_t *fn, *ev;
    size_t nfn, fn_cap, nev, ev_cap;
    persist_t *persist;
    size_t npersist, persist_cap;
    call_t *calls;
    size_t ncall, call_cap;
    bool stack_grows;           /* arrays take stack that only the running program knows */

    buf_t code, init, names, *cur;
    uint32_t globals, frame, frame_max;
    func_t *f;                  /* the function being compiled */
    bool constant;              /* in the initializer of a static: no locals */
    int nesting;
    size_t *breaks, nbreaks, break_cap, *conts, nconts, cont_cap;
    int loops, switches;        /* what `continue` and `break` may leave */
    uint32_t *element_names;    /* where each element's `id` is in `names` */
    uint32_t *template_names;   /* for each template: where its name is, and then its parts' */
    struct_t *structs;
    size_t nstruct, struct_cap;
    int32_t *cases;             /* the values of the open `switch` statements */
    size_t ncase, case_cap;
    mui_sc_symbols_t *symbols;  /* to fill, or NULL */
    size_t symbol_cap;
} comp_t;

/* ------------------------------------------------------------ errors and memory */

#define NO_FLOAT "this firmware has no `float`: it is built with `MUI_USE_FLOAT=0`"

static uint8_t screen_of(const comp_t *c, const tok_t *t)
{
    if (t->unit >= 0 && (size_t)t->unit < c->in->unit_count && c->in->units[t->unit].template_name) return 0;
    int n = t->unit < 0 || (size_t)t->unit >= c->in->unit_count ? 0 : c->in->units[t->unit].screen;
    return n > 0 && n < 256 ? (uint8_t)n : 0;
}

static void diag(comp_t *c, const tok_t *at, bool warning, const char *fmt, va_list ap)
{
    mui_sc_result_t *o = c->out;
    if (!warning) o->error_count++;
    if (o->diag_count >= MAX_DIAGS) return;
    if (o->diag_count == c->diag_cap) {
        size_t cap = c->diag_cap ? c->diag_cap * 2 : 8;
        mui_sc_diag_t *d = (mui_sc_diag_t *)realloc(o->diags, cap * sizeof *d);
        if (!d) longjmp(c->fatal, 1);
        o->diags = d;
        c->diag_cap = cap;
    }
    mui_sc_diag_t *d = &o->diags[o->diag_count++];
    d->unit = at->unit;
    d->line = at->line;
    d->column = at->col;
    d->length = at->len ? at->len : 1;
    d->warning = warning;
    vsnprintf(d->message, sizeof d->message, fmt, ap);
}

/* Reports an error at a token, and goes on */
static void report(comp_t *c, const tok_t *at, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    diag(c, at, false, fmt, ap);
    va_end(ap);
}

static void warn(comp_t *c, const tok_t *at, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    diag(c, at, true, fmt, ap);
    va_end(ap);
}

/* Reports an error, and gives up on the current statement */
static void fail(comp_t *c, const tok_t *at, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    diag(c, at, false, fmt, ap);
    va_end(ap);
    longjmp(*c->jmp, 1);
}

static void *grow(comp_t *c, void *p, size_t *cap, size_t need, size_t size)
{
    if (need <= *cap) return p;
    size_t n = *cap ? *cap : 16;
    while (n < need) n *= 2;
    void *q = realloc(p, n * size);
    if (!q) longjmp(c->fatal, 1);
    *cap = n;
    return q;
}
#define GROW(c, arr, cap, need) ((arr) = grow((c), (arr), &(cap), (need), sizeof *(arr)))

static void put(comp_t *c, buf_t *b, const void *data, size_t n)
{
    GROW(c, b->p, b->cap, b->n + n);
    memcpy(b->p + b->n, data, n);
    b->n += n;
}

static void op(comp_t *c, uint8_t v) { put(c, c->cur, &v, 1); }
static void u8(comp_t *c, unsigned v) { op(c, (uint8_t)v); }
static void u16(comp_t *c, unsigned v) { u8(c, v & 255u); u8(c, v >> 8); }
static void u32(comp_t *c, uint32_t v) { u16(c, v & 65535u); u16(c, v >> 16); }
static void need(comp_t *c, unsigned bit);
static void gop(comp_t *c, unsigned bit, uint8_t v);

static void push(comp_t *c, int32_t v)
{
    if (v >= -128 && v <= 127) { op(c, OP_PUSH8); u8(c, (uint8_t)v); }
    else { op(c, OP_PUSH32); u32(c, (uint32_t)v); }
}

static void address(comp_t *c, bool local, uint32_t addr)
{
    if (local) { op(c, OP_ADDL); u16(c, addr); }
    else if (addr < 65536u) { op(c, OP_ADDG); u16(c, addr); }
    else { op(c, OP_ADDG32); u32(c, addr); }
}

/* Emits a jump with a distance to fill in, and returns where */
static size_t jump(comp_t *c, uint8_t code)
{
    op(c, code);
    u16(c, 0);
    return c->cur->n - 2;
}

static void patch(comp_t *c, size_t at, size_t target)
{
    long d = (long)target - (long)(at + 2);
    if (d < -32768 || d > 32767) fail(c, &c->tok[c->pos], "this function is too long");
    c->cur->p[at] = (uint8_t)(d & 255);
    c->cur->p[at + 1] = (uint8_t)((d >> 8) & 255);
}

static void jump_to(comp_t *c, uint8_t code, size_t target) { patch(c, jump(c, code), target); }

static uint32_t name_add(comp_t *c, const char *s, size_t n)
{
    uint32_t off = (uint32_t)c->names.n;
    char zero = 0;
    put(c, &c->names, s, n);
    put(c, &c->names, &zero, 1);
    return off;
}

/* ---------------------------------------------------------------------- lexer */

static bool is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static bool is_digit(char c) { return c >= '0' && c <= '9'; }

static void add_tok(comp_t *c, tok_t t)
{
    GROW(c, c->tok, c->tok_cap, c->ntok + 1);
    c->tok[c->ntok++] = t;
}

static int escape(char c)
{
    switch (c) {
    case 'n': return '\n';
    case 't': return '\t';
    case 'r': return '\r';
    case '0': return 0;
    case '\\': return '\\';
    case '"': return '"';
    case '\'': return '\'';
    default: return -1;
    }
}

/* A number with a point or an exponent. `strtod()` depends on the locale, so it isn't used. */
static float to_float(const char *s, size_t n)
{
    double v = 0, scale = 1;
    size_t i = 0;
    int e = 0, sign = 1;
    while (i < n && is_digit(s[i])) v = v * 10 + (s[i++] - '0');
    if (i < n && s[i] == '.')
        for (i++; i < n && is_digit(s[i]); i++) { v = v * 10 + (s[i] - '0'); scale *= 10; }
    v /= scale;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        i++;
        if (i < n && (s[i] == '+' || s[i] == '-')) sign = s[i++] == '-' ? -1 : 1;
        while (i < n && is_digit(s[i])) { if (e < 100) e = e * 10 + (s[i] - '0'); i++; }
    }
    while (e-- > 0) v = sign > 0 ? v * 10 : v / 10;
    return v > 3.4e38 ? 3.4e38f : (float)v;
}

static void lex(comp_t *c, const mui_sc_source_t *u, int unit)
{
    static const char *const punct[] = {
        "<<=", ">>=", "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "++", "--", "+=", "-=", "*=", "/=", "%=",
        "&=", "|=", "^=", "->", "+", "-", "*", "/", "%", "=", "<", ">", "!", "&", "|", "^", "~", "?", ":", ";",
        ",", ".", "(", ")", "[", "]", "{", "}",
    };
    const char *s = u->text;
    size_t n = s ? u->len : 0, i = 0, start = 0;
    int line = u->first_line > 0 ? u->first_line : 1;
    while (i < n) {
        char ch = s[i];
        if (ch == '\n') { i++; line++; start = i; continue; }
        if (ch == ' ' || ch == '\t' || ch == '\r') { i++; continue; }
        if (ch == '/' && i + 1 < n && s[i + 1] == '/') { while (i < n && s[i] != '\n') i++; continue; }
        tok_t t = { TK_PUNCT, unit, line, (int)(i - start) + 1, 1, s + i, 0 };
        if (ch == '/' && i + 1 < n && s[i + 1] == '*') {
            t.len = 2;
            for (i += 2; i + 1 < n && !(s[i] == '*' && s[i + 1] == '/'); i++)
                if (s[i] == '\n') { line++; start = i + 1; }
            if (i + 1 >= n) { report(c, &t, "this comment has no end"); break; }
            i += 2;
            continue;
        }
        size_t from = i;
        if (is_alpha(ch)) {
            while (i < n && (is_alpha(s[i]) || is_digit(s[i]))) i++;
            t.kind = TK_NAME;
        } else if (is_digit(ch)) {
            t.kind = TK_INT;
            if (ch == '0' && i + 1 < n && (s[i + 1] == 'x' || s[i + 1] == 'X')) {
                uint64_t v = 0;
                for (i += 2; i < n; i++) {
                    int d = is_digit(s[i]) ? s[i] - '0' : s[i] >= 'a' && s[i] <= 'f' ? s[i] - 'a' + 10
                          : s[i] >= 'A' && s[i] <= 'F' ? s[i] - 'A' + 10 : -1;
                    if (d < 0) break;
                    if (v <= 0xFFFFFFFFu) v = v * 16u + (unsigned)d;
                }
                t.len = (int)(i - from);
                if (v > 0xFFFFFFFFu || t.len == 2) report(c, &t, "bad number");
                t.ival = (uint32_t)v;
            } else {
                uint64_t v = 0;
                while (i < n && is_digit(s[i])) { if (v <= 0xFFFFFFFFu) v = v * 10u + (unsigned)(s[i] - '0'); i++; }
                if (i < n && (s[i] == '.' || s[i] == 'e' || s[i] == 'E')) {
                    while (i < n && (is_digit(s[i]) || s[i] == '.' || s[i] == 'e' || s[i] == 'E' ||
                                     ((s[i] == '+' || s[i] == '-') && (s[i - 1] == 'e' || s[i - 1] == 'E')))) i++;
                    float f = to_float(s + from, i - from);
                    memcpy(&t.ival, &f, 4);
                    t.kind = TK_FLOAT;
                } else {
                    t.len = (int)(i - from);
                    if (v > 0x80000000u) report(c, &t, "this number doesn't fit in an int");
                    t.ival = (uint32_t)v;
                }
            }
        } else if (ch == '"' || ch == '\'') {
            for (i++; i < n && s[i] != ch && s[i] != '\n'; i++)
                if (s[i] == '\\' && i + 1 < n) i++;
            if (i >= n || s[i] != ch) { report(c, &t, "this text has no closing quote"); continue; }
            i++;
            t.kind = ch == '"' ? TK_STRING : TK_CHARLIT;
            if (t.kind == TK_CHARLIT) {
                size_t len = i - from - 2;
                int v = len == 1 ? (uint8_t)s[from + 1] : len == 2 && s[from + 1] == '\\' ? escape(s[from + 2]) : -1;
                t.len = (int)(i - from);
                if (v < 0) report(c, &t, "a character literal holds one byte");
                t.ival = v < 0 ? 0 : (uint32_t)v;
            }
        } else {
            size_t k = 0, len = 0;
            for (; k < sizeof punct / sizeof punct[0]; k++) {
                len = strlen(punct[k]);
                if (len <= n - i && !memcmp(s + i, punct[k], len)) break;
            }
            if (k == sizeof punct / sizeof punct[0]) { report(c, &t, "this character isn't part of the language"); i++; continue; }
            i += len;
        }
        t.len = (int)(i - from);
        add_tok(c, t);
    }
}

/* --------------------------------------------------------------------- tokens */

static const tok_t *cur(comp_t *c) { return &c->tok[c->pos]; }
static const tok_t *advance(comp_t *c)
{
    const tok_t *t = cur(c);
    if (t->kind != TK_EOF) c->pos++;
    return t;
}
static bool tok_is(const tok_t *t, const char *s)
{
    return (t->kind == TK_PUNCT || t->kind == TK_NAME) && (size_t)t->len == strlen(s) && !memcmp(t->s, s, (size_t)t->len);
}
static bool is(comp_t *c, const char *s) { return tok_is(cur(c), s); }
static bool eat(comp_t *c, const char *s)
{
    if (!is(c, s)) return false;
    advance(c);
    return true;
}
static void expect(comp_t *c, const char *s)
{
    if (eat(c, s)) return;
    /* a missing `;` is at the end of the line before, not at the next statement */
    if (!strcmp(s, ";") && c->pos && cur(c)->line != c->tok[c->pos - 1].line) {
        tok_t after = c->tok[c->pos - 1];
        after.col += after.len;
        after.len = 1;
        fail(c, &after, "expected `%s`", s);
    }
    fail(c, cur(c), "expected `%s`", s);
}
static bool same(const tok_t *a, const tok_t *b) { return a->len == b->len && !memcmp(a->s, b->s, (size_t)a->len); }

/* The tags, and the members that only some of them have */
static const char *const tags[] = { "element", "label", "button", "checkbox", "toggle", "slider", "progress", "textfield",
                                    "panel", "image", "row", "column", "grid", "separator", "tabview", "tab", "dialog", "keyboard",
                                    "scrollview", "listbox", "combobox",
                                    "roller", "radio", "textarea", "arc", "spinner",
                                    "scrollbar", "tooltip", "chart" };
enum { TAGS = sizeof tags / sizeof tags[0] };
static const char *const props[PR_COUNT] = MUI_SC_PROP_NAMES;

/* TAGS for a tag that the runtime doesn't provide: it can have any member */
static uint8_t tag_of(const char *s, size_t n)
{
    uint8_t i = 0;
    while (i < TAGS && !(strlen(tags[i]) == n && !memcmp(tags[i], s, n))) i++;
    return i;
}

static bool has_member(uint8_t tag, uint8_t prop)
{
    if (!tag || tag >= TAGS) return true;
    const char *t = tags[tag];
    switch (prop) {
    case PR_CHECKED:  return !strcmp(t, "checkbox") || !strcmp(t, "toggle") || !strcmp(t, "radio");
    case PR_VALUE:    return !strcmp(t, "slider") || !strcmp(t, "progress") || !strcmp(t, "arc") ||
                             !strcmp(t, "scrollbar");
    case PR_SELECTED: return !strcmp(t, "tabview") || !strcmp(t, "listbox") || !strcmp(t, "combobox") ||
                             !strcmp(t, "roller");
    case PR_TEXT:     return !strcmp(t, "label") || !strcmp(t, "button") || !strcmp(t, "textfield") || !strcmp(t, "textarea");
    case PR_CHOICE:   return !strcmp(t, "dialog");
    default:          return true;
    }
}

static bool bool_member(uint8_t prop) { return prop == PR_HIDDEN || prop == PR_ENABLED || prop == PR_CHECKED; }

static int type_word(const tok_t *t)
{
    static const char *const words[] = { "void", "int", "float", "bool", "char" };
    for (int i = 0; t->kind == TK_NAME && i < 5; i++)
        if (tok_is(t, words[i])) return i;
    return -1;
}

static bool reserved(const tok_t *t)
{
    static const char *const words[] = {
        "if", "else", "while", "for", "do", "break", "continue", "return", "static", "persist", "const", "board",
        "event", "struct", "switch", "case", "default", "true", "false", "print", "len", "parse_int", "strlen", "strcmp",
        "strcpy", "strcat", "after", "every", "cancel", "navigate", "back", "find", "event_source", "event_stop", "millis", "NULL", "format", "bind", "template",
        "asset", "asset_size", "asset_read", "asset_text", "asset_u8", "asset_i8", "asset_u16", "asset_i16", "asset_i32",
    };
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
        if (tok_is(t, words[i])) return true;
    return type_word(t) >= 0;
}

static const tok_t *expect_name(comp_t *c)
{
    const tok_t *t = cur(c);
    if (t->kind != TK_NAME || reserved(t)) fail(c, t, "expected a name");
    return advance(c);
}

static void coerce(comp_t *c, const tok_t *at, val_t v, uint8_t to);
static uint32_t hash(uint32_t h, const char *s, size_t n);
static uint32_t element_size(uint8_t base) { return base == T_CHAR || base == T_BOOL ? 1 : 4; }
/* The bytes of one value of a type, and what its address is a multiple of */
static uint32_t size_of(const comp_t *c, type_t t) { return t.base == T_STRUCT ? c->structs[t.sdef].size : element_size(t.base); }
static uint32_t align_of(const comp_t *c, type_t t) { return t.base == T_STRUCT ? c->structs[t.sdef].align : element_size(t.base); }

static const char *type_name(uint8_t base)
{
    static const char *const names[] = { "void", "int", "float", "bool", "char", "element", "struct", "pointer" };
    return names[base];
}

/* A type as a source writes it, without the brackets of an array */
static void type_text(const comp_t *c, type_t t, char *out, size_t size)
{
    bool ptr = t.base == T_PTR;
    uint8_t base = ptr ? t.to : t.base;
    const char *k = t.is_const && base != T_ELEM ? "const " : "", *star = ptr || base == T_ELEM ? " *" : "";
    if (base == T_STRUCT)
        snprintf(out, size, "%s%.*s%s", k, c->structs[t.sdef].name->len, c->structs[t.sdef].name->s, star);
    else snprintf(out, size, "%s%s%s", k, base == T_ELEM ? tags[t.tag] : type_name(base), star);
}

/* The struct with this name, or -1 */
static int struct_of(const comp_t *c, const tok_t *t)
{
    for (size_t i = 0; t->kind == TK_NAME && i < c->nstruct; i++)
        if (same(c->structs[i].name, t)) return (int)i;
    return -1;
}

static bool named(const tok_t *t, const char *name)
{
    return t->kind == TK_NAME && strlen(name) == (size_t)t->len && !memcmp(name, t->s, (size_t)t->len);
}

/* The template with this name, or -1 */
static int template_of(const comp_t *c, const tok_t *t)
{
    for (size_t i = 0; i < c->in->template_count && i < 255; i++)
        if (named(t, c->in->templates[i].name)) return (int)i;
    return -1;
}

/* The template whose script `t` is in, or -1 */
static int template_around(const comp_t *c, const tok_t *t)
{
    const char *name = t->unit >= 0 && (size_t)t->unit < c->in->unit_count ? c->in->units[t->unit].template_name : NULL;
    for (size_t i = 0; name && i < c->in->template_count; i++)
        if (!strcmp(c->in->templates[i].name, name)) return (int)i;
    return -1;
}

/* The part of template `tm` that `t` names, with where its name is, or -1 */
static int part_of(const comp_t *c, int tm, const tok_t *t, uint32_t *at)
{
    const mui_sc_template_t *m = &c->in->templates[tm];
    size_t first = 0;
    for (int i = 0; i < tm; i++) first += 1 + c->in->templates[i].part_count;
    for (size_t i = 0; i < m->part_count; i++)
        if (named(t, m->parts[i].id)) {
            if (at) *at = c->template_names[first + 1 + i];
            return (int)i;
        }
    return -1;
}

static uint32_t template_name(const comp_t *c, int tm)
{
    size_t first = 0;
    for (int i = 0; i < tm; i++) first += 1 + c->in->templates[i].part_count;
    return c->template_names[first];
}

static val_t value(uint8_t base);

/* A copy of template `tm`, as a value */
static val_t copy_value(const comp_t *c, int tm)
{
    const char *tag = c->in->templates[tm].tag;
    val_t v = value(T_ELEM);
    v.t.tag = tag_of(tag, strlen(tag));
    v.t.sdef = (uint8_t)(tm + 1);
    return v;
}

/* Whether a type starts at the current token: `int`, a struct, or `button *` */
static bool type_here(comp_t *c)
{
    const tok_t *t = cur(c);
    if (type_word(t) >= 0 || is(c, "struct") || struct_of(c, t) >= 0) return true;
    return t->kind == TK_NAME && (tag_of(t->s, (size_t)t->len) < TAGS || template_of(c, t) >= 0) && tok_is(&c->tok[c->pos + 1], "*") &&
           c->tok[c->pos + 2].kind == TK_NAME;
}

/* Reads a type, with its `*` */
static type_t parse_type(comp_t *c)
{
    type_t t = { 0, false, false, -1, 0, 0, 0, 0 };
    const tok_t *at = cur(c);
    bool keyword = eat(c, "struct");
    int s = struct_of(c, cur(c)), w = keyword ? -1 : type_word(cur(c));
    if (s >= 0) { t.base = T_STRUCT; t.sdef = (uint8_t)s; advance(c); }
    else if (w >= 0) { t.base = (uint8_t)w; advance(c); }
    else if (!keyword && template_of(c, cur(c)) >= 0 && tok_is(&c->tok[c->pos + 1], "*")) {
        t = copy_value(c, template_of(c, cur(c))).t;
        advance(c);
        advance(c);
    }
    else if (!keyword && cur(c)->kind == TK_NAME && tag_of(cur(c)->s, (size_t)cur(c)->len) < TAGS &&
             tok_is(&c->tok[c->pos + 1], "*")) {
        t.base = T_ELEM;
        t.tag = tag_of(cur(c)->s, (size_t)cur(c)->len);
        advance(c);
        advance(c);
    } else {
        fail(c, at, keyword ? "there is no struct with this name" : "expected a type");
    }
    if (is(c, "*")) {
        if (t.base == T_ELEM || t.base == T_VOID) fail(c, cur(c), "a pointer points at a number, a bool, a char, or a struct");
        advance(c);
        t.to = t.base;
        t.base = T_PTR;
        if (is(c, "*")) fail(c, cur(c), "a pointer to a pointer isn't supported");
    }
    return t;
}

/* `struct Name { fields };`, with `struct` eaten */
static void struct_declaration(comp_t *c)
{
    const tok_t *name = expect_name(c);
    if (struct_of(c, name) >= 0) fail(c, name, "`%.*s` is declared twice", name->len, name->s);
    if (c->nstruct >= MAX_STRUCTS) fail(c, name, "too many structs");
    struct_t s;
    memset(&s, 0, sizeof s);
    s.name = name;
    s.align = 1;
    s.hash = 2166136261u;
    expect(c, "{");
    while (!eat(c, "}")) {
        type_t t = parse_type(c);
        if (t.base == T_VOID || t.base == T_ELEM || t.base == T_PTR)
            fail(c, cur(c), "a field is a number, a bool, a char, or a struct");
        do {
            const tok_t *f = expect_name(c);
            type_t one = t;
            for (unsigned i = 0; i < s.n; i++)
                if (same(s.field[i].name, f)) fail(c, f, "`%.*s` is declared twice", f->len, f->s);
            if (s.n >= MAX_FIELDS) fail(c, f, "a struct holds at most %d fields", MAX_FIELDS);
            if (eat(c, "[")) {
                const tok_t *n = cur(c);
                if (n->kind != TK_INT || !n->ival || n->ival > 4096u) fail(c, n, "a field's array holds 1 to 4096 values");
                advance(c);
                expect(c, "]");
                one.array = true;
                one.len = (int32_t)n->ival;
            }
            uint32_t align = align_of(c, one), bytes = size_of(c, one) * (one.array ? (uint32_t)one.len : 1u);
            s.size = (s.size + align - 1u) & ~(align - 1u);
            field_t field = { f, one, s.size };
            s.field[s.n++] = field;
            s.size += bytes;
            if (s.size > 32768u) fail(c, f, "a struct holds at most 32768 bytes");
            if (align > s.align) s.align = align;
            uint32_t layout[3] = { one.base, field.offset, bytes };
            s.hash = hash(hash(s.hash, f->s, (size_t)f->len), (const char *)layout, sizeof layout);
            if (one.base == T_STRUCT) s.hash = hash(s.hash, (const char *)&c->structs[one.sdef].hash, 4);
        } while (eat(c, ","));
        expect(c, ";");
    }
    expect(c, ";");
    if (!s.n) fail(c, name, "a struct needs a field");
    s.size = (s.size + s.align - 1u) & ~(s.align - 1u);
    GROW(c, c->structs, c->struct_cap, c->nstruct + 1);
    c->structs[c->nstruct++] = s;
}

/* A script sees its own screen, then the root, and no other screen */
static sym_t *find_sym(comp_t *c, const tok_t *name)
{
    for (size_t i = c->nsym; i-- > 0;) {
        sym_t *s = &c->sym[i];
        if ((!s->screen || s->screen == c->screen) && same(s->name, name)) return s;
    }
    return NULL;
}

static func_t *find_in(comp_t *c, const tok_t *name, uint8_t screen)
{
    for (size_t i = 0; i < c->nfn; i++)
        if (c->fn[i].screen == screen && same(c->fn[i].name, name)) return &c->fn[i];
    return NULL;
}

static func_t *find_func(comp_t *c, const tok_t *name)
{
    func_t *f = find_in(c, name, c->screen);
    return f ? f : find_in(c, name, 0);
}

/* ---------------------------------------------------------------- expressions */

static val_t expression(comp_t *c);
static void copy_struct(comp_t *c, const tok_t *at, type_t to);
static uint32_t take_frame(comp_t *c, const tok_t *at, uint32_t size);
static val_t unary(comp_t *c);

static val_t value(uint8_t base)
{
    val_t v = { { 0, false, false, -1, 0, 0, 0 }, V_VALUE, false, 0 };
    v.t.base = base;
    if (base == T_VOID) v.kind = V_VOID;
    return v;
}

/* Turns an address into the value at it */
static val_t load(comp_t *c, const tok_t *at, val_t v)
{
    if (v.kind == V_ARRAY || v.kind == V_GRID) fail(c, at, "an array can't be used as a value");
    if (v.kind == V_VOID) fail(c, at, "this has no value");
    if (v.kind == V_MEMBER) fail(c, at, "put the assignment to a member in parentheses");
    if (v.t.base == T_STRUCT) fail(c, at, "a struct isn't a value here: use one of its fields");
    if (v.kind == V_LVALUE) op(c, v.t.base == T_CHAR || v.t.base == T_BOOL ? OP_LD1 : OP_LD4);
    v.kind = V_VALUE;
    return v;
}

static bool integral(uint8_t base) { return base == T_INT || base == T_CHAR || base == T_BOOL; }

static void not_element(comp_t *c, const tok_t *at, val_t v)
{
    if (v.t.base == T_ELEM) fail(c, at, "an element isn't a number: use one of its members");
    if (v.t.base == T_PTR) fail(c, at, "a pointer isn't a number");
}

/* The value on top of the stack as an assignment to `to` takes it */
static void coerce_to(comp_t *c, const tok_t *at, val_t v, type_t to)
{
    bool null = v.t.base == T_ELEM && v.literal;
    if (to.base == T_ELEM) {
        if (v.t.base != T_ELEM) fail(c, at, "expected an element");
        if (to.sdef && v.t.sdef != to.sdef && !null) fail(c, at, "expected a `%s`", c->in->templates[to.sdef - 1].name);
        if (to.tag && v.t.tag != to.tag && !null) fail(c, at, "expected a `%s`: cast the element", tags[to.tag]);
    } else if (to.base == T_PTR) {
        if (null) return;
        if (v.t.base != T_PTR || v.t.to != to.to || (to.to == T_STRUCT && v.t.sdef != to.sdef))
            fail(c, at, "this pointer doesn't point at that type");
        if (v.t.is_const && !to.is_const) fail(c, at, "a pointer to read-only data needs `const`");
    } else {
        coerce(c, at, v, to.base);
    }
}

/* Converts the value on top of the stack to the type `to`, as an assignment does */
static void coerce(comp_t *c, const tok_t *at, val_t v, uint8_t to)
{
    uint8_t from = v.t.base;
    if (from == to) return;
    if (to == T_INT && integral(from)) return;
    if (to == T_FLOAT && integral(from)) {      /* `%f` of an `int` needs no `float` in the source */
        if (c->in->no_float) fail(c, at, "%s", NO_FLOAT);
        c->floats = true;
        op(c, OP_I2F);
        return;
    }
    if (to == T_CHAR && v.literal) return;
    fail(c, at, "can't convert %s to %s without a cast", type_name(from), type_name(to));
}

/* A value that an `if` or `&&` can test */
static void condition(comp_t *c, const tok_t *at, val_t v)
{
    v = load(c, at, v);
    if (!integral(v.t.base)) fail(c, at, "a condition must be a bool or a number; compare the float");
}

static val_t string_literal(comp_t *c, const tok_t *t)
{
    /* A text goes with the code that uses it: a screen's own, or the root's. The
     * first value of a static runs when its screen isn't loaded, so it is the root's. */
    uint8_t screen = c->cur == &c->init ? 0 : c->screen;
    buf_t *pool = &c->pool[screen];
    uint32_t off = (uint32_t)pool->n, len = 0;
    for (int i = 1; i < t->len - 1; i++) {
        char ch = t->s[i];
        if (ch == '\\') {
            int e = escape(t->s[++i]);
            if (e < 0) fail(c, t, "unknown escape in this text");
            ch = (char)e;
        }
        put(c, pool, &ch, 1);
        len++;
    }
    char zero = 0;
    put(c, pool, &zero, 1);
    len++;
    if (len > 65535u || c->globals + len > MAX_GLOBALS) fail(c, t, "this text is too long");
    uint32_t addr = c->globals;
    c->globals += len;
    buf_t *back = c->cur;
    c->cur = screen ? &c->texts[screen] : &c->init;
    if (screen) c->present[screen] = true;
    op(c, OP_STRINIT);
    u32(c, addr);
    u32(c, off);
    u16(c, len);
    c->cur = back;
    address(c, false, addr);
    push(c, (int32_t)len);
    val_t v = { { T_CHAR, true, true, (int32_t)len, 0, 0, 0, 0 }, V_ARRAY, false, 0 };
    return v;
}

static val_t array_arg(comp_t *c, const char *what, bool writes)
{
    const tok_t *at = cur(c);
    val_t v = expression(c);
    if (v.kind != V_ARRAY) fail(c, at, "%s needs an array", what);
    if (writes && v.t.is_const) fail(c, at, "%s writes its first array, and this one is read-only", what);
    return v;
}

/* Notes that the program uses a feature that the firmware may leave out. It is an
 * error if the firmware has left it out. */
static void need(comp_t *c, unsigned bit)
{
    static const char *const names[] = MUI_SC_NEEDS_NAMES;
    const unsigned excluded = c->in->without | (c->in->no_float ? MUI_SC_NEEDS_FLOAT : 0);
    if (excluded & bit) {
        int i = 0;
        while (!(bit >> i & 1u)) i++;
        fail(c, &c->tok[c->pos ? c->pos - 1 : 0], "this firmware leaves this out: it is built with `%s=0`", names[i]);
    }
    c->needs = (uint16_t)(c->needs | bit);
}

/* An opcode of a group that a firmware can leave out */
static void gop(comp_t *c, unsigned bit, uint8_t v)
{
    need(c, bit);
    op(c, v);
}

static void sys(comp_t *c, mui_sc_sys_t what)
{
    if (what == MUI_SC_SYS_AFTER || what == MUI_SC_SYS_EVERY || what == MUI_SC_SYS_CANCEL) need(c, MUI_SC_NEEDS_TIMERS);
    if (what == MUI_SC_SYS_ANIMATE) need(c, MUI_SC_NEEDS_ANIM);
    if (what == MUI_SC_SYS_ON || what == MUI_SC_SYS_OFF) need(c, MUI_SC_NEEDS_ATTACH);
    if (what == MUI_SC_SYS_ITEMS || what == MUI_SC_SYS_POINT_SET || what == MUI_SC_SYS_POINT) need(c, MUI_SC_NEEDS_LISTS);
    if (what == MUI_SC_SYS_ADD || what == MUI_SC_SYS_COPY) need(c, MUI_SC_NEEDS_TEMPLATES);
    op(c, OP_SYS);
    u8(c, what);
}

static val_t null_element(void)
{
    val_t v = value(T_ELEM);
    v.literal = true;           /* it fits every kind of element */
    return v;
}

static void string_arg(comp_t *c, const char *what)
{
    const tok_t *at = cur(c);
    if (array_arg(c, what, false).t.base != T_CHAR) fail(c, at, "%s needs a string", what);
}

static void int_arg(comp_t *c)
{
    const tok_t *at = cur(c);
    coerce(c, at, load(c, at, expression(c)), T_INT);
}

/* The handler of a timer: the name of a function that takes nothing */
static void handler_arg(comp_t *c)
{
    const tok_t *t = cur(c);
    func_t *f = t->kind == TK_NAME ? find_func(c, t) : NULL;
    if (!f || f->board || f->ret != T_VOID || f->nparams) fail(c, t, "a timer needs a `void` function with no parameters");
    if (t->len > 23) fail(c, t, "the name of a timer's function holds at most 23 bytes");
    advance(c);
    push(c, (int32_t)name_add(c, t->s, (size_t)t->len));
}

/* The functions that the host carries out */
static val_t host_function(comp_t *c, const tok_t *name)
{
    val_t r = value(T_BOOL);
    if (c->constant) fail(c, name, "the first value of a static can't call a function");
    if (tok_is(name, "after") || tok_is(name, "every")) {
        int_arg(c);
        expect(c, ",");
        handler_arg(c);
        sys(c, tok_is(name, "after") ? MUI_SC_SYS_AFTER : MUI_SC_SYS_EVERY);
        r = value(T_INT);
    } else if (tok_is(name, "cancel")) {
        int_arg(c);
        sys(c, MUI_SC_SYS_CANCEL);
    } else if (tok_is(name, "navigate")) {
        string_arg(c, "`navigate`");
        sys(c, MUI_SC_SYS_NAVIGATE);
    } else if (tok_is(name, "back")) {
        sys(c, MUI_SC_SYS_BACK);
    } else if (tok_is(name, "millis")) {
        sys(c, MUI_SC_SYS_MILLIS);
        r = value(T_INT);
    } else if (tok_is(name, "event_stop")) {
        sys(c, MUI_SC_SYS_STOP);
        r = value(T_VOID);
    } else {
        /* each `find` and `event_source` keeps its `id` in a place of its own */
        if (c->globals > MAX_GLOBALS - MUI_MAX_SCRIPT_ID) fail(c, name, "the variables are too large");
        address(c, false, c->globals);
        c->globals += MUI_MAX_SCRIPT_ID;
        if (tok_is(name, "find")) {
            string_arg(c, "`find`");
            sys(c, MUI_SC_SYS_FIND);
        } else {
            sys(c, MUI_SC_SYS_SOURCE);
        }
        r = value(T_ELEM);
    }
    expect(c, ")");
    return r;
}

/* A part of a format text that holds no `%`, as a string */
static void text_part(comp_t *c, const tok_t *fmt, int from, int to)
{
    tok_t part = *fmt;
    part.s = fmt->s + from - 1;         /* `string_literal()` drops one byte at each end */
    part.len = to - from + 2;
    string_literal(c, &part);
}

/* `"text %d", a)`: writes the string into the array whose address and length are
 * in the frame at `slot`. The format is known here, so no parsing runs later. */
static void format_text(comp_t *c, uint32_t slot)
{
    const tok_t *fmt = cur(c);
    if (fmt->kind != TK_STRING) fail(c, fmt, "the format must be a text in quotes");
    advance(c);
#define DST() do { op(c, OP_LDREF); u16(c, slot); } while (0)
    DST();
    text_part(c, fmt, 1, 1);            /* empty */
    gop(c, MUI_SC_NEEDS_STRINGS, OP_STRCPY);
    int end = fmt->len - 1, from = 1;
    for (int i = 1; i < end; i++) {
        if (fmt->s[i] == '\\') { i++; continue; }
        if (fmt->s[i] != '%') continue;
        if (i > from) { DST(); text_part(c, fmt, from, i); gop(c, MUI_SC_NEEDS_STRINGS, OP_STRCAT); }
        if (i + 1 < end && fmt->s[i + 1] == '%') { from = ++i; continue; }
        int width = 0, decimals = -1;
        bool zero = i + 1 < end && fmt->s[i + 1] == '0';
        for (i++; i < end && is_digit(fmt->s[i]) && width < 100; i++) width = width * 10 + fmt->s[i] - '0';
        if (i + 1 < end && fmt->s[i] == '.' && is_digit(fmt->s[i + 1])) { decimals = fmt->s[i + 1] - '0'; i += 2; }
        char kind = i < end ? fmt->s[i] : 0;
        from = i + 1;
        bool right = (kind == 'd' && decimals < 0 && (!width || (zero && width <= 20))) ||
                     (kind == 'f' && !width && decimals <= 6) || ((kind == 's' || kind == 'c') && !width && decimals < 0);
        if (!right) fail(c, fmt, "a format holds `%%d`, `%%0Nd`, `%%f`, `%%.Nf`, `%%s`, `%%c`, and `%%%%`");
        if (!eat(c, ",")) fail(c, cur(c), "the format needs a value for each `%%`");
        DST();
        const tok_t *at = cur(c);
        if (kind == 's') {
            string_arg(c, "`%s`");
            gop(c, MUI_SC_NEEDS_STRINGS, OP_STRCAT);
        } else {
            val_t v = load(c, at, expression(c));
            if (kind == 'f') coerce(c, at, v, T_FLOAT);
            else coerce(c, at, v, T_INT);
            gop(c, MUI_SC_NEEDS_STRINGS, OP_FMT);
            u8(c, kind == 'd' ? FMT_INT : kind == 'c' ? FMT_CHAR : decimals < 0 ? FMT_FLOAT : FMT_FIXED);
            u8(c, (unsigned)(kind == 'd' ? width : decimals < 0 ? 0 : decimals));
        }
    }
    if (end > from) { DST(); text_part(c, fmt, from, end); gop(c, MUI_SC_NEEDS_STRINGS, OP_STRCAT); }
#undef DST
    if (is(c, ",")) fail(c, cur(c), "there are more values than `%%` in the format");
}

/* `asset("name")`: the name is in quotes, so that a tool can check it and list it */
static val_t asset_find(comp_t *c)
{
    need(c, MUI_SC_NEEDS_ASSETS);
    const tok_t *t = cur(c);
    if (t->kind != TK_STRING || memchr(t->s, '\\', (size_t)t->len)) fail(c, t, "`asset` needs a name in quotes");
    advance(c);
    const char *s = t->s + 1;
    size_t n = (size_t)t->len - 2;
    bool known = !c->in->assets;
    for (size_t i = 0; !known && i < c->in->asset_count; i++)
        known = strlen(c->in->assets[i]) == n && !memcmp(c->in->assets[i], s, n);
    if (!known) fail(c, t, "there is no data asset `%.*s`", (int)n, s);
    push(c, (int32_t)name_add(c, s, n));
    op(c, OP_ASSET);
    u8(c, AS_FIND);
    u16(c, 0);
    return value(T_INT);
}

/* The array, variable, or struct that `asset_read` fills. Leaves its address and count. */
static uint32_t asset_target(comp_t *c)
{
    const tok_t *at = cur(c);
    val_t v = expression(c);
    bool pointer = v.kind != V_ARRAY && v.t.base == T_PTR;
    uint8_t base = pointer ? v.t.to : v.t.base;
    if ((v.kind != V_ARRAY && v.kind != V_LVALUE && !pointer) || base == T_VOID || base == T_ELEM || base >= T_PTR)
        fail(c, at, "`asset_read` fills a variable, a struct, or an array of numbers or structs");
    if (v.t.is_const) fail(c, at, "`asset_read` writes it, and this one is read-only");
    type_t of = v.t;
    of.base = base;
    if (pointer) load(c, at, v);
    if (v.kind != V_ARRAY) push(c, 1);
    return size_of(c, of);
}

static val_t asset_function(comp_t *c, const tok_t *name)
{
    need(c, MUI_SC_NEEDS_ASSETS);
    static const struct { const char *name; uint8_t size; } get[] = {
        { "asset_u8", 1 }, { "asset_i8", 9 }, { "asset_u16", 2 }, { "asset_i16", 10 }, { "asset_i32", 4 } };
    if (c->constant) fail(c, name, "the first value of a static can't call a function");
    if (tok_is(name, "asset")) {
        val_t r = asset_find(c);
        expect(c, ")");
        return r;
    }
    int_arg(c);                                     /* the handle */
    unsigned what = AS_SIZE, size = 0;
    if (!tok_is(name, "asset_size")) {
        expect(c, ",");
        int_arg(c);                                 /* the offset */
        if (tok_is(name, "asset_read")) {
            expect(c, ",");
            what = AS_READ;
            size = asset_target(c);
        } else if (tok_is(name, "asset_text")) {
            expect(c, ",");
            const tok_t *at = cur(c);
            if (array_arg(c, "`asset_text`", true).t.base != T_CHAR) fail(c, at, "`asset_text` needs a char array");
            what = AS_TEXT;
            size = 1;
        } else {
            what = AS_GET;
            for (size_t i = 0; i < sizeof get / sizeof get[0]; i++)
                if (tok_is(name, get[i].name)) size = get[i].size;
        }
    }
    op(c, OP_ASSET);
    u8(c, what);
    u16(c, size);
    expect(c, ")");
    return value(T_INT);
}

static bool is_asset_name(const tok_t *t)
{
    static const char *const names[] = { "asset", "asset_size", "asset_read", "asset_text", "asset_u8", "asset_i8",
                                         "asset_u16", "asset_i16", "asset_i32" };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (tok_is(t, names[i])) return true;
    return false;
}

/* `template("Name" [, parent])`, after the `(`: a new copy, typed as that template */
static val_t template_call(comp_t *c, const tok_t *name)
{
    if (c->constant) fail(c, name, "the first value of a static can't call a function");
    const tok_t *which = cur(c);
    if (which->kind != TK_STRING) fail(c, which, "`template` needs a name in quotes");
    advance(c);
    tok_t bare = *which;
    bare.s++;
    bare.len -= 2;
    bare.kind = TK_NAME;
    int tm = template_of(c, &bare);
    if (tm < 0) fail(c, which, "there is no template `%.*s`", bare.len, bare.s);
    if (eat(c, ",")) {
        const tok_t *at = cur(c);
        val_t into = expression(c);
        if (into.t.base != T_ELEM) fail(c, at, "expected an element to put the copy in");
        load(c, at, into);
    } else {
        push(c, MUI_SC_ON_SCREEN);
    }
    gop(c, MUI_SC_NEEDS_TEMPLATES, OP_NEW);
    u16(c, template_name(c, tm));
    expect(c, ")");
    return copy_value(c, tm);
}

static val_t builtin(comp_t *c, const tok_t *name)
{
    expect(c, "(");
    const tok_t *at = cur(c);
    val_t r = value(T_VOID);
    if (tok_is(name, "after") || tok_is(name, "every") || tok_is(name, "cancel") || tok_is(name, "navigate") ||
        tok_is(name, "back") || tok_is(name, "find") ||
        tok_is(name, "event_source") || tok_is(name, "event_stop") || tok_is(name, "millis"))
        return host_function(c, name);
    if (tok_is(name, "template")) return template_call(c, name);
    if (is_asset_name(name)) return asset_function(c, name);
    if (tok_is(name, "format")) {
        if (!c->f) fail(c, name, "`format` belongs in a function");
        uint32_t slot = take_frame(c, name, 8);
        val_t dst = array_arg(c, "`format`", true);
        if (dst.t.base != T_CHAR) fail(c, at, "`format` needs a char array");
        op(c, OP_STREF);
        u16(c, slot);
        expect(c, ",");
        format_text(c, slot);
    } else if (tok_is(name, "print")) {
        val_t v = expression(c);
        if (v.kind == V_ARRAY) {
            if (v.t.base != T_CHAR) fail(c, at, "`print` takes one value or a string");
            gop(c, MUI_SC_NEEDS_STRINGS, OP_PRINTS);
        } else {
            v = load(c, at, v);
            not_element(c, at, v);
            gop(c, MUI_SC_NEEDS_STRINGS, v.t.base == T_FLOAT ? OP_PRINTF : OP_PRINTI);
        }
    } else if (tok_is(name, "len")) {
        const tok_t *of = cur(c);
        val_t a = expression(c);
        if (a.kind != V_ARRAY && a.kind != V_GRID) fail(c, of, "`len` needs an array");
        op(c, OP_LEN);
        r = value(T_INT);
    } else if (tok_is(name, "parse_int")) {
        if (array_arg(c, "`parse_int`", false).t.base != T_CHAR) fail(c, at, "`parse_int` needs a char array");
        gop(c, MUI_SC_NEEDS_STRINGS, OP_PARSEINT);
        r = value(T_INT);
    } else if (tok_is(name, "strlen")) {
        if (array_arg(c, "`strlen`", false).t.base != T_CHAR) fail(c, at, "`strlen` needs a char array");
        gop(c, MUI_SC_NEEDS_STRINGS, OP_STRLEN);
        r = value(T_INT);
    } else {
        bool cmp = tok_is(name, "strcmp");
        if (array_arg(c, "this function", !cmp).t.base != T_CHAR) fail(c, at, "expected a char array");
        expect(c, ",");
        at = cur(c);
        if (array_arg(c, "this function", false).t.base != T_CHAR) fail(c, at, "expected a char array");
        gop(c, MUI_SC_NEEDS_STRINGS, cmp ? OP_STRCMP : tok_is(name, "strcpy") ? OP_STRCPY : OP_STRCAT);
        if (cmp) r = value(T_INT);
    }
    expect(c, ")");
    return r;
}

static val_t call(comp_t *c, const tok_t *name)
{
    func_t *f = find_func(c, name);
    if (!f) fail(c, name, "there is no function `%.*s`", name->len, name->s);
    if (c->constant) fail(c, name, "the first value of a static can't call a function");
    expect(c, "(");
    unsigned n = 0;
    while (!is(c, ")")) {
        const tok_t *at = cur(c);
        if (n >= f->nparams) fail(c, at, "`%.*s` takes %d arguments", name->len, name->s, f->nparams);
        type_t p = f->params[n++];
        val_t v = expression(c);
        if (p.array) {
            if (v.kind != (p.cols ? V_GRID : V_ARRAY) || v.t.base != p.base || (p.base == T_STRUCT && v.t.sdef != p.sdef) ||
                v.t.cols != p.cols) {
                if (p.cols) fail(c, at, "expected an array of %s[%ld]", type_name(p.base), (long)p.cols);
                fail(c, at, "expected an array of %s", type_name(p.base));
            }
            if (v.t.is_const && !p.is_const) fail(c, at, "this array is read-only, and the parameter isn't `const`");
        } else {
            coerce_to(c, at, load(c, at, v), p);
        }
        if (!eat(c, ",")) break;
    }
    if (n != f->nparams) fail(c, cur(c), "`%.*s` takes %d arguments", name->len, name->s, f->nparams);
    expect(c, ")");
    if (f->board) {
        op(c, OP_BOARD);
        u16(c, f->index);
        u8(c, f->cells);
    } else {
        op(c, OP_CALL);
        u16(c, f->index);
        if (c->f) {                     /* a `bind` calls from an empty frame */
            GROW(c, c->calls, c->call_cap, c->ncall + 1);
            c->calls[c->ncall].from = (uint32_t)(c->f - c->fn);
            c->calls[c->ncall++].to = (uint32_t)(f - c->fn);
        }
    }
    return value(f->ret);
}

static val_t variable(comp_t *c, const tok_t *name)
{
    sym_t *s = find_sym(c, name);
    for (size_t i = 0; !s && c->screen && i < c->in->element_count; i++) {
        const mui_sc_element_t *e = &c->in->elements[i];
        if (e->screen != c->screen || strlen(e->id) != (size_t)name->len || memcmp(e->id, name->s, (size_t)name->len)) continue;
        if (c->constant) fail(c, name, "the first value of a static can't use an element");
        push(c, (int32_t)c->element_names[i]);
        val_t v = value(T_ELEM);
        v.t.tag = tag_of(e->tag, strlen(e->tag));
        return v;
    }
    int tm = s && s->local ? -1 : template_around(c, name);       /* a part wins over a global */
    if (tm >= 0) {                      /* in a template's script: the copy, or a part of it */
        uint32_t where = MUI_SC_WHOLE;
        int part = part_of(c, tm, name, &where);
        if (part >= 0 || template_of(c, name) == tm) {
            if (c->constant) fail(c, name, "the first value of a static can't use an element");
            gop(c, MUI_SC_NEEDS_TEMPLATES, OP_HERE);
            u16(c, where);
            if (part < 0) return copy_value(c, tm);
            val_t v = value(T_ELEM);
            v.t.tag = tag_of(c->in->templates[tm].parts[part].tag, strlen(c->in->templates[tm].parts[part].tag));
            return v;
        }
    }
    if (!s) fail(c, name, "`%.*s` isn't declared", name->len, name->s);
    if (c->constant && s->local) fail(c, name, "the first value of a static can't use a local variable");
    val_t v = { s->t, V_LVALUE, false, 0 };
    if (s->t.array) {
        v.kind = s->t.cols ? V_GRID : V_ARRAY;
        if (s->ref) { op(c, OP_LDREF); u16(c, s->addr); }
        else { address(c, s->local, s->addr); push(c, s->t.len); }
    } else {
        address(c, s->local, s->addr);
    }
    return v;
}

static val_t primary(comp_t *c)
{
    const tok_t *t = cur(c);
    switch (t->kind) {
    case TK_INT: case TK_CHARLIT: {
        advance(c);
        push(c, (int32_t)t->ival);
        val_t v = value(t->kind == TK_CHARLIT ? T_CHAR : T_INT);
        v.literal = t->ival <= 255u;
        return v;
    }
    case TK_FLOAT:
        advance(c);
        push(c, (int32_t)t->ival);
        return value(T_FLOAT);
    case TK_STRING:
        advance(c);
        return string_literal(c, t);
    case TK_NAME:
        if (eat(c, "true") || eat(c, "false")) { push(c, tok_is(t, "true")); return value(T_BOOL); }
        if (eat(c, "NULL")) { push(c, MUI_SC_NULL); return null_element(); }
        if (tok_is(t, "print") || tok_is(t, "len") || tok_is(t, "parse_int") || tok_is(t, "strlen") || tok_is(t, "strcmp") || tok_is(t, "strcpy") ||
            tok_is(t, "strcat") || tok_is(t, "after") || tok_is(t, "every") || tok_is(t, "cancel") ||
            tok_is(t, "navigate") || tok_is(t, "back") || tok_is(t, "find") || tok_is(t, "event_source") || tok_is(t, "event_stop") || tok_is(t, "millis") || tok_is(t, "format") || tok_is(t, "template") ||
            is_asset_name(t)) {
            advance(c);
            return builtin(c, t);
        }
        if (reserved(t)) break;
        advance(c);
        return is(c, "(") ? call(c, t) : variable(c, t);
    default:
        if (eat(c, "(")) {
            val_t v = expression(c);
            expect(c, ")");
            return v;
        }
        break;
    }
    fail(c, t, t->kind == TK_EOF ? "the script ends in the middle of a statement" : "expected a value");
    return value(T_INT);
}

/* `++` and `--`, with the address on the stack */
static val_t step_by_one(comp_t *c, const tok_t *at, val_t v, bool down, bool postfix)
{
    if (v.kind != V_LVALUE || v.t.is_const || v.t.base == T_BOOL || v.t.base == T_VOID || v.t.base >= T_ELEM)
        fail(c, at, "`%.*s` needs a variable", at->len, at->s);
    uint8_t base = v.t.base;
    float one = 1.0f;
    int32_t bits;
    memcpy(&bits, &one, 4);
    op(c, OP_DUP);
    op(c, base == T_CHAR ? OP_LD1 : OP_LD4);
    push(c, base == T_FLOAT ? bits : 1);
    op(c, base == T_FLOAT ? (down ? OP_FSUB : OP_FADD) : (down ? OP_SUB : OP_ADD));
    op(c, base == T_CHAR ? OP_ST1 : OP_ST4);
    if (postfix) {          /* the old value is the new one, stepped back */
        push(c, base == T_FLOAT ? bits : 1);
        op(c, base == T_FLOAT ? (down ? OP_FADD : OP_FSUB) : (down ? OP_ADD : OP_SUB));
        if (base == T_CHAR) op(c, OP_CHAR);
    }
    return value(base);
}

static const char *const assigns[] = { "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=" };
enum { ASSIGNS = sizeof assigns / sizeof assigns[0] };

/* Reads a member of the element on the stack. A text goes into a buffer of its
 * own, one for each place that reads it. */
static val_t read_member(comp_t *c, const tok_t *at, uint8_t prop)
{
    if (prop != PR_TEXT) {
        op(c, OP_EGET);
        u8(c, prop);
        return value(bool_member(prop) ? T_BOOL : T_INT);
    }
    if (c->globals > MAX_GLOBALS - MUI_MAX_SCRIPT_TEXT) fail(c, at, "the variables are too large");
    uint32_t addr = c->globals;
    c->globals += MUI_MAX_SCRIPT_TEXT;
    address(c, false, addr);
    push(c, MUI_MAX_SCRIPT_TEXT);
    op(c, OP_EGETS);
    address(c, false, addr);
    push(c, MUI_MAX_SCRIPT_TEXT);
    val_t v = { { T_CHAR, true, true, MUI_MAX_SCRIPT_TEXT, 0, 0, 0, 0 }, V_ARRAY, false, 0 };
    return v;
}

static bool is_method(const tok_t *t)
{
    return tok_is(t, "remove") || tok_is(t, "clear") || tok_is(t, "animate") || tok_is(t, "on") || tok_is(t, "off") ||
           tok_is(t, "get") || tok_is(t, "set") || tok_is(t, "items") || tok_is(t, "push") || tok_is(t, "point") ||
           tok_is(t, "set_point") || tok_is(t, "focus");
}

/* `element->name(...)`, with the element on the stack */
static val_t method(comp_t *c, const tok_t *name)
{
    expect(c, "(");
    if (tok_is(name, "on") || tok_is(name, "off")) {
        static const char *const events[] = { "\"click\"", "\"change\"", "\"submit\"" };
        const tok_t *t = cur(c);
        int ev = 0;
        while (ev < 3 && !(t->kind == TK_STRING && (size_t)t->len == strlen(events[ev]) && !memcmp(t->s, events[ev], (size_t)t->len))) ev++;
        if (ev == 3) fail(c, t, "an event is \"click\", \"change\", or \"submit\"");
        advance(c);
        push(c, ev);
        if (tok_is(name, "off")) {
            sys(c, MUI_SC_SYS_OFF);
        } else {
            expect(c, ",");
            const tok_t *h = cur(c);
            func_t *f = h->kind == TK_NAME ? find_func(c, h) : NULL;
            if (!f || f->board || f->ret != T_VOID || f->nparams > 1 || (f->nparams && f->params[0].base != T_ELEM))
                fail(c, h, "a handler is a `void` function that takes nothing, or the element");
            advance(c);
            push(c, (int32_t)name_add(c, h->s, (size_t)h->len));
            sys(c, MUI_SC_SYS_ON);
        }
    } else if (tok_is(name, "get")) {
        string_arg(c, "`get`");
        sys(c, MUI_SC_SYS_GET);
        expect(c, ")");
        return value(T_INT);
    } else if (tok_is(name, "set")) {
        string_arg(c, "`set`");
        expect(c, ",");
        int_arg(c);
        sys(c, MUI_SC_SYS_SET);
    } else if (tok_is(name, "items")) {
        string_arg(c, "`items`");
        sys(c, MUI_SC_SYS_ITEMS);
    } else if (tok_is(name, "push") || tok_is(name, "set_point")) {
        int_arg(c);                         /* the series */
        expect(c, ",");
        if (tok_is(name, "push")) {
            push(c, -1);
        } else {
            int_arg(c);
            expect(c, ",");
        }
        int_arg(c);
        sys(c, MUI_SC_SYS_POINT_SET);
    } else if (tok_is(name, "point")) {
        int_arg(c);
        expect(c, ",");
        int_arg(c);
        sys(c, MUI_SC_SYS_POINT);
        expect(c, ")");
        return value(T_INT);
    } else if (tok_is(name, "focus")) {
        sys(c, MUI_SC_SYS_FOCUS);
    } else if (tok_is(name, "remove")) {
        sys(c, MUI_SC_SYS_REMOVE);
    } else if (tok_is(name, "clear")) {
        sys(c, MUI_SC_SYS_CLEAR);
    } else {
        string_arg(c, "`animate`");
        expect(c, ",");
        int_arg(c);
        expect(c, ",");
        int_arg(c);
        int ease = MUI_SC_EASE_OUT;
        if (eat(c, ",")) {                  /* the easing, by name, checked here */
            static const char *const names[] = MUI_SC_EASE_NAMES;
            const tok_t *t = cur(c);
            const int count = (int)(sizeof names / sizeof names[0]);
            for (ease = 0; ease < count; ease++)
                if (t->kind == TK_STRING && (size_t)t->len == strlen(names[ease]) + 2 &&
                    !memcmp(t->s + 1, names[ease], (size_t)t->len - 2)) break;
            if (ease == count) fail(c, t, "an easing is \"linear\", \"in\", \"out\", \"inout\", \"overshoot\", or \"bounce\"");
            advance(c);
            if (ease >= 4) need(c, MUI_SC_NEEDS_EASING);
        }
        push(c, ease);
        sys(c, MUI_SC_SYS_ANIMATE);
    }
    expect(c, ")");
    return value(T_BOOL);
}

/* `element.name`: leaves it for an assignment, or reads it */
static val_t member(comp_t *c, const tok_t *at, val_t element)
{
    uint8_t tag = element.t.tag;
    load(c, at, element);
    const tok_t *name = cur(c);
    int tm = element.t.sdef - 1;
    if (tm >= 0 && !(is_method(name) && tok_is(&c->tok[c->pos + 1], "("))) {
        uint32_t where = 0;
        int part = part_of(c, tm, name, &where), known = 0;
        while (known < PR_COUNT && !tok_is(name, props[known])) known++;
        if (part >= 0 && known == PR_COUNT) {
            advance(c);
            gop(c, MUI_SC_NEEDS_TEMPLATES, OP_PART);
            u16(c, where);
            val_t v = value(T_ELEM);
            v.t.tag = tag_of(c->in->templates[tm].parts[part].tag, strlen(c->in->templates[tm].parts[part].tag));
            return v;
        }
        if (known == PR_COUNT)
            fail(c, name, "`%s` has no part or member `%.*s`", c->in->templates[tm].name, name->len, name->s);
    }
    if (name->kind == TK_NAME && is_method(name) && tok_is(&c->tok[c->pos + 1], "(")) {
        advance(c);
        return method(c, name);
    }
    uint8_t prop = 0;
    while (prop < PR_COUNT && !tok_is(name, props[prop])) prop++;
    if (name->kind != TK_NAME || prop == PR_COUNT || !has_member(tag, prop))
        fail(c, name, "a `%s` has no member `%.*s`", tag < TAGS ? tags[tag] : "element", name->len, name->s);
    advance(c);
    for (int i = 0; i < ASSIGNS; i++)
        if (is(c, assigns[i])) {
            if (prop == PR_CHOICE) fail(c, name, "`choice` is read-only");
            val_t v = value(bool_member(prop) ? T_BOOL : prop == PR_TEXT ? T_CHAR : T_INT);
            v.kind = V_MEMBER;
            v.prop = prop;
            return v;
        }
    return read_member(c, at, prop);
}

/* `.name` of a struct, with its address on the stack */
static val_t field(comp_t *c, val_t v)
{
    const struct_t *s = &c->structs[v.t.sdef];
    const tok_t *name = cur(c);
    for (unsigned i = 0; i < s->n; i++) {
        if (name->kind != TK_NAME || !same(s->field[i].name, name)) continue;
        advance(c);
        if (s->field[i].offset) { push(c, (int32_t)s->field[i].offset); op(c, OP_ADD); }
        val_t r = { s->field[i].t, V_LVALUE, false, 0 };
        r.t.is_const = v.t.is_const;
        if (r.t.array) { r.kind = V_ARRAY; push(c, r.t.len); }
        return r;
    }
    fail(c, name, "`%.*s` has no field `%.*s`", s->name->len, s->name->s, name->len, name->s);
    return v;
}

static val_t postfix(comp_t *c)
{
    val_t v = primary(c);
    for (;;) {
        const tok_t *at = cur(c);
        if (eat(c, "[")) {
            if (v.kind != V_ARRAY && v.kind != V_GRID) fail(c, at, "only an array takes `[`");
            const tok_t *i = cur(c);
            val_t index = load(c, i, expression(c));
            if (!integral(index.t.base)) fail(c, i, "an index must be a number without a point");
            expect(c, "]");
            if (v.kind == V_GRID) {             /* a row is an array: its address and the values in it */
                gop(c, MUI_SC_NEEDS_ARRAYS, OP_INDEXW);
                u16(c, size_of(c, v.t) * (uint32_t)v.t.cols);
                push(c, v.t.cols);
                v.kind = V_ARRAY;
                v.t.len = v.t.cols;
                v.t.cols = 0;
                continue;
            }
            if (v.t.base == T_STRUCT) { gop(c, MUI_SC_NEEDS_ARRAYS, OP_INDEXW); u16(c, c->structs[v.t.sdef].size); }
            else { gop(c, MUI_SC_NEEDS_ARRAYS, OP_INDEX); u8(c, element_size(v.t.base)); }
            v.kind = V_LVALUE;
            v.t.array = false;
        } else if (is(c, "++") || is(c, "--")) {
            advance(c);
            v = step_by_one(c, at, v, at->s[0] == '-', true);
        } else if (is(c, ".") || is(c, "->")) {
            advance(c);
            if (v.kind == V_ARRAY || v.kind == V_GRID) fail(c, at, "an array has no members: index it first");
            if (v.t.base == T_PTR && v.t.to == T_STRUCT) {
                v = load(c, at, v);
                v.t.base = T_STRUCT;
                v.kind = V_LVALUE;
            }
            if (v.t.base == T_STRUCT) v = field(c, v);
            else if (v.t.base == T_ELEM) v = member(c, at, v);
            else fail(c, at, "this has no members");
        } else {
            return v;
        }
    }
}

static val_t unary(comp_t *c)
{
    const tok_t *t = cur(c);
    if (++c->nesting > MAX_NESTING) fail(c, t, "this is nested too deeply");
    val_t r;
    if (eat(c, "-")) {
        r = load(c, t, unary(c));
        not_element(c, t, r);
        op(c, r.t.base == T_FLOAT ? OP_FNEG : OP_NEG);
        if (r.t.base != T_FLOAT) r = value(T_INT);
        r.literal = false;
    } else if (eat(c, "!")) {
        condition(c, t, unary(c));
        op(c, OP_NOT);
        r = value(T_BOOL);
    } else if (eat(c, "~")) {
        r = load(c, t, unary(c));
        if (!integral(r.t.base)) fail(c, t, "`~` needs a number without a point");
        op(c, OP_BNOT);
        r = value(T_INT);
    } else if (is(c, "++") || is(c, "--")) {
        advance(c);
        r = step_by_one(c, t, unary(c), t->s[0] == '-', false);
    } else if (is(c, "(") && c->tok[c->pos + 1].kind == TK_NAME && tok_is(&c->tok[c->pos + 2], "*") &&
               tok_is(&c->tok[c->pos + 3], ")") &&
               tag_of(c->tok[c->pos + 1].s, (size_t)c->tok[c->pos + 1].len) < TAGS) {
        advance(c);
        const tok_t *tag_name = advance(c);
        uint8_t tag = tag_of(tag_name->s, (size_t)tag_name->len);
        advance(c);
        advance(c);
        r = load(c, t, unary(c));
        if (r.t.base != T_ELEM) fail(c, t, "only an element can be cast to an element type");
        /* NULL unless the element has the member that sets this kind apart */
        static const uint8_t apart[] = { PR_VALUE, PR_CHECKED, PR_SELECTED, PR_TEXT };
        for (size_t i = 0; tag && i < sizeof apart; i++)
            if (has_member(tag, apart[i])) {
                push(c, apart[i]);
                sys(c, MUI_SC_SYS_IS);
                break;
            }
        r = value(T_ELEM);
        r.t.tag = tag;
    } else if (is(c, "(") && type_word(&c->tok[c->pos + 1]) > 0) {
        advance(c);
        uint8_t to = (uint8_t)type_word(advance(c));
        expect(c, ")");
        r = load(c, t, unary(c));
        not_element(c, t, r);
        if (to == T_FLOAT) { if (r.t.base != T_FLOAT) op(c, OP_I2F); }
        else {
            if (r.t.base == T_FLOAT) op(c, OP_F2I);
            if (to == T_CHAR) op(c, OP_CHAR);
            if (to == T_BOOL) op(c, OP_BOOL);
        }
        r = value(to);
    } else if (eat(c, "&")) {
        r = unary(c);
        if (r.kind != V_LVALUE || r.t.base >= T_PTR || r.t.base == T_ELEM) fail(c, t, "`&` needs a variable, a field, or an array element");
        r.t.to = r.t.base;
        r.t.base = T_PTR;
        r.kind = V_VALUE;
    } else if (eat(c, "*")) {
        r = load(c, t, unary(c));
        if (r.t.base != T_PTR) fail(c, t, "only a pointer takes `*`");
        r.t.base = r.t.to;
        r.kind = V_LVALUE;
    } else {
        r = postfix(c);
    }
    c->nesting--;
    return r;
}

typedef struct { const char *text; uint8_t prec, iop, fop; } binop_t;
static const binop_t binops[] = {
    { "|", 3, OP_OR, 0 }, { "^", 4, OP_XOR, 0 }, { "&", 5, OP_AND, 0 },
    { "==", 6, OP_EQ, OP_FEQ }, { "!=", 6, OP_NE, OP_FNE },
    { "<", 7, OP_LT, OP_FLT }, { "<=", 7, OP_LE, OP_FLE }, { ">", 7, OP_GT, OP_FGT }, { ">=", 7, OP_GE, OP_FGE },
    { "<<", 8, OP_SHL, 0 }, { ">>", 8, OP_SHR, 0 },
    { "+", 9, OP_ADD, OP_FADD }, { "-", 9, OP_SUB, OP_FSUB },
    { "*", 10, OP_MUL, OP_FMUL }, { "/", 10, OP_DIV, OP_FDIV }, { "%", 10, OP_MOD, 0 },
};

/* Applies an operator to the two values on the stack */
static val_t apply(comp_t *c, const tok_t *at, const binop_t *b, val_t l, val_t r)
{
    bool compare = b->prec == 6 || b->prec == 7;
    if (l.t.base == T_PTR || r.t.base == T_PTR) {
        const type_t *p = l.t.base == T_PTR ? &l.t : &r.t;
        const val_t *other = l.t.base == T_PTR ? &r : &l;
        bool same_type = other->t.base == T_PTR && other->t.to == p->to && (p->to != T_STRUCT || other->t.sdef == p->sdef);
        if (b->prec != 6 || (!same_type && !(other->t.base == T_ELEM && other->literal)))
            fail(c, at, "a pointer can only be compared with one of its type or `NULL`, by `==` or `!=`");
        op(c, b->iop);
        return value(T_BOOL);
    }
    if (l.t.base == T_ELEM || r.t.base == T_ELEM) {
        /* one element can be written two ways, so only `NULL` compares */
        if (b->prec != 6 || l.t.base != r.t.base || !(l.literal || r.literal))
            fail(c, at, "an element can only be compared with `NULL`, by `==` or `!=`");
        op(c, b->iop);
        return value(T_BOOL);
    }
    not_element(c, at, l);
    not_element(c, at, r);
    if (l.t.base == T_FLOAT || r.t.base == T_FLOAT) {
        if (!b->fop) fail(c, at, "`%s` needs numbers without a point", b->text);
        if (l.t.base != T_FLOAT) op(c, OP_I2F1);
        if (r.t.base != T_FLOAT) op(c, OP_I2F);
        op(c, b->fop);
        return value(compare ? T_BOOL : T_FLOAT);
    }
    op(c, b->iop);
    return value(compare ? T_BOOL : T_INT);
}

static val_t binary(comp_t *c, int min)
{
    val_t l = unary(c);
    for (;;) {
        const tok_t *at = cur(c);
        if (min <= 2 && (is(c, "&&") || is(c, "||"))) {
            bool or_ = is(c, "||");
            int prec = or_ ? 1 : 2;
            if (prec < min) return l;
            advance(c);
            condition(c, at, l);
            op(c, OP_BOOL);
            op(c, OP_DUP);
            size_t skip = jump(c, or_ ? OP_JNZ : OP_JZ);
            op(c, OP_DROP);
            condition(c, at, binary(c, prec + 1));
            op(c, OP_BOOL);
            patch(c, skip, c->cur->n);
            l = value(T_BOOL);
            continue;
        }
        const binop_t *b = NULL;
        for (size_t i = 0; i < sizeof binops / sizeof binops[0]; i++)
            if (tok_is(at, binops[i].text) && binops[i].prec >= min) b = &binops[i];
        if (!b) return l;
        advance(c);
        l = load(c, at, l);
        val_t r = load(c, at, binary(c, b->prec + 1));
        l = apply(c, at, b, l, r);
    }
}

static val_t ternary(comp_t *c)
{
    val_t v = binary(c, 1);
    const tok_t *at = cur(c);
    if (!eat(c, "?")) return v;
    condition(c, at, v);
    size_t other = jump(c, OP_JZ);
    val_t a = expression(c);
    if (a.kind != V_ARRAY) a = load(c, at, a);
    size_t done = jump(c, OP_JMP);
    patch(c, other, c->cur->n);
    expect(c, ":");
    val_t b = ternary(c);
    if (a.kind == V_ARRAY || b.kind == V_ARRAY) {      /* two texts: an address and a length either way */
        if (a.kind != V_ARRAY || b.kind != V_ARRAY || a.t.base != T_CHAR || b.t.base != T_CHAR)
            fail(c, at, "both sides of `?:` must have the same type");
        patch(c, done, c->cur->n);
        a.t.is_const = a.t.is_const || b.t.is_const;
        a.t.len = -1;
        return a;
    }
    b = load(c, at, b);
    if (a.t.base >= T_ELEM || b.t.base >= T_ELEM) {
        /* `NULL` takes the type of the other side */
        val_t r = a.t.base == T_ELEM && a.literal ? b : a, o = a.t.base == T_ELEM && a.literal ? a : b;
        coerce_to(c, at, o, r.t);
        patch(c, done, c->cur->n);
        r.literal = a.literal && b.literal;
        return r;
    }
    if (a.t.base != b.t.base && !(integral(a.t.base) && integral(b.t.base)))
        fail(c, at, "both sides of `?:` must have the same type");
    patch(c, done, c->cur->n);
    return value(a.t.base == b.t.base ? a.t.base : T_INT);
}

/* Copies the struct that the next expression names to the one on the stack */
static void copy_struct(comp_t *c, const tok_t *at, type_t to)
{
    val_t from = expression(c);
    if (from.kind != V_LVALUE || from.t.base != T_STRUCT || from.t.sdef != to.sdef)
        fail(c, at, "expected a `%.*s`", c->structs[to.sdef].name->len, c->structs[to.sdef].name->s);
    gop(c, MUI_SC_NEEDS_ARRAYS, OP_COPY);
    u16(c, c->structs[to.sdef].size);
}

static val_t expression(comp_t *c)
{
    if (++c->nesting > MAX_NESTING) fail(c, cur(c), "this is nested too deeply");
    val_t l = ternary(c);
    const tok_t *at = cur(c);
    for (size_t i = 0; i < ASSIGNS; i++) {
        if (!is(c, assigns[i])) continue;
        advance(c);
        if (l.kind == V_MEMBER && l.prop == PR_TEXT) {
            if (i) fail(c, at, "use `=` for a text");
            if (array_arg(c, "`text`", false).t.base != T_CHAR) fail(c, at, "a text is a string");
            op(c, OP_ESETS);
            l = value(T_VOID);
            break;
        }
        if (l.kind != V_LVALUE && l.kind != V_MEMBER)
            fail(c, at, "the left side of `%s` must be a variable", assigns[i]);
        if (l.t.is_const && l.t.base != T_PTR) fail(c, at, "this is read-only");
        if (l.t.base == T_STRUCT) {
            if (i) fail(c, at, "use `=` for a struct");
            copy_struct(c, at, l.t);
            break;
        }
        if (i && l.t.base >= T_ELEM) fail(c, at, "use `=` for an element or a pointer");
        uint8_t store = l.t.base == T_CHAR || l.t.base == T_BOOL ? OP_ST1 : OP_ST4;
        const binop_t *b = NULL;
        if (i) {
            size_t n = strlen(assigns[i]) - 1;
            for (size_t k = 0; k < sizeof binops / sizeof binops[0]; k++)
                if (strlen(binops[k].text) == n && !memcmp(binops[k].text, assigns[i], n)) b = &binops[k];
            op(c, OP_DUP);
            if (l.kind == V_MEMBER) { op(c, OP_EGET); u8(c, l.prop); }
            else op(c, store == OP_ST1 ? OP_LD1 : OP_LD4);
        }
        val_t r = load(c, at, expression(c));
        if (b) {
            val_t old = value(l.t.base);
            val_t result = apply(c, at, b, old, r);
            if (result.t.base == T_FLOAT && l.t.base != T_FLOAT)
                fail(c, at, "can't store a float in a %s without a cast", type_name(l.t.base));
            if (l.t.base == T_CHAR) op(c, OP_CHAR);
            if (l.t.base == T_BOOL) fail(c, at, "`%s` doesn't work on a bool", assigns[i]);
        } else {
            coerce_to(c, at, r, l.t);
        }
        if (l.kind == V_MEMBER) { op(c, OP_ESET); u8(c, l.prop); }
        else op(c, store);
        type_t kept = l.t;
        l = value(kept.base);
        l.t = kept;
        break;
    }
    c->nesting--;
    return l;
}

/* Compiles an expression whose value nothing uses */
static void discard(comp_t *c)
{
    val_t v = expression(c);
    if (v.kind == V_ARRAY || v.kind == V_GRID) { op(c, OP_DROP); op(c, OP_DROP); }
    else if (v.kind != V_VOID) op(c, OP_DROP);
}

/* --------------------------------------------------------------- declarations */

static uint32_t hash(uint32_t h, const char *s, size_t n)
{
    while (n--) h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

static uint32_t take_frame(comp_t *c, const tok_t *at, uint32_t size)
{
    uint32_t off = c->frame;
    if (size > 65532u || c->frame + size > 65532u) fail(c, at, "the local variables of this function are too large");
    c->frame += (size + 3u) & ~3u;
    if (c->frame > c->frame_max) c->frame_max = c->frame;
    return off;
}

static const char *type_name(uint8_t base);

static void copy_name(char *out, size_t size, const tok_t *t)
{
    snprintf(out, size, "%.*s", t->len, t->s);
}

static mui_sc_symbol_t *new_symbol(comp_t *c, const tok_t *name, mui_sc_symbol_kind_t kind, uint8_t screen)
{
    GROW(c, c->symbols->list, c->symbol_cap, c->symbols->count + 1);
    mui_sc_symbol_t *s = &c->symbols->list[c->symbols->count++];
    memset(s, 0, sizeof *s);
    copy_name(s->name, sizeof s->name, name);
    s->kind = kind;
    s->screen = screen;
    s->unit = name->unit;
    s->line = name->line;
    s->column = name->col;
    return s;
}

static void add_sym(comp_t *c, const tok_t *name, type_t t, bool local, bool ref, uint32_t addr)
{
    if (c->symbols) {
        mui_sc_symbol_t *v = new_symbol(c, name, MUI_SC_SYM_VARIABLE, c->screen);
        type_text(c, t, v->type, sizeof v->type);
        int n = (int)strlen(v->type);
        if (t.array && t.len > 0) snprintf(v->type + n, sizeof v->type - (size_t)n, "[%ld]", (long)t.len);
        else if (t.array) snprintf(v->type + n, sizeof v->type - (size_t)n, "[]");
        if (t.cols) {
            n = (int)strlen(v->type);
            snprintf(v->type + n, sizeof v->type - (size_t)n, "[%ld]", (long)t.cols);
        }
        if (c->f) copy_name(v->function, sizeof v->function, c->f->name);
    }
    GROW(c, c->sym, c->sym_cap, c->nsym + 1);
    sym_t s = { name, t, c->screen, local, ref, addr };
    c->sym[c->nsym++] = s;
}

/* `[ size ]` after a name. Returns the constant size, -1 for `[]`, or -2 after
 * it compiles a size that is known only at run time. */
static int32_t dimension(comp_t *c, bool may_vary)
{
    const tok_t *t = cur(c);
    if (eat(c, "]")) return -1;
    if (t->kind == TK_INT && tok_is(&c->tok[c->pos + 1], "]")) {
        advance(c);
        advance(c);
        if (!t->ival || t->ival > 1000000u) fail(c, t, "an array holds 1 to 1000000 elements");
        return (int32_t)t->ival;
    }
    if (!may_vary) fail(c, t, "the size of this array must be a number");
    val_t v = load(c, t, expression(c));
    if (!integral(v.t.base)) fail(c, t, "the size of an array must be a number without a point");
    expect(c, "]");
    return -2;
}

/* The `[n]` of an array of arrays, with `[` eaten */
static int32_t row_length(comp_t *c, const type_t *t)
{
    const tok_t *n = cur(c);
    if (n->kind != TK_INT || !tok_is(&c->tok[c->pos + 1], "]")) fail(c, n, "the size of a row must be a number");
    if (!n->ival || n->ival > 65535u / size_of(c, *t)) fail(c, n, "a row holds at most 65535 bytes");
    advance(c);
    advance(c);
    if (is(c, "[")) fail(c, cur(c), "an array has at most two sizes");
    return (int32_t)n->ival;
}

/* `{ { 1, 2 }, { 3 } }`, or `{ "a", "bc" }` for rows of chars. The rows that it doesn't name stay zero. */
static void grid_values(comp_t *c, type_t t, uint32_t addr, bool local)
{
    uint8_t base = t.base;
    uint32_t step = element_size(base), row = step * (uint32_t)t.cols;
    expect(c, "{");
    for (int32_t i = 0; !is(c, "}"); i++) {
        const tok_t *at = cur(c);
        if (i >= t.len) fail(c, at, "the array holds only %d rows", t.len);
        uint32_t start = addr + (uint32_t)i * row;
        if (base == T_CHAR && at->kind == TK_STRING) {
            address(c, local, start);
            push(c, t.cols);
            advance(c);
            val_t s = string_literal(c, at);
            if (s.t.len > t.cols) fail(c, at, "this text needs a row of %d", s.t.len);
            gop(c, MUI_SC_NEEDS_STRINGS, OP_STRCPY);
        } else {
            expect(c, "{");
            for (int32_t k = 0; !is(c, "}"); k++) {
                at = cur(c);
                if (k >= t.cols) fail(c, at, "a row holds only %d values", t.cols);
                address(c, local, start + (uint32_t)k * step);
                coerce(c, at, load(c, at, expression(c)), base);
                op(c, step == 1 ? OP_ST1 : OP_ST4);
                op(c, OP_DROP);
                if (!eat(c, ",")) break;
            }
            expect(c, "}");
        }
        if (!eat(c, ",")) break;
    }
    expect(c, "}");
}

/* One declaration after its type and name, as a global, a static, or a local */
static void declare(comp_t *c, const tok_t *name, type_t t, bool is_static, bool is_persist, bool is_const)
{
    bool global = !c->f, stored_global = global || is_static || is_persist;
    uint8_t base = t.base;
    bool reference = base == T_PTR || base == T_ELEM;
    t.is_const = is_const;
    if (reference && stored_global)
        fail(c, name, "a pointer or an element lives only in a local variable or a parameter");
    if (reference && is(c, "[")) fail(c, name, "arrays of pointers or elements aren't supported");
    if (base == T_VOID) fail(c, name, "a variable can't be void");
    if (global && template_around(c, name) >= 0) fail(c, name, "a template's script holds only functions");
    sym_t *other = global ? find_sym(c, name) : NULL;
    if (other && other->screen == c->screen) fail(c, name, "`%.*s` is declared twice", name->len, name->s);
    if (other) warn(c, name, "`%.*s` hides the root script's `%.*s`", name->len, name->s, name->len, name->s);
    if (global && !c->screen && is_static)
        warn(c, name, "`static` has no effect in the root script: its variables always stay");
    /* a screen's own variable starts again each time the screen loads */
    bool resets = global && c->screen && !is_static && !is_persist;
    if (find_func(c, name)) fail(c, name, "`%.*s` is already a function", name->len, name->s);

    buf_t *back = c->cur;
    if (stored_global) { c->cur = resets ? &c->enter[c->screen] : &c->init; c->constant = true; }
    if (resets) c->present[c->screen] = true;
    if (eat(c, "[")) {
        t.array = true;
        t.len = dimension(c, !stored_global);
        if (eat(c, "[")) {
            if (t.len < 0) fail(c, name, "an array of arrays needs two constant sizes");
            t.cols = row_length(c, &t);
        }
        if (t.len == -2) {
            if (is(c, "[")) fail(c, name, "an array of arrays needs two constant sizes");
            if (base == T_STRUCT) fail(c, name, "an array of structs needs a constant size");
            gop(c, MUI_SC_NEEDS_ARRAYS, OP_ALLOCA);
            c->stack_grows = true;
            u8(c, element_size(base));
            uint32_t slot = take_frame(c, name, 8);
            op(c, OP_STREF);
            u16(c, slot);
            t.len = -1;
            add_sym(c, name, t, true, true, slot);
            if (is(c, "=")) fail(c, cur(c), "an array sized at run time starts as zeros");
            c->cur = back;
            return;
        }
        if (t.len == -1) {          /* `char s[] = "text"` takes its size from the text */
            if (base != T_CHAR || !is(c, "=") || c->tok[c->pos + 1].kind != TK_STRING)
                fail(c, name, "give the size of the array");
            const tok_t *s = &c->tok[c->pos + 1];
            t.len = 1;
            for (int i = 1; i < s->len - 1; i++, t.len++)
                if (s->s[i] == '\\') i++;
        }
    }
    uint32_t item = size_of(c, t) * (t.cols ? (uint32_t)t.cols : 1u);    /* one value, or one row */
    if (t.array && (uint32_t)t.len > MAX_GLOBALS / item) fail(c, name, "the variables are too large");
    uint32_t bytes = item * (t.array ? (uint32_t)t.len : 1u);
    uint32_t addr;
    if (stored_global) {
        uint32_t align = align_of(c, t);
        c->globals = (c->globals + align - 1u) & ~(align - 1u);
        if (bytes > MAX_GLOBALS - c->globals) fail(c, name, "the variables are too large");
        addr = c->globals;
        c->globals += bytes;
    } else {
        addr = take_frame(c, name, bytes);
    }
    /* the name isn't visible in its own first value */
    if (resets) {               /* what a value doesn't name is zero again */
        address(c, false, addr);
        push(c, (int32_t)bytes);
        op(c, OP_ZERO);
    }
    if (eat(c, "=")) {
        const tok_t *at = cur(c);
        if (t.cols) {
            if (base == T_STRUCT) fail(c, at, "an array of structs starts as zeros");
            if (!stored_global) { address(c, true, addr); push(c, (int32_t)bytes); op(c, OP_ZERO); }
            grid_values(c, t, addr, !stored_global);
        } else if (t.array && at->kind == TK_STRING) {
            if (base != T_CHAR) fail(c, at, "only a char array takes a text");
            address(c, !stored_global, addr);
            push(c, t.len);
            advance(c);
            val_t s = string_literal(c, at);
            if (s.t.len > t.len) fail(c, at, "this text needs an array of %d", s.t.len);
            gop(c, MUI_SC_NEEDS_STRINGS, OP_STRCPY);
        } else if (base == T_STRUCT) {
            if (t.array) fail(c, at, "an array of structs starts as zeros");
            address(c, !stored_global, addr);
            copy_struct(c, at, t);
            op(c, OP_DROP);
        } else if (t.array) {
            expect(c, "{");
            if (!stored_global) { address(c, true, addr); push(c, (int32_t)bytes); op(c, OP_ZERO); }
            for (int32_t i = 0; !is(c, "}"); i++) {
                at = cur(c);
                if (i >= t.len) fail(c, at, "the array holds only %d values", t.len);
                address(c, !stored_global, addr + (uint32_t)i * element_size(base));
                coerce(c, at, load(c, at, expression(c)), base);
                op(c, element_size(base) == 1 ? OP_ST1 : OP_ST4);
                op(c, OP_DROP);
                if (!eat(c, ",")) break;
            }
            expect(c, "}");
        } else {
            address(c, !stored_global, addr);
            coerce_to(c, at, load(c, at, expression(c)), t);
            op(c, element_size(base) == 1 ? OP_ST1 : OP_ST4);
            op(c, OP_DROP);
        }
    } else if (reference) {                 /* 0 is an address, so `NULL` is written */
        address(c, true, addr);
        push(c, MUI_SC_NULL);
        op(c, OP_ST4);
        op(c, OP_DROP);
    } else if (!stored_global) {
        address(c, true, addr);
        push(c, (int32_t)bytes);
        op(c, OP_ZERO);
    }
    c->cur = back;
    c->constant = false;
    add_sym(c, name, t, !stored_global, false, addr);

    if (is_persist) {
        /* a new type or size is a new key, so an old value can't be read as the wrong thing */
        uint8_t kind[5] = { base, (uint8_t)t.array, (uint8_t)(bytes & 255), (uint8_t)(bytes >> 8), (uint8_t)(bytes >> 16) };
        uint32_t h = 2166136261u;
        if (c->screen) {        /* one name in two screens is two values */
            int unit = name->unit;
            const char *screen = c->in->units[unit].screen_name;
            h = screen ? hash(h, screen, strlen(screen)) : hash(h, (const char *)&c->screen, 1);
            h = hash(h, "/", 1);
        }
        if (c->f) h = hash(hash(h, c->f->name->s, (size_t)c->f->name->len), ".", 1);
        h = hash(hash(h, name->s, (size_t)name->len), (const char *)kind, sizeof kind);
        if (t.cols) h = hash(h, (const char *)&t.cols, sizeof t.cols);
        if (base == T_STRUCT) h = hash(h, (const char *)&c->structs[t.sdef].hash, 4);
        GROW(c, c->persist, c->persist_cap, c->npersist + 1);
        persist_t p = { h, addr, bytes };
        c->persist[c->npersist++] = p;
    }
}

static bool starts_declaration(comp_t *c)
{
    return is(c, "static") || is(c, "persist") || is(c, "const") || type_here(c);
}

static void local_declaration(comp_t *c)
{
    bool is_static = false, is_persist = false, is_const = false;
    for (;;) {
        if (eat(c, "static")) is_static = true;
        else if (eat(c, "persist")) is_persist = true;
        else if (eat(c, "const")) is_const = true;
        else break;
    }
    size_t from = c->pos;
    type_t t = parse_type(c);
    for (;;) {
        const tok_t *name = expect_name(c);
        declare(c, name, t, is_static, is_persist, is_const);
        if (!eat(c, ",")) break;
        if (t.base == T_PTR || t.base == T_ELEM) fail(c, &c->tok[from], "declare one pointer or element at a time");
    }
    expect(c, ";");
}

/* ----------------------------------------------------------------- statements */

static void statement(comp_t *c);

/* Skips the rest of a statement that had an error */
static void recover(comp_t *c, size_t from)
{
    int depth = 0;
    c->constant = false;
    while (cur(c)->kind != TK_EOF) {
        if (is(c, "{")) depth++;
        else if (is(c, "}")) {
            if (!depth) break;
            if (!--depth) { advance(c); return; }
        } else if (is(c, ";") && !depth) { advance(c); return; }
        advance(c);
    }
    if (c->pos == from) advance(c);
}

/* A statement, or its error */
static void guarded(comp_t *c)
{
    jmp_buf here, *back = c->jmp;
    size_t from = c->pos;
    buf_t *buf = c->cur;
    int nesting = c->nesting, loops = c->loops, switches = c->switches;
    c->jmp = &here;
    if (!setjmp(here)) {
        statement(c);
    } else {
        c->cur = buf;
        c->nesting = nesting;
        c->loops = loops;
        c->switches = switches;
        recover(c, from);
    }
    c->jmp = back;
}

static void block_body(comp_t *c)
{
    size_t nsym = c->nsym;
    uint32_t frame = c->frame;
    while (!is(c, "}") && cur(c)->kind != TK_EOF) guarded(c);
    expect(c, "}");
    c->nsym = nsym;
    c->frame = frame;
}

/* The body of a loop, then the jumps of its `break` and `continue` */
static void loop_body(comp_t *c, size_t *first_break, size_t *first_cont)
{
    *first_break = c->nbreaks;
    *first_cont = c->nconts;
    c->loops++;
    guarded(c);
    c->loops--;
}

static void loop_close(comp_t *c, size_t first_break, size_t first_cont, size_t cont_to)
{
    while (c->nconts > first_cont) patch(c, c->conts[--c->nconts], cont_to);
    while (c->nbreaks > first_break) patch(c, c->breaks[--c->nbreaks], c->cur->n);
}

/* `switch`: each `case` is a test in line, which the body before it jumps over.
 * A test that fails jumps to the next one, and after the last to `default`. */
static void switch_statement(comp_t *c, const tok_t *t)
{
    size_t nsym = c->nsym;
    uint32_t frame = c->frame, slot = take_frame(c, t, 4);
    expect(c, "(");
    address(c, true, slot);
    const tok_t *at = cur(c);
    val_t v = load(c, at, expression(c));
    if (!integral(v.t.base)) fail(c, at, "`switch` needs an int, a char, or a bool");
    op(c, OP_ST4);
    op(c, OP_DROP);
    expect(c, ")");
    expect(c, "{");
    size_t next = jump(c, OP_JMP), fallback = 0, first_break = c->nbreaks, first_case = c->ncase;
    bool labelled = false, has_default = false;
    c->switches++;
    while (!is(c, "}") && cur(c)->kind != TK_EOF) {
        at = cur(c);
        if (eat(c, "case")) {
            bool minus = eat(c, "-");
            const tok_t *n = cur(c);
            if (n->kind != TK_INT && n->kind != TK_CHARLIT) fail(c, n, "`case` needs a number or a character");
            advance(c);
            int32_t k = (int32_t)(minus ? 0u - n->ival : n->ival);
            for (size_t i = first_case; i < c->ncase; i++)
                if (c->cases[i] == k) report(c, n, "this `case` is there twice");
            GROW(c, c->cases, c->case_cap, c->ncase + 1);
            c->cases[c->ncase++] = k;
            expect(c, ":");
            size_t over = jump(c, OP_JMP);
            patch(c, next, c->cur->n);
            address(c, true, slot);
            op(c, OP_LD4);
            push(c, k);
            op(c, OP_EQ);
            next = jump(c, OP_JZ);
            patch(c, over, c->cur->n);
            labelled = true;
        } else if (eat(c, "default")) {
            if (has_default) fail(c, at, "a `switch` has one `default`");
            expect(c, ":");
            has_default = labelled = true;
            fallback = c->cur->n;
        } else {
            if (!labelled) fail(c, at, "a `switch` starts with `case` or `default`");
            /* a later `case` would jump past the declaration */
            if (starts_declaration(c)) fail(c, at, "put braces around a `case` that declares a variable");
            guarded(c);
        }
    }
    expect(c, "}");
    size_t done = jump(c, OP_JMP);
    patch(c, next, c->cur->n);
    if (has_default) jump_to(c, OP_JMP, fallback);
    patch(c, done, c->cur->n);
    while (c->nbreaks > first_break) patch(c, c->breaks[--c->nbreaks], c->cur->n);
    c->switches--;
    c->ncase = first_case;
    c->nsym = nsym;
    c->frame = frame;
}

static void paren_condition(comp_t *c)
{
    expect(c, "(");
    const tok_t *at = cur(c);
    condition(c, at, expression(c));
    expect(c, ")");
}

static void statement(comp_t *c)
{
    const tok_t *t = cur(c);
    if (++c->nesting > MAX_NESTING) fail(c, t, "this is nested too deeply");
    op(c, OP_LINE);
    u16(c, t->line > 65535 ? 65535u : (unsigned)t->line);

    if (eat(c, ";")) {
    } else if (eat(c, "{")) {
        block_body(c);
    } else if (eat(c, "if")) {
        paren_condition(c);
        size_t other = jump(c, OP_JZ);
        guarded(c);
        if (eat(c, "else")) {
            size_t done = jump(c, OP_JMP);
            patch(c, other, c->cur->n);
            guarded(c);
            patch(c, done, c->cur->n);
        } else {
            patch(c, other, c->cur->n);
        }
    } else if (is(c, "while") || is(c, "for") || is(c, "do")) {
        advance(c);
        size_t nsym = c->nsym;
        uint32_t frame = c->frame, mark = take_frame(c, t, 4);
        size_t first_break, first_cont, out = 0;
        bool has_out = false;
        if (tok_is(t, "for")) {
            expect(c, "(");
            if (starts_declaration(c)) local_declaration(c);
            else { if (!is(c, ";")) discard(c); expect(c, ";"); }
        }
        op(c, OP_MARK);
        u16(c, mark);
        size_t top = c->cur->n;
        op(c, OP_RESET);        /* each turn frees the arrays of the turn before */
        u16(c, mark);
        if (tok_is(t, "do")) {
            loop_body(c, &first_break, &first_cont);
            size_t cond = c->cur->n;
            if (!eat(c, "while")) fail(c, cur(c), "expected `while`");
            paren_condition(c);
            expect(c, ";");
            jump_to(c, OP_JNZ, top);
            loop_close(c, first_break, first_cont, cond);
        } else if (tok_is(t, "while")) {
            paren_condition(c);
            out = jump(c, OP_JZ);
            loop_body(c, &first_break, &first_cont);
            jump_to(c, OP_JMP, top);
            patch(c, out, c->cur->n);
            loop_close(c, first_break, first_cont, top);
        } else {
            if (!is(c, ";")) {
                const tok_t *at = cur(c);
                condition(c, at, expression(c));
                out = jump(c, OP_JZ);
                has_out = true;
            }
            expect(c, ";");
            size_t step = top;
            if (!is(c, ")")) {      /* the step runs after the body, so jump over it now */
                size_t over = jump(c, OP_JMP);
                step = c->cur->n;
                discard(c);
                jump_to(c, OP_JMP, top);
                patch(c, over, c->cur->n);
            }
            expect(c, ")");
            loop_body(c, &first_break, &first_cont);
            jump_to(c, OP_JMP, step);
            if (has_out) patch(c, out, c->cur->n);
            loop_close(c, first_break, first_cont, step);
        }
        op(c, OP_RESET);
        u16(c, mark);
        c->nsym = nsym;
        c->frame = frame;
    } else if (is(c, "break") || is(c, "continue")) {
        advance(c);
        if (!c->loops && (!c->switches || tok_is(t, "continue")))
            fail(c, t, tok_is(t, "break") ? "`break` belongs in a loop or a `switch`" : "`continue` belongs in a loop");
        size_t at = jump(c, OP_JMP);
        if (tok_is(t, "break")) {
            GROW(c, c->breaks, c->break_cap, c->nbreaks + 1);
            c->breaks[c->nbreaks++] = at;
        } else {
            GROW(c, c->conts, c->cont_cap, c->nconts + 1);
            c->conts[c->nconts++] = at;
        }
        expect(c, ";");
    } else if (eat(c, "return")) {
        if (c->f->ret == T_VOID) {
            if (!is(c, ";")) fail(c, cur(c), "a void function returns no value");
            op(c, OP_RET);
        } else {
            const tok_t *at = cur(c);
            if (is(c, ";")) fail(c, at, "return a value of type %s", type_name(c->f->ret));
            coerce(c, at, load(c, at, expression(c)), c->f->ret);
            op(c, OP_RETV);
        }
        expect(c, ";");
    } else if (eat(c, "switch")) {
        switch_statement(c, t);
    } else if (is(c, "struct") && tok_is(&c->tok[c->pos + 2], "{")) {
        fail(c, t, "declare a struct outside every function");
    } else if (starts_declaration(c)) {
        local_declaration(c);
    } else {
        discard(c);
        expect(c, ";");
    }
    c->nesting--;
}

/* ------------------------------------------------------------------ top level */

/* `( type name, type name[] )`. Fills the signature of `f`, and with `bind`, adds the parameters as locals. */
static void parameters(comp_t *c, func_t *f, bool bind)
{
    expect(c, "(");
    f->nparams = f->cells = 0;
    if (tok_is(cur(c), "void") && tok_is(&c->tok[c->pos + 1], ")")) advance(c);
    while (!is(c, ")")) {
        bool is_const = eat(c, "const");
        if (!type_here(c) || is(c, "void")) fail(c, cur(c), "expected the type of a parameter");
        type_t t = parse_type(c);
        const tok_t *name = expect_name(c);
        t.is_const = is_const || t.base == T_ELEM;
        if (eat(c, "[")) {
            if (t.base == T_ELEM || t.base == T_PTR) fail(c, name, "arrays of elements or pointers aren't supported");
            expect(c, "]");
            t.array = true;
            if (eat(c, "[")) t.cols = row_length(c, &t);
        } else if (t.base == T_STRUCT) {
            fail(c, name, "pass a struct by pointer: `%.*s *%.*s`", c->structs[t.sdef].name->len,
                 c->structs[t.sdef].name->s, name->len, name->s);
        }
        if (f->nparams >= MUI_SC_PARAMS || f->cells + (t.array ? 2 : 1) > MUI_SC_PARAMS)
            fail(c, name, "too many parameters");
        f->params[f->nparams++] = t;
        f->cells = (uint8_t)(f->cells + (t.array ? 2 : 1));
        if (bind) add_sym(c, name, t, true, t.array, take_frame(c, name, t.array ? 8 : 4));
        if (!eat(c, ",")) break;
    }
    expect(c, ")");
}

static void no_elements(comp_t *c, const tok_t *name, const func_t *f)
{
    for (int i = 0; i < f->nparams; i++) {
        if (f->params[i].base == T_ELEM || (f->params[i].base == T_PTR && f->params[i].to != T_STRUCT))
            fail(c, name, "a `board` or `event` function takes values, arrays, and pointers to structs");
        if (f->params[i].cols) fail(c, name, "a `board` or `event` function can't take an array of arrays");
    }
}

/* Records the signature of every function, so that a call can come before its function */
static void prescan(comp_t *c)
{
    int depth = 0;
    jmp_buf here;
    size_t diags = c->out->diag_count;
    for (c->pos = 0; cur(c)->kind != TK_EOF; ) {
        if (!depth && is(c, "struct") && tok_is(&c->tok[c->pos + 2], "{")) {
            c->screen = screen_of(c, cur(c));
            c->jmp = &here;
            if (!setjmp(here)) { advance(c); struct_declaration(c); }
            else recover(c, c->pos);
            eat(c, ";");
            continue;
        }
        if (is(c, "{")) depth++;
        else if (is(c, "}")) { if (depth) depth--; }
        else if (!depth) {
            size_t from = c->pos;
            bool board = eat(c, "board");
            bool event = eat(c, "event");
            int ret = type_word(cur(c));
            const tok_t *name = &c->tok[c->pos + 1];
            if (ret >= 0 && name->kind == TK_NAME && !reserved(name) && tok_is(&c->tok[c->pos + 2], "(")) {
                c->pos += 2;
                func_t f;
                memset(&f, 0, sizeof f);
                f.name = name;
                f.ret = (uint8_t)ret;
                f.board = board;
                c->screen = f.screen = board ? 0 : screen_of(c, name);
                c->jmp = &here;
                if (!setjmp(here)) parameters(c, &f, false);
                c->out->diag_count = diags;         /* the main pass reports them */
                if (event) {                    /* what the firmware raises: not a function */
                    GROW(c, c->ev, c->ev_cap, c->nev + 1);
                    c->ev[c->nev++] = f;
                } else if (!find_in(c, name, f.screen)) {
                    GROW(c, c->fn, c->fn_cap, c->nfn + 1);
                    c->fn[c->nfn++] = f;
                }
                continue;
            }
            c->pos = from;
        }
        advance(c);
    }
    /* function 0 sets the globals, then the script's functions and the board's */
    uint32_t nf = 1, nb = 0;
    for (size_t i = 0; i < c->nfn; i++)         /* the root's first, so that an event runs them first */
        if (c->fn[i].board) c->fn[i].index = nb++;
        else if (!c->fn[i].screen) c->fn[i].index = nf++;
    for (size_t i = 0; i < c->nfn; i++)
        if (!c->fn[i].board && c->fn[i].screen) c->fn[i].index = nf++;
    c->pos = 0;
}

/* `bind element->member = expression;`: code of the screen's "@bind", which
 * writes the member when the value changes */
static void binding(comp_t *c)
{
    const tok_t *name = cur(c);
    if (!c->screen) fail(c, name, "`bind` belongs in the script of a screen");
    need(c, MUI_SC_NEEDS_WATCH);
    expect_name(c);
    buf_t *back = c->cur;
    c->cur = &c->binds[c->screen];
    c->present[c->screen] = true;
    size_t mark = c->cur->n;
    jmp_buf here, *outer = c->jmp;
    c->jmp = &here;
    if (setjmp(here)) {                 /* drop the half of a binding */
        c->binds[c->screen].n = mark;
        c->cur = back;
        c->jmp = outer;
        longjmp(*outer, 1);
    }
    op(c, OP_LINE);
    u16(c, name->line > 65535 ? 65535u : (unsigned)name->line);
    val_t element = variable(c, name);
    if (element.t.base != T_ELEM) fail(c, name, "`bind` needs a member of an element");
    int32_t id = 0;                     /* `variable()` pushed it: take it back, to push it where it's used */
    c->cur->n = mark + 3;
    for (size_t i = 0; i < c->in->element_count; i++) {
        const mui_sc_element_t *e = &c->in->elements[i];
        if (e->screen == c->screen && strlen(e->id) == (size_t)name->len && !memcmp(e->id, name->s, (size_t)name->len))
            id = (int32_t)c->element_names[i];
    }
    if (!eat(c, "->") && !eat(c, ".")) fail(c, cur(c), "`bind` needs a member of an element");
    const tok_t *member_name = cur(c);
    uint8_t prop = 0;
    while (prop < PR_COUNT && !tok_is(member_name, props[prop])) prop++;
    if (prop == PR_CHOICE) fail(c, member_name, "`choice` is read-only");
    if (member_name->kind != TK_NAME || prop == PR_COUNT || !has_member(element.t.tag, prop))
        fail(c, member_name, "a `%s` has no member `%.*s`", element.t.tag < TAGS ? tags[element.t.tag] : "element",
             member_name->len, member_name->s);
    advance(c);
    expect(c, "=");
    const tok_t *at = cur(c);
    if (prop == PR_TEXT) {              /* the host writes a text only when it differs */
        push(c, id);
        string_arg(c, "`text`");
        op(c, OP_ESETS);
    } else {
        /* the last value, and whether there is one; both are zero when the screen loads */
        c->globals = (c->globals + 3u) & ~3u;
        if (c->globals > MAX_GLOBALS - 12u) fail(c, name, "the variables are too large");
        uint32_t now = c->globals, last = now + 4, primed = now + 8;
        c->globals += 12;
        c->cur = &c->enter[c->screen];
        address(c, false, now);
        push(c, 12);
        op(c, OP_ZERO);
        c->cur = &c->binds[c->screen];
#define LOAD(a)    do { address(c, false, a); op(c, OP_LD4); } while (0)
#define STORE(a)   do { op(c, OP_ST4); op(c, OP_DROP); } while (0)
        address(c, false, now);
        coerce(c, at, load(c, at, expression(c)), bool_member(prop) ? T_BOOL : T_INT);
        STORE(now);
        LOAD(primed);
        size_t first = jump(c, OP_JZ);
        LOAD(now);
        LOAD(last);
        op(c, OP_NE);
        size_t same_value = jump(c, OP_JZ);
        patch(c, first, c->cur->n);
        push(c, id);
        LOAD(now);
        op(c, OP_ESET);
        u8(c, prop);
        op(c, OP_DROP);
        address(c, false, primed);
        push(c, 1);
        STORE(primed);
        address(c, false, last);
        LOAD(now);
        STORE(last);
        patch(c, same_value, c->cur->n);
#undef LOAD
#undef STORE
    }
    expect(c, ";");
    c->cur = back;
    c->jmp = outer;
}

static void top_level(comp_t *c)
{
    c->screen = screen_of(c, cur(c));
    bool board = false, event = false, is_static = false, is_persist = false, is_const = false;
    if (eat(c, "bind")) { binding(c); return; }
    for (;;) {
        if (eat(c, "board")) board = true;
        else if (eat(c, "event")) event = true;
        else if (eat(c, "static")) is_static = true;
        else if (eat(c, "persist")) is_persist = true;
        else if (eat(c, "const")) is_const = true;
        else break;
    }
    if (is(c, "struct") && tok_is(&c->tok[c->pos + 2], "{")) {    /* `prescan()` declared it */
        while (cur(c)->kind != TK_EOF && !is(c, "}")) advance(c);
        advance(c);
        eat(c, ";");
        return;
    }
    if (!type_here(c)) fail(c, cur(c), "expected a type: a script holds only variables and functions");
    type_t type = parse_type(c);
    uint8_t base = type.base;
    const tok_t *name = expect_name(c);
    if (is(c, "(") && base > T_CHAR) fail(c, name, "a function returns a number, a bool, a char, or nothing");
    if (!is(c, "(")) {
        if (board || event) fail(c, name, "`board` and `event` declare functions");
        for (;;) {
            declare(c, name, type, is_static, is_persist, is_const);
            if (!eat(c, ",")) break;
            name = expect_name(c);
        }
        expect(c, ";");
        return;
    }
    if (event) {                /* prescan() recorded it; only skip it */
        func_t ignored;
        memset(&ignored, 0, sizeof ignored);
        parameters(c, &ignored, false);
        no_elements(c, name, &ignored);
        expect(c, ";");
        return;
    }
    if (board) c->screen = 0;
    func_t *f = find_in(c, name, c->screen);
    if (!f || find_sym(c, name)) fail(c, name, "`%.*s` is declared twice", name->len, name->s);
    if (f->name != name) fail(c, name, "`%.*s` is declared twice", name->len, name->s);
    c->f = f;
    c->frame = c->frame_max = 0;
    size_t nsym = c->nsym;
    parameters(c, f, !board);
    if (board) {
        no_elements(c, name, f);
        c->f = NULL;
        c->nsym = nsym;
        expect(c, ";");
        return;
    }
    if (c->screen) {
        c->cur = &c->seg[c->screen];
        c->present[c->screen] = true;
    }
    f->code = (uint32_t)c->cur->n;
    f->defined = true;
    expect(c, "{");
    block_body(c);
    if (f->ret == T_VOID) op(c, OP_RET);
    else { push(c, 0); op(c, OP_RETV); }
    f->frame = c->frame_max;
    c->cur = &c->code;
    c->f = NULL;
    c->nsym = nsym;
}

static void compile(comp_t *c, const mui_sc_input_t *in)
{
    if (in->board) lex(c, in->board, MUI_SC_UNIT_BOARD);
    for (int root = 1; root >= 0; root--)       /* the root script, then the screens */
        for (size_t i = 0; i < in->unit_count; i++) {
            int n = in->units[i].screen;
            if ((n == 0) != (root == 1)) continue;
            lex(c, &in->units[i], (int)i);
            if (n < 0 || n > 255) {
                tok_t at = { TK_EOF, (int)i, 1, 1, 1, "", 0 };
                report(c, &at, "a screen number is 1 to 255, and 0 is the root script");
            }
        }
    tok_t end = { TK_EOF, 0, 1, 1, 0, "", 0 };
    if (c->ntok) {
        const tok_t *last = &c->tok[c->ntok - 1];
        end.unit = last->unit;
        end.line = last->line;
        end.col = last->col + last->len;
    }
    for (int i = 0; i < 3; i++) add_tok(c, end);    /* so that looking ahead needs no check */
    for (size_t i = 0; i < c->ntok && !c->floats; i++) {
        const tok_t *t = &c->tok[i];
        c->floats = t->kind == TK_FLOAT || (t->kind == TK_NAME && tok_is(t, "float"));
        if (c->floats && c->in->no_float) report(c, t, NO_FLOAT);
    }

    c->cur = &c->code;
    /* every `id` is in the names, so that the firmware can pass any element to a handler */
    c->element_names = (uint32_t *)calloc(in->element_count ? in->element_count : 1, sizeof *c->element_names);
    if (!c->element_names) longjmp(c->fatal, 1);
    for (size_t i = 0; i < in->element_count; i++)
        c->element_names[i] = name_add(c, in->elements[i].id, strlen(in->elements[i].id));
    size_t names = 0;
    for (size_t i = 0; i < in->template_count; i++) names += 1 + in->templates[i].part_count;
    c->template_names = (uint32_t *)calloc(names ? names : 1, sizeof *c->template_names);
    if (!c->template_names) longjmp(c->fatal, 1);
    for (size_t i = 0, at = 0; i < in->template_count; i++) {
        const mui_sc_template_t *m = &in->templates[i];
        c->template_names[at++] = name_add(c, m->name, strlen(m->name));
        for (size_t k = 0; k < m->part_count; k++) c->template_names[at++] = name_add(c, m->parts[k].id, strlen(m->parts[k].id));
    }
    prescan(c);
    while (cur(c)->kind != TK_EOF) {
        jmp_buf here;
        size_t from = c->pos;
        c->jmp = &here;
        if (!setjmp(here)) {
            top_level(c);
        } else {
            c->cur = &c->code;
            c->constant = false;
            c->nesting = c->loops = c->switches = 0;
            c->ncase = 0;
            c->nbreaks = c->nconts = 0;
            if (c->f) {                 /* drop its locals */
                while (c->nsym && c->sym[c->nsym - 1].local) c->nsym--;
                c->f->defined = true;
                c->f = NULL;
            }
            recover(c, from);
            if (is(c, "}")) advance(c);
        }
    }
    for (size_t i = 0; i < c->nfn; i++)
        if (!c->fn[i].board && !c->fn[i].defined && !c->out->error_count)
            report(c, c->fn[i].name, "`%.*s` has no body", c->fn[i].name->len, c->fn[i].name->s);
    /* a function with an event's name must take what the event passes, or the firmware's call would fail */
    for (size_t i = 0; i < c->nfn; i++) {
        const func_t *f = &c->fn[i];
        for (size_t k = 0; !f->board && k < c->nev; k++) {
            const func_t *e = &c->ev[k];
            if (!same(f->name, e->name)) continue;
            bool ok = f->ret == e->ret && f->nparams == e->nparams;
            for (int n = 0; ok && n < f->nparams; n++)
                ok = f->params[n].base == e->params[n].base && f->params[n].array == e->params[n].array &&
                     f->params[n].to == e->params[n].to && f->params[n].sdef == e->params[n].sdef &&
                     f->params[n].cols == e->params[n].cols;
            if (!ok) report(c, f->name, "`%.*s` doesn't match the declaration of the event", f->name->len, f->name->s);
        }
    }
}

/* ---------------------------------------------------------------------- image */

static void le16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void le32(uint8_t *p, uint32_t v) { le16(p, v); le16(p + 2, v >> 16); }

static uint32_t crc32(const uint8_t *p, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    while (n--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static bool takes_struct(const type_t *p) { return p->base == T_STRUCT || (p->base == T_PTR && p->to == T_STRUCT); }

/* The signature of a function, as `"vi[c["`. A struct carries its layout and size. */
static size_t signature_text(const comp_t *c, const func_t *f, char *s, size_t size)
{
    static const char letter[] = "vifbcepp";
    size_t n = 0;
    s[n++] = letter[f->ret];
    for (int i = 0; i < f->nparams; i++) {
        const type_t *p = &f->params[i];
        if (takes_struct(p))
            n += (size_t)snprintf(s + n, size - n, "{%08lx%04lx}", (unsigned long)c->structs[p->sdef].hash,
                                  (unsigned long)c->structs[p->sdef].size);
        else s[n++] = letter[p->base];
        if (p->array) s[n++] = '[';
        if (p->cols) s[n++] = '[';        /* C can't pass one */
    }
    s[n] = 0;
    return n;
}

#define SIGNATURE (2 + MUI_SC_PARAMS * 16)

/* The signature in the names */
static uint32_t signature(comp_t *c, const func_t *f)
{
    char s[SIGNATURE];
    size_t n = signature_text(c, f, s, sizeof s);
    return name_add(c, s, n);
}

static void append(comp_t *c, buf_t *b, const buf_t *from)
{
    if (from->n) put(c, b, from->p, from->n);
}

/* The stack size for the image: the largest sum of the frames of a chain of
 * `MUI_MAX_CALL_DEPTH` calls, which bounds recursion too */
static uint32_t stack_size(comp_t *c)
{
    const size_t n = c->nfn ? c->nfn : 1;
    uint32_t *deep = (uint32_t *)calloc(2 * n, sizeof *deep), most = 0;
    if (!deep) longjmp(c->fatal, 1);
    for (int depth = 0; depth < MUI_MAX_CALL_DEPTH; depth++) {
        uint32_t *was = deep + (depth & 1 ? 0 : n), *now = deep + (depth & 1 ? n : 0);
        for (size_t i = 0; i < c->nfn; i++) now[i] = c->fn[i].board ? 0 : c->fn[i].frame;
        for (size_t i = 0; i < c->ncall; i++) {
            const call_t *k = &c->calls[i];
            const uint32_t sum = c->fn[k->from].frame + was[k->to];
            if (sum > now[k->from]) now[k->from] = sum;
        }
        for (size_t i = 0; i < c->nfn; i++)
            if (now[i] > most) most = now[i];
    }
    free(deep);
    bool grows = c->stack_grows;
    for (size_t i = 0; i < c->nev; i++)             /* the firmware's data goes under the frames */
        for (int k = 0; k < c->ev[i].nparams; k++)
            grows = grows || c->ev[i].params[k].array || c->ev[i].params[k].base == T_PTR;
    return most | (grows ? MUI_SC_STACK_GROWS : 0);
}

static void write_image(comp_t *c)
{
    uint32_t nf = 1, nb = 0, ns = 0;
    for (size_t i = 0; i < c->nfn; i++) {
        if (c->fn[i].board) nb++;
        else nf++;
    }
    /* each screen: the code of `mui_sc_enter()`, then its functions */
    uint32_t before[256] = { 0 }, code_size[256], bind_at[256], nbind = 0;
    buf_t *chunk = c->enter;
    for (int n = 1; n < 256; n++) {
        if (!c->present[n]) continue;
        ns++;
        buf_t first = { 0 };
        c->cur = &first;
        if (c->binds[n].n) nbind++;
        append(c, &first, &c->texts[n]);
        append(c, &first, &chunk[n]);
        op(c, OP_RET);
        before[n] = (uint32_t)first.n;
        append(c, &first, &c->seg[n]);
        if (c->binds[n].n) {
            bind_at[n] = (uint32_t)first.n;
            append(c, &first, &c->binds[n]);
            op(c, OP_RET);
        }
        code_size[n] = (uint32_t)first.n;
        append(c, &first, &c->pool[n]);
        free(chunk[n].p);
        chunk[n] = first;
    }
    if (nf + ns + nbind > 65535u || c->npersist > 65535u) return;
    c->cur = &c->code;
    uint32_t init_at = (uint32_t)c->code.n;
    append(c, &c->code, &c->init);
    op(c, OP_RET);                                      /* ends function 0 */

    uint32_t first_enter = nf, first_bind = nf + ns;
    nf += ns + nbind;
    uint8_t *funcs = (uint8_t *)calloc(nf, MUI_SC_FUNC), *boards = (uint8_t *)calloc(nb ? nb : 1, MUI_SC_BOARD);
    if (!funcs || !boards) { free(funcs); free(boards); return; }
    le32(funcs, name_add(c, "@init", 5));
    le32(funcs + 4, name_add(c, "v", 1));
    le32(funcs + 8, init_at);
    for (size_t i = 0; i < c->nfn; i++) {
        const func_t *f = &c->fn[i];
        uint8_t *p = f->board ? boards + f->index * MUI_SC_BOARD : funcs + f->index * MUI_SC_FUNC;
        le32(p, name_add(c, f->name->s, (size_t)f->name->len));
        le32(p + 4, signature(c, f));
        if (f->board) continue;
        const bool hook = tok_is(f->name, "on_open") || tok_is(f->name, "on_close");
        if (hook && !f->screen)
            fail(c, f->name, "`%.*s` belongs in the script of a screen: nothing else calls it", f->name->len, f->name->s);
        if (hook && (f->nparams || f->ret != T_VOID))
            fail(c, f->name, "`%.*s` is `void %.*s(void)`: the screen calls it", f->name->len, f->name->s, f->name->len, f->name->s);
        le32(p + 8, f->code + before[f->screen]);
        le16(p + 12, f->frame);
        p[14] = f->cells;
        p[15] = f->screen;
    }
    for (int n = 1; n < 256; n++) {
        if (!c->present[n]) continue;
        uint8_t *p = funcs + first_enter++ * MUI_SC_FUNC;
        le32(p, name_add(c, "@enter", 6));
        le32(p + 4, name_add(c, "v", 1));
        p[15] = (uint8_t)n;                             /* it starts at 0 */
    }
    for (int n = 1; n < 256; n++) {
        if (!c->binds[n].n) continue;
        uint8_t *p = funcs + first_bind++ * MUI_SC_FUNC;
        le32(p, name_add(c, "@bind", 5));
        le32(p + 4, name_add(c, "v", 1));
        le32(p + 8, bind_at[n]);
        p[15] = (uint8_t)n;
    }

    size_t tables = (size_t)nf * MUI_SC_FUNC + (size_t)nb * MUI_SC_BOARD + c->npersist * MUI_SC_PERSIST +
                    (size_t)ns * MUI_SC_SCREEN;
    size_t resident = MUI_SC_HEADER + tables + c->code.n + c->pool[0].n + c->names.n, size = resident;
    for (int n = 1; n < 256; n++)
        if (c->present[n]) size += chunk[n].n;
    uint8_t *img = (uint8_t *)calloc(1, size), *p;
    if (img) {
        memcpy(img, "MUSC", 4);
        img[4] = MUI_SC_VERSION;
        const unsigned needs = c->needs | (c->floats ? MUI_SC_NEEDS_FLOAT : 0);
        img[5] = (uint8_t)needs;
        img[38] = (uint8_t)(needs >> 8);
        le16(img + 6, nf);
        le16(img + 8, nb);
        le16(img + 10, (uint32_t)c->npersist);
        le32(img + 12, c->globals);
        le32(img + 16, (uint32_t)c->code.n);
        le32(img + 20, (uint32_t)c->names.n);
        le32(img + 24, (uint32_t)resident);
        le32(img + 32, (uint32_t)c->pool[0].n);
        le16(img + 36, ns);
        le32(img + 40, stack_size(c));
        p = img + MUI_SC_HEADER;
        memcpy(p, funcs, (size_t)nf * MUI_SC_FUNC);
        p += (size_t)nf * MUI_SC_FUNC;
        memcpy(p, boards, (size_t)nb * MUI_SC_BOARD);
        p += (size_t)nb * MUI_SC_BOARD;
        for (size_t i = 0; i < c->npersist; i++, p += MUI_SC_PERSIST) {
            le32(p, c->persist[i].key);
            le32(p + 4, c->persist[i].addr);
            le32(p + 8, c->persist[i].size);
        }
        size_t at = resident;
        for (int n = 1; n < 256; n++) {
            if (!c->present[n]) continue;
            p[0] = (uint8_t)n;
            le32(p + 4, (uint32_t)at);
            le32(p + 8, code_size[n]);
            le32(p + 12, (uint32_t)(chunk[n].n - code_size[n]));
            le32(p + 16, crc32(chunk[n].p, chunk[n].n));
            memcpy(img + at, chunk[n].p, chunk[n].n);
            at += chunk[n].n;
            p += MUI_SC_SCREEN;
        }
        memcpy(p, c->code.p, c->code.n);
        p += c->code.n;
        if (c->pool[0].n) memcpy(p, c->pool[0].p, c->pool[0].n);
        p += c->pool[0].n;
        memcpy(p, c->names.p, c->names.n);
        le32(img + 28, crc32(img + 32, resident - 32));
        c->out->image = img;
        c->out->size = size;
    }
    free(funcs);
    free(boards);
}

static void release(comp_t *c)
{
    free(c->tok);
    free(c->sym);
    free(c->fn);
    free(c->ev);
    free(c->element_names);
    free(c->template_names);
    free(c->persist);
    free(c->calls);
    free(c->code.p);
    free(c->init.p);
    free(c->names.p);
    free(c->breaks);
    free(c->conts);
    free(c->cases);
    free(c->structs);
    for (int i = 0; i < 256; i++) {
        free(c->texts[i].p);
        free(c->enter[i].p);
        free(c->seg[i].p);
        free(c->pool[i].p);
        free(c->binds[i].p);
    }
    free(c);
}

/* -------------------------------------------------------------- board_api.c */

static void print(comp_t *c, buf_t *b, const char *fmt, ...)
{
    char line[256];                     /* names are cut to fit: see `long_name()` */
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (n > 0) put(c, b, line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1);
}

static const char *c_type(uint8_t base)
{
    static const char *const names[] = { "void", "int32_t", "float", "bool", "char" };
    return names[base];
}

/* The names of the parameters, which follow the function's name */
static void parameter_names(const func_t *f, const tok_t **names)
{
    static const tok_t none = { TK_EOF, 0, 0, 0, 0, "", 0 };
    for (int n = 0; n < f->nparams; n++) names[n] = &none;
    const tok_t *t = f->name + 2;       /* a list with an error can end early */
    for (int n = 0; n < f->nparams && t->kind != TK_EOF; t++)
        if ((t[1].len == 1 && (*t[1].s == ',' || *t[1].s == ')' || *t[1].s == '['))) {
            names[n++] = t;
            while (n < f->nparams && !(t->len == 1 && *t->s == ',')) t++;
        }
}

/* The C type of one value: a number, or a struct of the board file */
static void c_value(const comp_t *c, const type_t *p, char *out, size_t size)
{
    uint8_t base = p->base == T_PTR ? p->to : p->base;
    if (base == T_STRUCT)
        snprintf(out, size, "board_%.*s_t", c->structs[p->sdef].name->len, c->structs[p->sdef].name->s);
    else snprintf(out, size, "%s", c_type(base));
}

/* `int32_t a, const char *b, size_t b_len, const board_R_t *r`. `read_only`
 * adds `const` to each pointer, as for an event's data. */
static void c_parameters(comp_t *c, buf_t *b, const func_t *f, const char *first, bool read_only)
{
    const tok_t *names[MUI_SC_PARAMS];
    parameter_names(f, names);
    print(c, b, "(%s", first);
    const char *comma = *first ? ", " : "";
    for (int i = 0; i < f->nparams; i++, comma = ", ") {
        const type_t *p = &f->params[i];
        char type[96];
        c_value(c, p, type, sizeof type);
        bool pointer = p->array || p->base == T_PTR;
        print(c, b, "%s%s%s %s%.*s", comma, pointer && (p->is_const || read_only) ? "const " : "", type, pointer ? "*" : "",
              names[i]->len, names[i]->s);
        if (p->array) print(c, b, ", size_t %.*s_len", names[i]->len, names[i]->s);
    }
    print(c, b, "%s)", *first || f->nparams ? "" : "void");
}

/* The structs of the board file, each checked against the VM's layout */
static void c_structs(comp_t *c, buf_t *b)
{
    for (size_t i = 0; i < c->nstruct; i++) {
        const struct_t *s = &c->structs[i];
        int n = s->name->len;
        const char *name = s->name->s;
        print(c, b, "#ifndef BOARD_TYPE_%.*s\n#define BOARD_TYPE_%.*s\ntypedef struct {\n", n, name, n, name);
        for (unsigned k = 0; k < s->n; k++) {
            char type[96];
            c_value(c, &s->field[k].t, type, sizeof type);
            print(c, b, "    %s %.*s", type, s->field[k].name->len, s->field[k].name->s);
            if (s->field[k].t.array) print(c, b, "[%ld]", (long)s->field[k].t.len);
            print(c, b, ";\n");
        }
        print(c, b, "} board_%.*s_t;\n/* an error here means that this compiler lays the struct out in another way */\n", n, name);
        print(c, b, "typedef char board_%.*s_layout_[sizeof(board_%.*s_t) == %lu", n, name, n, name, (unsigned long)s->size);
        for (unsigned k = 0; k < s->n; k++)
            print(c, b, "\n    && offsetof(board_%.*s_t, %.*s) == %lu", n, name, s->field[k].name->len, s->field[k].name->s,
                  (unsigned long)s->field[k].offset);
        print(c, b, " ? 1 : -1];\n#endif\n\n");
    }
}

/* The function that the VM calls, which calls yours */
static void c_glue(comp_t *c, buf_t *b, const func_t *f)
{
    print(c, b, "static mui_sc_value_t call_%.*s(mui_sc_vm_t *vm, const mui_sc_value_t *a, void *user)\n{\n"
                "    (void)vm;\n    (void)a;\n    (void)user;\n    mui_sc_value_t r = { 0 };\n",
          f->name->len, f->name->s);
    for (int i = 0, cell = 0; i < f->nparams; cell += f->params[i].array ? 2 : 1, i++) {
        const type_t *p = &f->params[i];
        char type[96];
        c_value(c, p, type, sizeof type);
        if (p->array)
            print(c, b, "    size_t n%d;\n    %s *p%d = (%s *)mui_sc_array(vm, a + %d, sizeof *p%d, &n%d);\n",
                  i, type, i, type, cell, i, i);
        else if (p->base == T_PTR)
            print(c, b, "    %s *p%d = (%s *)mui_sc_pointer(vm, a + %d, sizeof *p%d);\n", type, i, type, cell, i);
    }
    print(c, b, "    %sboard_%.*s(", f->ret == T_VOID ? "" : f->ret == T_FLOAT ? "r.f = " : "r.i = ", f->name->len, f->name->s);
    for (int i = 0, cell = 0; i < f->nparams; cell += f->params[i].array ? 2 : 1, i++) {
        const char *comma = i ? ", " : "";
        if (f->params[i].array) print(c, b, "%sp%d, n%d", comma, i, i);
        else if (f->params[i].base == T_PTR) print(c, b, "%sp%d", comma, i);
        else if (f->params[i].base == T_FLOAT) print(c, b, "%sa[%d].f", comma, cell);
        else if (f->params[i].base == T_BOOL) print(c, b, "%sa[%d].i != 0", comma, cell);
        else if (f->params[i].base == T_CHAR) print(c, b, "%s(char)a[%d].i", comma, cell);
        else print(c, b, "%sa[%d].i", comma, cell);
    }
    char sig[SIGNATURE];
    signature_text(c, f, sig, sizeof sig);
    print(c, b, ");\n    return r;\n}\nstatic const mui_sc_board_t entry_%.*s = { \"%.*s\", \"",
          f->name->len, f->name->s, f->name->len, f->name->s);
    put(c, b, sig, strlen(sig));
    print(c, b, "\", call_%.*s };\n\n", f->name->len, f->name->s);
}

static void c_raise(comp_t *c, buf_t *h, buf_t *s, const func_t *f)
{
    const tok_t *names[MUI_SC_PARAMS];
    parameter_names(f, names);
    int values = 0, blocks = 0;
    for (int i = 0; i < f->nparams; i++)
        if (f->params[i].array || f->params[i].base == T_PTR) blocks++;
        else values++;
    print(c, h, "bool board_raise_%.*s", f->name->len, f->name->s);
    c_parameters(c, h, f, "mui_sc_vm_t *vm", true);
    print(c, h, ";\n");
    print(c, s, "bool board_raise_%.*s", f->name->len, f->name->s);
    c_parameters(c, s, f, "mui_sc_vm_t *vm", true);
    print(c, s, "\n{\n");
    if (values) print(c, s, "    mui_sc_value_t a[%d];\n", values);
    if (blocks) print(c, s, "    mui_sc_data_t d[%d];\n", blocks);
    for (int i = 0, v = 0, k = 0; i < f->nparams; i++) {
        int n = names[i]->len;
        const char *name = names[i]->s;
        if (f->params[i].array) print(c, s, "    d[%d].data = %.*s;\n    d[%d].count = %.*s_len;\n", k, n, name, k, n, name), k++;
        else if (f->params[i].base == T_PTR) print(c, s, "    d[%d].data = %.*s;\n    d[%d].count = 1;\n", k, n, name, k), k++;
        else print(c, s, "    a[%d].%c = %.*s;\n", v++, f->params[i].base == T_FLOAT ? 'f' : 'i', n, name);
    }
    char sig[SIGNATURE];
    signature_text(c, f, sig, sizeof sig);
    sig[0] = 'v';
    print(c, s, "    return mui_sc_event(vm, \"%.*s\", \"", f->name->len, f->name->s);
    put(c, s, sig, strlen(sig));
    print(c, s, "\", %s, %s, NULL) == MUI_SC_OK;\n}\n\n", values ? "a" : "NULL", blocks ? "d" : "NULL");
}

static void long_name(comp_t *c, const tok_t *name)
{
    if (name->len > 64) fail(c, name, "a name in the board file holds at most 64 bytes");
}

static void write_api(comp_t *c, buf_t *h, buf_t *s)
{
    print(c, h, "/* SPDX-License-Identifier: Apache-2.0 */\n"
                "/* Made from the board file. Don't edit it. */\n#ifndef BOARD_API_H\n#define BOARD_API_H\n\n"
                "#include \"mui/mui_sc.h\"\n\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n/* You write these. */\n");
    c_structs(c, h);
    print(c, s, "/* SPDX-License-Identifier: Apache-2.0 */\n"
                "/* Made from the board file. Don't edit it. */\n#include \"board_api.h\"\n\n");
    size_t count = 0;
    for (size_t i = 0; i < c->nfn; i++) {
        const func_t *f = &c->fn[i];
        if (!f->board) continue;
        long_name(c, f->name);
        const tok_t *names[MUI_SC_PARAMS];
        parameter_names(f, names);
        for (int n = 0; n < f->nparams; n++) long_name(c, names[n]);
        print(c, h, "%s board_%.*s", c_type(f->ret), f->name->len, f->name->s);
        c_parameters(c, h, f, "", false);
        print(c, h, ";\n");
        c_glue(c, s, f);
        count++;
    }
    print(c, h, "\n/* Call these to raise an event, from the main context. They return false if no\n"
                " * script has the function, or if it traps. */\n");
    for (size_t i = 0; i < c->nev; i++) {
        long_name(c, c->ev[i].name);
        c_raise(c, h, s, &c->ev[i]);
    }
    print(c, h, "\n/* For `mui_sc_init()`. */\n#define BOARD_API_COUNT %u\n"
                "extern const mui_sc_board_t *const board_api_table[];\n\n#ifdef __cplusplus\n}\n#endif\n#endif\n",
          (unsigned)count);
    print(c, s, "const mui_sc_board_t *const board_api_table[] = {\n");
    for (size_t i = 0; i < c->nfn; i++)
        if (c->fn[i].board) print(c, s, "    &entry_%.*s,\n", c->fn[i].name->len, c->fn[i].name->s);
    print(c, s, "%s};\n", count ? "" : "    0,\n");
    put(c, h, "", 1);
    put(c, s, "", 1);
}

bool mui_sc_board_api(const mui_sc_source_t *board, mui_sc_board_api_t *out)
{
    memset(out, 0, sizeof *out);
    mui_sc_input_t in;
    memset(&in, 0, sizeof in);
    in.board = board;
    in.check_only = true;
    comp_t *c = (comp_t *)calloc(1, sizeof *c);
    if (!c) return false;
    c->out = &out->result;
    c->in = &in;
    buf_t h = { 0 }, s = { 0 };
    jmp_buf here;
    c->jmp = &c->fatal;
    bool ok = false;
    if (!setjmp(c->fatal)) {
        compile(c, &in);
        for (size_t i = 0; i < c->nfn; i++)
            if (!c->fn[i].board) report(c, c->fn[i].name, "a board file holds only `board` and `event` declarations");
        c->jmp = &here;
        if (!out->result.error_count && !setjmp(here)) {
            write_api(c, &h, &s);
            ok = true;
        }
    }
    release(c);
    if (ok) {
        out->header = (char *)h.p;
        out->source = (char *)s.p;
    } else {
        free(h.p);
        free(s.p);
    }
    return ok;
}

void mui_sc_board_api_free(mui_sc_board_api_t *out)
{
    free(out->header);
    free(out->source);
    mui_sc_result_free(&out->result);
    memset(out, 0, sizeof *out);
}

static void function_symbols(comp_t *c, const func_t *list, size_t count, bool events)
{
    for (size_t i = 0; i < count; i++) {
        const func_t *f = &list[i];
        const tok_t *names[MUI_SC_PARAMS];
        parameter_names(f, names);
        mui_sc_symbol_t *s = new_symbol(c, f->name, events ? MUI_SC_SYM_EVENT : f->board ? MUI_SC_SYM_BOARD : MUI_SC_SYM_FUNCTION,
                                        f->screen);
        char *p = s->type;
        size_t left = sizeof s->type;
#define TYPE(...) do { int n_ = snprintf(p, left, __VA_ARGS__); \
        if (n_ > 0) { size_t used_ = (size_t)n_ < left ? (size_t)n_ : left - 1; p += used_; left -= used_; } } while (0)
        TYPE("%s %.*s(", type_name(f->ret), f->name->len, f->name->s);
        for (int k = 0; k < f->nparams; k++) {
            const type_t *t = &f->params[k];
            char type[64];
            type_text(c, *t, type, sizeof type);
            bool star = t->base == T_ELEM || t->base == T_PTR;    /* `button *self` */
            TYPE("%s%s%s%.*s%s", k ? ", " : "", type, star ? "" : " ", names[k]->len, names[k]->s, t->array ? t->cols ? "[][]" : "[]" : "");
        }
        TYPE(")");
#undef TYPE
    }
}

bool mui_sc_symbols(const mui_sc_input_t *input, mui_sc_symbols_t *out)
{
    memset(out, 0, sizeof *out);
    mui_sc_input_t in = *input;
    in.check_only = true;
    comp_t *c = (comp_t *)calloc(1, sizeof *c);
    if (!c) return false;
    c->out = &out->result;
    c->in = &in;
    c->symbols = out;
    bool ok = false;
    if (!setjmp(c->fatal)) {
        compile(c, &in);
        function_symbols(c, c->fn, c->nfn, false);
        function_symbols(c, c->ev, c->nev, true);
        ok = true;
    }
    release(c);
    return ok;
}

void mui_sc_symbols_free(mui_sc_symbols_t *out)
{
    free(out->list);
    mui_sc_result_free(&out->result);
    memset(out, 0, sizeof *out);
}

bool mui_sc_compile(const mui_sc_input_t *input, mui_sc_result_t *result)
{
    memset(result, 0, sizeof *result);
    comp_t *c = (comp_t *)calloc(1, sizeof *c);
    bool ran = false;
    if (c) {
        c->out = result;
        c->in = input;
        if (!setjmp(c->fatal)) {
            compile(c, input);
            if (!result->error_count && !input->check_only) write_image(c);
            ran = true;
        }
        release(c);
    }
    bool ok = ran && !result->error_count && (input->check_only || result->image);
    if (!ok && !result->error_count) {
        free(result->diags);
        result->diags = (mui_sc_diag_t *)calloc(1, sizeof *result->diags);
        if (result->diags) {
            result->diag_count = result->error_count = 1;
            result->diags[0].line = result->diags[0].column = result->diags[0].length = 1;
            strcpy(result->diags[0].message, "the compiler is out of memory");
        }
    }
    return ok;
}

void mui_sc_result_free(mui_sc_result_t *result)
{
    if (!result) return;
    free(result->image);
    free(result->diags);
    memset(result, 0, sizeof *result);
}
