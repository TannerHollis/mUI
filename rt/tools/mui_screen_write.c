/* SPDX-License-Identifier: Apache-2.0 */
/* Compiles a screen into the operations that `mui_rt_load_screen()` runs. It
 * runs on the host, and does all the work that doesn't need the board: it finds
 * each tag's number, reads every attribute into its type, applies the `<style>`
 * rules and the classes, and trims the text. The device only creates widgets.
 *
 * A compiled screen is a head of 16 bytes:
 *   "MUV2", the format (2), the needs (3 bytes, `MUI_RT_NEED_*`), the size (4),
 *   the window that the strings of an operation need (2): the most bytes from
 *   the start of an operation to the end of its last string, at most
 *   `WINDOW_MAX`; how deep elements nest (1); and 0,
 * and then operations: a code, a length of 2 bytes, and the data. An element is
 * NEW, its parts, its children, TEXT, and END. `rt/src/mui_rt.c` reads them, and
 * each tag in `rt/src/mui_rt_tags.c` and `rt/src/mui_rt_widgets.c` reads its own
 * arguments in the order that `tag_args()` writes them. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_bundle.h"
#include "mui/mui_rt.h"
#include "mui/mui_rt_target.h"
#include "mui/mui_xml.h"

/* The operations and the style bits, as `rt/src/mui_rt.c` reads them */
enum { OP_NEW = 1, OP_END, OP_RECT, OP_FLAGS, OP_TOUCH, OP_OPACITY, OP_FONT, OP_ID, OP_HANDLERS, OP_PLACE, OP_STYLE, OP_TEXT };
#define S_ACCENT  0x01
#define S_PANEL   0x02
#define S_TEXT    0x04
#define S_SURFACE 0x08
#define S_RADIUS  0x10
#define S_BORDER  0x20
#define S_BCOLOR  0x40
#define S_SHADOW  0x80

/* Values of the core library that the format holds. They are here because
 * `mui.h` defines some only when a widget is on, and a compiled screen doesn't
 * depend on the switches of the build that compiles it. */
#define TEXT_LEFT 0             /* `MUI_TEXT_LEFT` */
#define WRAP_NONE 0             /* `MUI_WRAP_NONE`, then `MUI_WRAP_ELLIPSIS` and `MUI_WRAP_WORDS` */
#define FLEX_START 0            /* `FLEX_START`, and `MUI_FLEX_ALIGN_START` */
#define FLEX_SELF_AUTO 0xFFu    /* `FLEX_SELF_AUTO` */
#define ALIGN_FILL 0            /* `MUI_ALIGN_FILL` */
#define TOUCH_BLOCK 1           /* `MUI_TOUCH_BLOCK` */
#define TOUCH_PASS 2            /* `MUI_TOUCH_PASS` */
#define FR(n) ((int16_t)-(n))   /* `MUI_FR()` */

#define TEXT_MAX 255            /* the longest text inside an element, and the longest string */
#define WINDOW_MAX 288          /* the default of `MUI_MAX_WINDOW`: every string of an operation is in its first 288 bytes */
#define RULE_DECLS 8            /* declarations in one rule */
#define CHART_POINTS_MAX 1024

/* The tags, by number: the order of `MUI_RT_TAG_*` */
static const char *const k_tags[MUI_RT_TAG_COUNT] = {
    "mui", "panel", "label", "button", "checkbox", "toggle", "slider", "progress", "separator", "textfield",
    "image", "row", "column", "grid", "tabview", "tab", "keyboard", "dialog", "scrollview", "listbox",
    "radio", "combobox", "textarea", "roller", "arc", "spinner", "scrollbar", "tooltip", "chart",
};

static const mui_bundle_tag_t *g_own;            /* your own tags: `mui_bundle_set_tags()` */
static size_t g_own_count;

void mui_bundle_set_tags(const mui_bundle_tag_t *tags, size_t count)
{
    g_own = tags;
    g_own_count = tags ? count : 0;
}

/* ------------------------------------------------------------- the profile */

enum { L_TABS, L_SERIES, L_GRID, L_DEPTH, L_WINDOW, L_ID, L_COUNT };
static const char *const k_limits[L_COUNT] = {
    "MUI_MAX_TABS", "MUI_MAX_CHART_SERIES", "MUI_MAX_GRID", "MUI_MAX_DEPTH", "MUI_MAX_WINDOW", "MUI_MAX_SCRIPT_ID",
};

static struct {
    bool on;
    const char *tag_off[MUI_RT_TAG_COUNT];      /* the switch that leaves out each tag, or NULL */
    const char *need_off[32];                   /* the switch that leaves out each `MUI_RT_NEED_*` bit, or NULL */
    uint32_t forbid;                            /* the `MUI_RT_NEED_*` bits that the firmware lacks */
    uint16_t without;                           /* the `MUI_RT_SCRIPT_*` bits */
    int32_t limit[L_COUNT];
} g_profile;

/* Whether `list` holds the word `word` */
static bool listed(const char *const *list, unsigned n, const char *word)
{
    for (unsigned i = 0; i < n; i++)
        if (!strcmp(list[i], word)) return true;
    return false;
}

/* Whether `list` holds one of the words of `needs`, which spaces separate */
static bool needs_listed(const char *const *list, unsigned n, const char *needs)
{
    for (size_t len; *needs; needs += len + (needs[len] == ' ')) {
        len = strcspn(needs, " ");
        for (unsigned i = 0; i < n; i++)
            if (strlen(list[i]) == len && !strncmp(list[i], needs, len)) return true;
    }
    return false;
}

bool mui_bundle_set_profile(const mui_bundle_profile_t *profile, char error[96])
{
    unsigned nt, ns, nl, n = 0;
    const mui_rt_target_tag_t *t = mui_rt_target_tags(&nt);
    const mui_rt_target_switch_t *s = mui_rt_target_switches(&ns);
    const mui_rt_target_limit_t *l = mui_rt_target_limits(&nl);
    const char *off[96];                        /* the names of the tables that are off */
    memset(&g_profile, 0, sizeof g_profile);
    error[0] = 0;
    if (!profile) return true;
    for (const char *p = profile->off ? profile->off : ""; *p; ) {
        size_t len = strcspn(p, " ");
        const char *name = NULL;
        for (unsigned i = 0; i < nt && !name; i++)
            if (t[i].macro[0] && strlen(t[i].macro) == len && !strncmp(t[i].macro, p, len)) name = t[i].macro;
        for (unsigned i = 0; i < ns && !name; i++)
            if (strlen(s[i].macro) == len && !strncmp(s[i].macro, p, len)) name = s[i].macro;
        if (!name) {
            snprintf(error, 96, "not a switch of the tables: %.*s", (int)(len > 60 ? 60 : len), p);
            return false;
        }
        if (!listed(off, n, name) && n < sizeof off / sizeof off[0]) off[n++] = name;
        p += len;
        while (*p == ' ') p++;
    }
    /* what needs a switch that is off is off too, as the firmware fails to build otherwise */
    for (bool more = true; more; ) {
        more = false;
        for (unsigned i = 0; i < nt + ns; i++) {
            const char *macro = i < nt ? t[i].macro : s[i - nt].macro, *req = i < nt ? t[i].requires : s[i - nt].requires;
            if (macro[0] && needs_listed(off, n, req) && !listed(off, n, macro) && n < sizeof off / sizeof off[0]) {
                off[n++] = macro;
                more = true;
            }
        }
    }
    for (unsigned k = 0; k < L_COUNT; k++)
        for (unsigned i = 0; i < nl; i++)
            if (!strcmp(l[i].macro, k_limits[k])) g_profile.limit[k] = l[i].value;
    for (size_t k = 0; k < profile->limit_count; k++) {
        const mui_bundle_limit_t *v = &profile->limits[k];
        bool known = false;
        for (unsigned i = 0; i < nl; i++) known = known || (v->macro && l[i].macro[0] && !strcmp(l[i].macro, v->macro));
        if (!known || v->value < 1) {
            snprintf(error, 96, known ? "a limit below 1: %.60s" : "not a limit of the tables: %.60s", v->macro ? v->macro : "");
            memset(&g_profile, 0, sizeof g_profile);
            return false;
        }
        for (unsigned i = 0; i < L_COUNT; i++)
            if (!strcmp(k_limits[i], v->macro)) g_profile.limit[i] = v->value;
    }
    for (unsigned i = 0; i < nt; i++) {
        if (!t[i].macro[0] || !listed(off, n, t[i].macro)) continue;
        for (unsigned k = 0; k < MUI_RT_TAG_COUNT; k++)
            if (!strcmp(k_tags[k], t[i].name)) g_profile.tag_off[k] = t[i].macro;
        g_profile.forbid |= t[i].need;          /* the attributes of a row's or a grid's children */
        for (unsigned b = 0; b < 32; b++)
            if (t[i].need >> b & 1u) g_profile.need_off[b] = t[i].macro;
    }
    for (unsigned i = 0; i < ns; i++) {
        if (!listed(off, n, s[i].macro)) continue;
        g_profile.forbid |= s[i].need;
        g_profile.without |= s[i].script;
        for (unsigned b = 0; b < 32; b++)
            if (s[i].need >> b & 1u) g_profile.need_off[b] = s[i].macro;
    }
    g_profile.on = true;
    return true;
}

uint16_t mui_bundle_profile_without(void) { return g_profile.without; }

int mui_bundle_tag_id(const char *name)
{
    for (int i = 0; i < MUI_RT_TAG_COUNT; i++)
        if (!strcmp(k_tags[i], name)) return i;
    return -1;
}

static const mui_bundle_tag_t *own_tag(uint8_t id)
{
    for (size_t i = 0; i < g_own_count; i++)
        if (g_own[i].id == id) return &g_own[i];
    return NULL;
}

static const char *tag_name(uint8_t tag)
{
    if (tag < MUI_RT_TAG_COUNT) return k_tags[tag];
    const mui_bundle_tag_t *own = own_tag(tag);
    return own ? own->name : "";
}

typedef struct rule {
    struct rule *next;
    char sel[24];                               /* "tag" or ".class" */
    uint8_t n;
    struct { char key[14]; char val[24]; } decl[RULE_DECLS];
} rule_t;

typedef struct {
    uint8_t tag;                /* `MUI_RT_TAG_*`, or the number of one of your own tags */
    bool has_text;              /* a label or a button: its text goes in TEXT */
    uint16_t tabs;              /* the tabs of a tab view so far */
} frame_t;

typedef struct {
    uint8_t *data;
    size_t size, cap;
    uint8_t op[3 + 65535];      /* the operation being written */
    size_t op_len;
    const char *why;
    char why_buf[96];
    const mui_xml_t *x;
    uint32_t needs;             /* `MUI_RT_NEED_*` of what the screen uses */
    size_t longest;             /* the window that the strings need */
    size_t str_end;             /* the end of the last string of the operation being written */
    uint8_t depth, deepest;     /* open elements */
    int series, tracks;         /* of the chart or the grid being written */
    const char *cur;            /* the name of the element being written */
    frame_t stack[MUI_XML_DEPTH_MAX + 1];
    char text[TEXT_MAX + 1];    /* the text since the last tag, with runs of white space as one space */
    size_t text_len;
    uint8_t collect;            /* 1 inside `<script>`, 2 inside `<style>` */
    char *sheet;                /* the text of a `<style>` */
    size_t sheet_len;
    rule_t *rules, *rules_tail;
} writer_t;

/* ------------------------------------------------------------------ output */

static bool fail(writer_t *w, const char *what, const char *name)
{
    if (!w->why) {
        snprintf(w->why_buf, sizeof w->why_buf, "line %u: %s%s%s%s", (unsigned)(w->x ? w->x->line : 0), what,
                 name ? " <" : "", name ? name : "", name ? ">" : "");
        w->why = w->why_buf;
    }
    return false;
}

/* An element that the profile's firmware leaves out: `macro` is the switch */
static bool fail_off(writer_t *w, const char *tag, const char *macro)
{
    if (!w->why) {
        snprintf(w->why_buf, sizeof w->why_buf, "line %u: <%s>: the firmware is built with `%s=0`",
                 (unsigned)(w->x ? w->x->line : 0), tag, macro);
        w->why = w->why_buf;
    }
    return false;
}

/* An element past a limit of the profile's firmware */
static bool fail_limit(writer_t *w, const char *tag, const char *what, long have, int k)
{
    if (!w->why) {
        snprintf(w->why_buf, sizeof w->why_buf, "line %u: <%s> has %ld %s: the firmware allows %ld (%s)",
                 (unsigned)(w->x ? w->x->line : 0), tag, have, what, (long)g_profile.limit[k], k_limits[k]);
        w->why = w->why_buf;
    }
    return false;
}

/* The first `MUI_RT_NEED_*` bit that the screen uses and the profile leaves out */
static bool check_needs(writer_t *w, const char *tag)
{
    const uint32_t bad = g_profile.on ? w->needs & g_profile.forbid : 0;
    if (!bad) return true;
    unsigned b = 0;
    while (!(bad >> b & 1u)) b++;
    return fail_off(w, tag, g_profile.need_off[b] ? g_profile.need_off[b] : "?");
}

static bool append(writer_t *w, const void *data, size_t len)
{
    if (w->size + len > w->cap) {
        size_t cap = w->cap ? w->cap : 256;
        while (cap < w->size + len) cap *= 2;
        uint8_t *grown = (uint8_t *)realloc(w->data, cap);
        if (!grown) return fail(w, "out of memory", NULL);
        w->data = grown;
        w->cap = cap;
    }
    if (len) memcpy(w->data + w->size, data, len);
    w->size += len;
    return true;
}

static void begin(writer_t *w, uint8_t code) { w->op[0] = code; w->op_len = 3; w->str_end = 0; }

static void put(writer_t *w, const void *data, size_t len)
{
    if (w->op_len + len > sizeof w->op) {
        w->op_len = sizeof w->op + 1;           /* too big: `finish()` says so */
        return;
    }
    memcpy(w->op + w->op_len, data, len);
    w->op_len += len;
}

static void put_u8(writer_t *w, unsigned v) { uint8_t b = (uint8_t)v; put(w, &b, 1); }
static void put_i16(writer_t *w, int32_t v) { uint8_t b[2] = { (uint8_t)v, (uint8_t)((uint32_t)v >> 8) }; put(w, b, 2); }
static void put_u32(writer_t *w, uint32_t v)
{
    uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    put(w, b, 4);
}
/* A string, at most `TEXT_MAX` bytes and a zero. The device reads it from the window. */
static void put_str(writer_t *w, const char *s)
{
    size_t len = strlen(s ? s : "");
    put(w, s ? s : "", len > TEXT_MAX ? TEXT_MAX : len);
    put(w, "", 1);
    w->str_end = w->op_len - 3;
}

static bool finish(writer_t *w)
{
    if (w->op_len > sizeof w->op) return fail(w, "an element is too big", NULL);
    size_t len = w->op_len - 3;
    if (w->str_end > WINDOW_MAX) return fail(w, "the strings of one element are longer than 288 bytes", NULL);
    if (g_profile.on && (int32_t)w->str_end > g_profile.limit[L_WINDOW])
        return fail_limit(w, w->cur, "bytes of strings", (long)w->str_end, L_WINDOW);
    w->op[1] = (uint8_t)len;
    w->op[2] = (uint8_t)(len >> 8);
    if (w->str_end > w->longest) w->longest = w->str_end;
    return append(w, w->op, w->op_len);
}

/* --------------------------------------------------------- reading values */

static const char *attr(const mui_xml_attr_t *a, uint8_t n, const char *name)
{
    for (uint8_t i = 0; i < n; i++)
        if (!strcmp(a[i].name, name)) return a[i].value;
    return NULL;
}

static bool parse_int(const char *s, int32_t *out)
{
    bool neg = false, any = false;
    int32_t v = 0;
    if (*s == '-') { neg = true; s++; }
    for (; *s >= '0' && *s <= '9'; s++) { v = v * 10 + (*s - '0'); any = true; if (v > 1000000) return false; }
    if (!any || *s) return false;
    /* Every number is kept in 16 bits, because the widgets store them so: 40000 is 32767, and not -25536 */
    *out = neg ? (v > 32768 ? -32768 : -v) : (v > 32767 ? 32767 : v);
    return true;
}

static int32_t num(const char *v, int32_t fallback)
{
    int32_t n;
    return v && parse_int(v, &n) ? n : fallback;
}

static int32_t range(const char *v, int32_t fallback, int32_t lo, int32_t hi)
{
    int32_t n = num(v, fallback);
    return n < lo ? lo : n > hi ? hi : n;
}

/* A bare attribute, "true", "1", and "yes" are true; "false", "0", and "no" are false */
static bool boolean(const char *v, bool fallback)
{
    if (!v) return fallback;
    if (!*v || !strcmp(v, "true") || !strcmp(v, "1") || !strcmp(v, "yes")) return true;
    if (!strcmp(v, "false") || !strcmp(v, "0") || !strcmp(v, "no")) return false;
    return fallback;
}

static bool is_boolean(const char *v) { return v && boolean(v, true) == boolean(v, false); }

/* The place of `v` in `words`, separated by commas, or `fallback` */
static unsigned choice(const char *v, const char *words, unsigned fallback)
{
    unsigned i = 0;
    for (const char *w = words; v && *w; i++) {
        size_t n = strcspn(w, ",");
        if (strlen(v) == n && !memcmp(v, w, n)) return i;
        w += n + (w[n] == ',');
    }
    return fallback;
}

static int hex_digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* "#rgb", "#rrggbb", or a name such as "red" */
static bool parse_color(const char *s, uint32_t *out)
{
    static const struct { const char *name; uint32_t color; } names[] = {
        { "black", 0x000000 }, { "white", 0xFFFFFF }, { "red", 0xD32F2F }, { "green", 0x388E3C },
        { "blue", 0x1976D2 }, { "yellow", 0xFBC02D }, { "orange", 0xF57C00 }, { "purple", 0x7B1FA2 },
        { "gray", 0x808080 }, { "grey", 0x808080 }, { "cyan", 0x00ACC1 }, { "magenta", 0xC2185B },
    };
    if (!s) return false;
    if (*s == '#') {
        size_t n = strlen(s + 1);
        uint32_t v = 0;
        for (const char *p = s + 1; *p; p++) {
            int d = hex_digit(*p);
            if (d < 0) return false;
            v = v * 16u + (uint32_t)d;
        }
        if (n == 6) { *out = v & 0xFFFFFFu; return true; }
        if (n == 3) { *out = MUI_RGB(((v >> 8) & 15u) * 17u, ((v >> 4) & 15u) * 17u, (v & 15u) * 17u); return true; }
        return false;
    }
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (!strcmp(s, names[i].name)) { *out = names[i].color; return true; }
    return false;
}

/* A position or a size: a number, or a percentage of the parent, which the device works out */
static bool dimension(const char *s, int32_t *out, bool *percent)
{
    size_t len = strlen(s);
    *percent = len && s[len - 1] == '%';
    if (*percent) {
        char tmp[12];
        if (len >= sizeof tmp) return false;
        memcpy(tmp, s, len - 1);
        tmp[len - 1] = 0;
        return parse_int(tmp, out);
    }
    return parse_int(s, out);
}

/* ------------------------------------------------------------ style rules */

static char *trim(char *s, char **end_out)
{
    char *e = s + strlen(s);
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) e--;
    *end_out = e;
    return s;
}

static bool add_rule(writer_t *w, const char *sel, size_t sel_len, const rule_t *decls)
{
    if (!sel_len || sel_len >= sizeof decls->sel) return true;
    rule_t *r = (rule_t *)malloc(sizeof *r);
    if (!r) return fail(w, "out of memory", NULL);
    *r = *decls;
    memcpy(r->sel, sel, sel_len);
    r->sel[sel_len] = 0;
    r->next = NULL;
    if (w->rules_tail) w->rules_tail->next = r; else w->rules = r;
    w->rules_tail = r;
    return true;
}

/* Reads a style sheet: `selector, selector { key: value; ... }`. A rule that it
 * can't read is skipped, like a rule that CSS can't read. */
static bool read_sheet(writer_t *w, char *p)
{
    bool ok = true;
    while (ok && p && *p) {
        char *open = strchr(p, '{');
        char *close = open ? strchr(open, '}') : NULL;
        if (!close) break;
        *open = 0;
        *close = 0;
        rule_t decls;
        memset(&decls, 0, sizeof decls);
        char *d = open + 1;
        while (*d && decls.n < RULE_DECLS) {
            char *semi = strchr(d, ';');
            if (semi) *semi = 0;
            char *colon = strchr(d, ':');
            if (colon) {
                *colon = 0;
                char *ke, *ve;
                char *k = trim(d, &ke), *v = trim(colon + 1, &ve);
                size_t kl = (size_t)(ke - k), vl = (size_t)(ve - v);
                if (kl && kl < sizeof decls.decl[0].key && vl < sizeof decls.decl[0].val) {
                    memcpy(decls.decl[decls.n].key, k, kl);
                    memcpy(decls.decl[decls.n].val, v, vl);
                    decls.n++;
                }
            }
            if (!semi) break;
            d = semi + 1;
        }
        for (char *s = p;;) {                       /* the selectors, separated by commas */
            char *comma = strchr(s, ',');
            if (comma) *comma = 0;
            char *se;
            char *sel = trim(s, &se);
            ok = add_rule(w, sel, (size_t)(se - sel), &decls);
            if (!comma || !ok) break;
            s = comma + 1;
        }
        p = close + 1;
    }
    return ok;
}

/* The value of a style key for an element: its own attribute first, then the
 * class rules, and last the tag rules. A rule later in the sheet beats an
 * earlier one. */
static const char *style_value(const writer_t *w, const char *tag, const mui_xml_attr_t *a, uint8_t n, const char *key)
{
    const char *own = attr(a, n, key), *cls = attr(a, n, "class");
    if (own) return own;
    for (int pass = 0; pass < 2; pass++) {
        const char *found = NULL;
        for (const rule_t *r = w->rules; r; r = r->next) {
            bool match = false;
            if (pass == 0 && r->sel[0] == '.' && cls) {
                size_t sl = strlen(r->sel + 1);
                for (const char *c = cls; *c;) {
                    while (*c == ' ') c++;
                    size_t cl = 0;
                    while (c[cl] && c[cl] != ' ') cl++;
                    if (cl == sl && !memcmp(c, r->sel + 1, cl)) match = true;
                    c += cl;
                }
            } else if (pass == 1 && r->sel[0] != '.') {
                match = !strcmp(r->sel, tag);
            }
            for (uint8_t j = 0; match && j < r->n; j++)
                if (!strcmp(r->decl[j].key, key)) found = r->decl[j].val;
        }
        if (found) return found;
    }
    return NULL;
}

/* --------------------------------------------------------------- the tags */

/* Splits `s` at `sep` into strings, after a count of 2 bytes */
static void put_list(writer_t *w, const char *s, char sep)
{
    uint16_t n = s && *s ? 1 : 0;
    for (const char *p = s; n && *p; p++) n += *p == sep;
    put_i16(w, n);
    size_t bytes = 0;                   /* the rows' bytes, so that the device copies them in one read */
    for (const char *p = s; n && p;) {
        const char *end = strchr(p, sep);
        bytes += (end ? (size_t)(end - p) : strlen(p)) + 1;
        p = end ? end + 1 : NULL;
    }
    put_i16(w, (int32_t)(bytes > 65535 ? 65535 : bytes));
    for (const char *p = s; n && p;) {
        const char *end = strchr(p, sep);
        size_t len = end ? (size_t)(end - p) : strlen(p);
        put(w, p, len);
        put_u8(w, 0);
        p = end ? end + 1 : NULL;
    }
}

/* Track sizes such as "40, 1fr, 2fr": a count, then pixels, or shares of what is left */
static void put_tracks(writer_t *w, const char *s)
{
    int16_t t[16];
    uint8_t n = 0;
    while (s && *s && n < 16) {
        while (*s == ' ' || *s == ',') s++;
        if (!*s) break;
        int32_t v = 0;
        bool any = false;
        while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); any = true; s++; if (v > 30000) v = 30000; }
        if (!any) break;
        if (s[0] == 'f' && s[1] == 'r') { t[n++] = FR(v ? v : 1); s += 2; }
        else t[n++] = (int16_t)v;
    }
    put_u8(w, n);
    for (uint8_t i = 0; i < n; i++) put_i16(w, t[i]);
    if (n > w->tracks) w->tracks = n;
}

/* The number at `*p` of a chart's values, and moves `*p` past it. Returns false at the end of a series. */
static bool next_value(const char **p, int16_t *out)
{
    const char *s = *p;
    while (*s == ' ' || *s == ',') s++;
    bool minus = *s == '-';
    if (minus) s++;
    int32_t v = 0;
    bool any = false;
    for (; *s >= '0' && *s <= '9'; s++, any = true)
        if (v <= 32767) v = v * 10 + (*s - '0');
    *p = s;
    if (v > 32767) v = 32767;
    *out = (int16_t)(minus ? -v : v);
    return any;
}

/* `values="1,2,3|4,5"` is two series. `colors="red|#00f"` colors them in turn. */
static void put_chart(writer_t *w, const mui_xml_attr_t *a, uint8_t n)
{
    const char *values = attr(a, n, "values"), *p = values ? values : "", *c = attr(a, n, "colors");
    int series = 1, count = 0, longest = 0;
    int16_t v;
    for (;;) {
        if (next_value(&p, &v)) { if (++count > longest) longest = count; continue; }
        if (*p != '|') break;
        p++;
        series++;
        count = 0;
    }
    w->series = series;
    put_i16(w, range(attr(a, n, "points"), longest > 1 ? longest : 20, 2, CHART_POINTS_MAX));
    put_u8(w, (unsigned)(series > 255 ? 255 : series));
    put_u8(w, choice(attr(a, n, "type"), "line,bar", 0));
    put_i16(w, range(attr(a, n, "min"), 0, -32768, 32767));
    put_i16(w, range(attr(a, n, "max"), 100, -32768, 32767));
    put_u8(w, (unsigned)range(attr(a, n, "grid"), 0, 0, 255));
    uint32_t colors[255];
    unsigned nc = 0;
    while (c && nc < 255) {
        char name[12];
        const char *end = strchr(c, '|');
        size_t len = end ? (size_t)(end - c) : strlen(c);
        colors[nc] = 0xFFFFFFFFu;
        if (len < sizeof name) {
            memcpy(name, c, len);
            name[len] = 0;
            if (!parse_color(name, &colors[nc])) colors[nc] = 0xFFFFFFFFu;
        }
        nc++;
        c = end ? end + 1 : NULL;
    }
    put_u8(w, nc);
    for (unsigned i = 0; i < nc; i++) put_u32(w, colors[i]);
    p = values ? values : "";
    for (int i = 0; i < series && i < 255; i++) {
        int16_t got[CHART_POINTS_MAX];
        uint16_t k = 0;
        while (next_value(&p, &v)) if (k < CHART_POINTS_MAX) got[k++] = v;
        put_i16(w, k);
        for (uint16_t j = 0; j < k; j++) put_i16(w, got[j]);
        if (*p != '|') {
            for (i++; i < series && i < 255; i++) put_i16(w, 0);
            break;
        }
        p++;
    }
}

/* Writes the arguments of a tag, in the order that its `create` reads them */
static bool tag_args(writer_t *w, uint8_t tag, const mui_xml_attr_t *a, uint8_t n, bool panel_none)
{
    const char *text = attr(a, n, "text");
    switch (tag) {
    case MUI_RT_TAG_MUI: put_u8(w, choice(attr(a, n, "theme"), "light,dark,mono,mui-light,mui-dark", 255)); break;
    case MUI_RT_TAG_PANEL: put_u8(w, panel_none); break;
    case MUI_RT_TAG_LABEL:
        put_str(w, text);
        put_u8(w, choice(attr(a, n, "align"), "left,center,right", TEXT_LEFT));
        put_u8(w, attr(a, n, "wrap") ? choice(attr(a, n, "wrap"), "none,ellipsis,words", WRAP_NONE) : 255);
        break;
    case MUI_RT_TAG_BUTTON: put_str(w, text); break;
    case MUI_RT_TAG_CHECKBOX: put_str(w, text); put_u8(w, boolean(attr(a, n, "checked"), false)); break;
    case MUI_RT_TAG_TOGGLE: put_u8(w, boolean(attr(a, n, "on"), false)); break;
    case MUI_RT_TAG_SLIDER:
    case MUI_RT_TAG_ARC: {
        int32_t min = num(attr(a, n, "min"), 0), max = num(attr(a, n, "max"), 100);
        if (max <= min) return fail(w, "max must be above min in", k_tags[tag]);
        put_i16(w, min);
        put_i16(w, max);
        put_i16(w, num(attr(a, n, "value"), min));
        if (tag == MUI_RT_TAG_ARC) {
            put_i16(w, attr(a, n, "width") ? range(attr(a, n, "width"), 0, 0, 255) : -1);
            put_u8(w, boolean(attr(a, n, "readonly"), false));
        }
        break;
    }
    case MUI_RT_TAG_PROGRESS: put_i16(w, num(attr(a, n, "value"), 0)); break;
    case MUI_RT_TAG_TEXTFIELD:
    case MUI_RT_TAG_TEXTAREA:
        put_i16(w, range(attr(a, n, "capacity"), tag == MUI_RT_TAG_TEXTFIELD ? 64 : 128, 1, 4095));
        put_str(w, text);
        break;
    case MUI_RT_TAG_IMAGE: put_str(w, attr(a, n, "src")); break;
    case MUI_RT_TAG_ROW:
    case MUI_RT_TAG_COLUMN: {
        put_u8(w, (unsigned)range(attr(a, n, "gap"), 0, 0, 255));
        put_u8(w, (unsigned)range(attr(a, n, "padding"), 0, 0, 255));
        put_u8(w, choice(attr(a, n, "justify"), "start,center,end,between,around", FLEX_START));
        put_u8(w, choice(attr(a, n, "align"), "start,center,end,stretch", FLEX_START));
        put_u8(w, boolean(attr(a, n, "wrap"), false));
        /* 2: the device makes it fit its content if its parent is a flex container,
         * unless the screen gives it a size */
        const char *autosize = attr(a, n, "autosize");
        put_u8(w, is_boolean(autosize) ? boolean(autosize, false) : !attr(a, n, "w") && !attr(a, n, "h") ? 2u : 0u);
        break;
    }
    case MUI_RT_TAG_GRID:
        put_tracks(w, attr(a, n, "rows"));
        put_tracks(w, attr(a, n, "cols"));
        put_u8(w, (unsigned)range(attr(a, n, "gap"), 0, 0, 255));
        break;
    case MUI_RT_TAG_TABVIEW: put_u8(w, (unsigned)range(attr(a, n, "selected"), 0, 0, 255)); break;
    case MUI_RT_TAG_TAB: put_str(w, attr(a, n, "title")); break;
    case MUI_RT_TAG_DIALOG: {
        const char *title = attr(a, n, "title"), *message = attr(a, n, "message"), *list = attr(a, n, "buttons");
        char text[96];
        const char *names[6];
        uint8_t count = 0;
        put_u8(w, (boolean(attr(a, n, "open"), false) ? 1u : 0u) | (title ? 2u : 0u) | (message ? 4u : 0u));
        put_str(w, title);
        put_str(w, message);
        /* up to 6 names, separated by commas: the sixth keeps the rest */
        snprintf(text, sizeof text, "%s", list && *list ? list : "OK");
        for (char *p = text; count < 6;) {
            names[count++] = p;
            p = strchr(p, ',');
            if (!p) break;
            *p++ = 0;
        }
        put_u8(w, count);
        for (uint8_t i = 0; i < count; i++) put_str(w, names[i]);
        break;
    }
    case MUI_RT_TAG_LISTBOX:
    case MUI_RT_TAG_COMBOBOX:
    case MUI_RT_TAG_ROLLER:
        put_i16(w, num(attr(a, n, "selected"), tag == MUI_RT_TAG_ROLLER ? 0 : -1));
        put_list(w, attr(a, n, "items"), '|');
        break;
    case MUI_RT_TAG_RADIO:
        put_str(w, text);
        put_u8(w, (unsigned)range(attr(a, n, "group"), 0, 0, 255));
        put_u8(w, boolean(attr(a, n, "checked"), false));
        break;
    case MUI_RT_TAG_SPINNER: put_i16(w, attr(a, n, "period") ? range(attr(a, n, "period"), 1000, 1, 65535) : 0); break;
    case MUI_RT_TAG_SCROLLBAR:
        put_str(w, attr(a, n, "for"));
        put_i16(w, num(attr(a, n, "total"), 100));
        put_i16(w, num(attr(a, n, "page"), 10));
        put_i16(w, num(attr(a, n, "value"), 0));
        break;
    case MUI_RT_TAG_TOOLTIP:
        put_str(w, attr(a, n, "for"));
        put_str(w, text);
        put_i16(w, range(attr(a, n, "delay"), 500, 0, 65535));
        break;
    case MUI_RT_TAG_CHART: put_chart(w, a, n); break;
    default: break;                     /* separator, keyboard, scrollview: none */
    }
    if (tag < MUI_RT_TAG_COUNT) return true;
    /* your own tag: each argument of its list, in order */
    const mui_bundle_tag_t *own = own_tag(tag);
    for (const char *p = own ? own->args : ""; p && *p;) {
        char key[32];
        size_t k = 0;
        while (*p == ' ') p++;
        if (!*p) break;
        while (*p && *p != ':' && *p != ' ' && k < sizeof key - 1) key[k++] = *p++;
        key[k] = 0;
        if (*p != ':' || !k || !p[1] || (p[2] && p[2] != ' ')) return fail(w, "a bad argument list in the tag", own->name);
        const char *v = attr(a, n, key);
        uint32_t color = 0;
        switch (p[1]) {
        case 's': put_str(w, v); break;
        case 'b': put_u8(w, boolean(v, false)); break;
        case 'u': put_u8(w, (unsigned)range(v, 0, 0, 255)); break;
        case 'i': put_i16(w, range(v, 0, INT16_MIN, INT16_MAX)); break;
        case 'c': put_u32(w, parse_color(v, &color) ? color : 0); break;
        default: return fail(w, "a bad argument list in the tag", own->name);
        }
        p += 2;
    }
    return true;
}

/* ------------------------------------------------------------ an element */

/* Notes what the screen uses, for the head */
static void note_needs(writer_t *w, const mui_xml_attr_t *attrs, uint8_t count)
{
    static const struct { const char *name; uint32_t need; } by_name[] = {
        { "id", MUI_RT_NEED_IDS }, { "onclick", MUI_RT_NEED_HANDLERS }, { "onchange", MUI_RT_NEED_HANDLERS },
        { "onsubmit", MUI_RT_NEED_HANDLERS }, { "onchoice", MUI_RT_NEED_HANDLERS },
        { "theme", MUI_RT_NEED_THEME }, { "opacity", MUI_RT_NEED_OPACITY },
        { "touch", MUI_RT_NEED_TOUCH }, { "goto", MUI_RT_NEED_PAGES | MUI_RT_NEED_HANDLERS },
        { "back", MUI_RT_NEED_PAGES | MUI_RT_NEED_HANDLERS },
        { "grow", MUI_RT_NEED_FLEX_ITEM }, { "margin", MUI_RT_NEED_FLEX_ITEM }, { "self", MUI_RT_NEED_FLEX_ITEM },
        { "row", MUI_RT_NEED_GRID_ITEM }, { "col", MUI_RT_NEED_GRID_ITEM }, { "row-span", MUI_RT_NEED_GRID_ITEM },
        { "col-span", MUI_RT_NEED_GRID_ITEM }, { "cell", MUI_RT_NEED_GRID_ITEM },
    };
    for (uint8_t i = 0; i < count; i++)
        for (size_t k = 0; k < sizeof by_name / sizeof by_name[0]; k++)
            if (!strcmp(attrs[i].name, by_name[k].name)) w->needs |= by_name[k].need;
}

/* HANDLERS: the names for a click, a change, and a submit. `goto` and `back` are
 * a click that needs no script. */
static void put_handlers(writer_t *w, const mui_xml_attr_t *a, uint8_t n)
{
    static const char *const names[3] = { "onclick", "onchange", "onsubmit" };
    const char *v[3];
    char nav[MUI_MAX_PAGE_NAME + 6];
    bool any = false;
    for (int i = 0; i < 3; i++) {
        v[i] = attr(a, n, names[i]);
        if (v[i] && !*v[i]) v[i] = NULL;
    }
    if (!v[0]) {                                    /* `onchoice` on a dialog is its click */
        v[0] = attr(a, n, "onchoice");
        if (v[0] && !*v[0]) v[0] = NULL;
    }
    if (!v[0]) {
        const char *page = attr(a, n, "goto");
        if (page && *page && strlen(page) < MUI_MAX_PAGE_NAME) {
            snprintf(nav, sizeof nav, "@goto:%s", page);
            v[0] = nav;
        } else if (attr(a, n, "back")) {
            v[0] = "@back";
        }
    }
    for (int i = 0; i < 3; i++) any = any || v[i];
    if (!any) return;
    begin(w, OP_HANDLERS);
    for (int i = 0; i < 3; i++) put_str(w, v[i]);
}

/* STYLE: the six style keys, from the element and the rules. A panel's `bg` is
 * its own color; a button's `color` is also the `surface` its label uses. */
static bool put_style(writer_t *w, uint8_t tag, const mui_xml_attr_t *a, uint8_t n)
{
    const char *name = tag_name(tag);
    const char *bg = style_value(w, name, a, n, "bg"), *color = style_value(w, name, a, n, "color");
    const char *radius = style_value(w, name, a, n, "radius"), *border = style_value(w, name, a, n, "border");
    const char *bcolor = style_value(w, name, a, n, "border-color"), *shadow = style_value(w, name, a, n, "shadow");
    uint32_t c_bg = 0, c_text = 0, c_border = 0;
    int32_t r = 0, b = 0;
    uint8_t m = 0;
    if (!bg && !color && !radius && !border && !bcolor && !shadow) return true;
    w->needs |= MUI_RT_NEED_STYLE;
    if (parse_color(bg, &c_bg)) m |= tag == MUI_RT_TAG_PANEL ? S_PANEL : S_ACCENT;
    if (parse_color(color, &c_text)) m |= S_TEXT | (tag == MUI_RT_TAG_BUTTON ? S_SURFACE : 0);
    if (radius && parse_int(radius, &r)) m |= S_RADIUS;
    if (border && parse_int(border, &b)) m |= S_BORDER;
    if (parse_color(bcolor, &c_border)) m |= S_BCOLOR;
    if (shadow) m |= S_SHADOW;
    if (border || bcolor) w->needs |= MUI_RT_NEED_BORDER;
    if (shadow) w->needs |= MUI_RT_NEED_SHADOW;
    begin(w, OP_STYLE);
    put_u8(w, m);
    if (m & (S_ACCENT | S_PANEL)) put_u32(w, c_bg);
    if (m & S_TEXT) put_u32(w, c_text);
    if (m & S_SURFACE) put_u32(w, c_text);
    if (m & S_RADIUS) put_u8(w, (unsigned)(r < 0 ? 0 : r > 255 ? 255 : r));
    if (m & S_BORDER) put_u8(w, (unsigned)(b < 0 ? 0 : b > 255 ? 255 : b));
    if (m & S_BCOLOR) put_u32(w, c_border);
    if (m & S_SHADOW) put_u8(w, (unsigned)range(shadow, 0, 0, 255));
    return finish(w);
}

static bool element(writer_t *w, uint8_t tag, const mui_xml_attr_t *a, uint8_t n)
{
    const char *s;
    const char *bg = style_value(w, tag_name(tag), a, n, "bg");
    uint32_t unused;
    const bool panel_none = tag == MUI_RT_TAG_PANEL && bg && !parse_color(bg, &unused) && !strcmp(bg, "none");
    if (panel_none) w->needs |= MUI_RT_NEED_PANEL_NONE;
    note_needs(w, a, n);

    if (g_profile.on && (s = attr(a, n, "id")) && (int32_t)strlen(s) >= g_profile.limit[L_ID])
        return fail_limit(w, tag_name(tag), "bytes of id", (long)strlen(s) + 1, L_ID);

    w->series = w->tracks = 0;
    begin(w, OP_NEW);
    put_u8(w, tag);
    if (!tag_args(w, tag, a, n, panel_none) || !finish(w)) return false;
    if (g_profile.on && w->series > g_profile.limit[L_SERIES]) return fail_limit(w, tag_name(tag), "series", w->series, L_SERIES);
    if (g_profile.on && w->tracks > g_profile.limit[L_GRID]) return fail_limit(w, tag_name(tag), "tracks", w->tracks, L_GRID);

    /* RECT: always, as the device always sets the position and the size */
    static const char *const keys[4] = { "x", "y", "w", "h" };
    uint8_t mask = 0;
    int32_t v[4];
    for (int i = 0; i < 4; i++) {
        bool percent;
        if ((s = attr(a, n, keys[i])) && dimension(s, &v[i], &percent)) {
            mask |= (uint8_t)(1u << i);
            if (percent) {
                mask |= (uint8_t)(1u << (i + 4));
                w->needs |= MUI_RT_NEED_PERCENT;
            }
        }
    }
    begin(w, OP_RECT);
    put_u8(w, mask);
    for (int i = 0; i < 4; i++)
        if ((mask >> i) & 1u) put_i16(w, v[i]);
    if (!finish(w)) return false;

    const unsigned flags = (boolean(attr(a, n, "hidden"), false) ? 1u : 0u) | (boolean(attr(a, n, "disabled"), false) ? 2u : 0u);
    if (flags) {
        begin(w, OP_FLAGS);
        put_u8(w, flags);
        if (!finish(w)) return false;
    }
    if ((s = attr(a, n, "touch")) && (!strcmp(s, "pass") || !strcmp(s, "block"))) {
        begin(w, OP_TOUCH);
        put_u8(w, !strcmp(s, "pass") ? TOUCH_PASS : TOUCH_BLOCK);
        if (!finish(w)) return false;
    }
    if ((s = attr(a, n, "opacity"))) {
        int32_t o;
        bool percent;
        if (dimension(s, &o, &percent)) {
            if (percent) o = 255 * o / 100;
            begin(w, OP_OPACITY);
            put_u8(w, (unsigned)(o < 0 ? 0 : o > 255 ? 255 : o));
            if (!finish(w)) return false;
        }
    }
    if ((s = attr(a, n, "font"))) {
        begin(w, OP_FONT);
        put_str(w, s);
        if (!finish(w)) return false;
    }
    if ((s = attr(a, n, "id")) && *s) {
        begin(w, OP_ID);
        put_str(w, s);
        if (!finish(w)) return false;
    }
    w->op_len = 0;
    put_handlers(w, a, n);
    if (w->op_len && !finish(w)) return false;
    /* PLACE: for a container's tag, which checks that it is the parent */
    if (attr(a, n, "grow") || attr(a, n, "margin") || attr(a, n, "self")) {
        begin(w, OP_PLACE);
        put_u8(w, MUI_RT_PLACE_FLEX);
        put_u8(w, (unsigned)range(attr(a, n, "grow"), 0, 0, 255));
        put_u8(w, (unsigned)range(attr(a, n, "margin"), 0, 0, 255));
        put_u8(w, choice(attr(a, n, "self"), "start,center,end,stretch", FLEX_SELF_AUTO));
        if (!finish(w)) return false;
    }
    if (attr(a, n, "row") || attr(a, n, "col")) {
        begin(w, OP_PLACE);
        put_u8(w, MUI_RT_PLACE_GRID);
        put_u8(w, (unsigned)range(attr(a, n, "row"), 0, 0, 255));
        put_u8(w, (unsigned)range(attr(a, n, "col"), 0, 0, 255));
        put_u8(w, (unsigned)range(attr(a, n, "row-span"), 1, 1, 255));
        put_u8(w, (unsigned)range(attr(a, n, "col-span"), 1, 1, 255));
        put_u8(w, choice(attr(a, n, "cell"), "fill,center,left,right,top,bottom,top-left,top-right,bottom-left,bottom-right",
                         ALIGN_FILL));
        if (!finish(w)) return false;
    }
    return put_style(w, tag, a, n);
}

/* --------------------------------------------------------- parser events */

static bool on_start(void *user, const char *name, const mui_xml_attr_t *attrs, uint8_t count)
{
    writer_t *w = (writer_t *)user;
    uint8_t tag = 255;
    if (w->collect) return fail(w, "no element can be inside <script> or <style>:", name);
    w->text_len = 0;
    if (!strcmp(name, "script")) {      /* `muis` is the only script language, and the bundle holds it compiled */
        const char *type = attr(attrs, count, "type");
        if (!type || strcmp(type, "muis")) return fail(w, "<script> needs type=\"muis\"", NULL);
        w->needs |= MUI_RT_NEED_SCRIPTS;
        if (!check_needs(w, "script")) return false;
        w->collect = 1;
    } else if (!strcmp(name, "style")) {
        w->collect = 2;
        w->sheet_len = 0;
    } else {
        for (uint8_t i = 0; i < MUI_RT_TAG_COUNT; i++)
            if (!strcmp(k_tags[i], name)) tag = i;
        for (size_t i = 0; i < g_own_count && tag == 255; i++)
            if (!strcmp(g_own[i].name, name) && g_own[i].id >= 128 && g_own[i].id < 255) tag = g_own[i].id;
        if (tag == 255) return fail(w, "unknown element", name);
        w->cur = name;
        if (g_profile.on) {
            if (tag < MUI_RT_TAG_COUNT && g_profile.tag_off[tag]) return fail_off(w, name, g_profile.tag_off[tag]);
            if (w->depth + 1 > g_profile.limit[L_DEPTH]) return fail_limit(w, name, "levels", w->depth + 1L, L_DEPTH);
            if (tag == MUI_RT_TAG_TAB && w->depth && w->stack[w->depth].tag == MUI_RT_TAG_TABVIEW &&
                ++w->stack[w->depth].tabs > g_profile.limit[L_TABS])
                return fail_limit(w, "tabview", "tabs", w->stack[w->depth].tabs, L_TABS);
        }
        if (!element(w, tag, attrs, count) || !check_needs(w, name)) return false;
        w->depth++;
        if (w->depth > w->deepest) w->deepest = w->depth;
        w->stack[w->depth].tag = tag;
        w->stack[w->depth].tabs = 0;
        w->stack[w->depth].has_text = tag == MUI_RT_TAG_LABEL || tag == MUI_RT_TAG_BUTTON ||
                                      (tag >= MUI_RT_TAG_COUNT && own_tag(tag)->content);
    }
    return true;
}

static bool on_end(void *user, const char *name)
{
    writer_t *w = (writer_t *)user;
    (void)name;
    if (w->collect) {
        bool ok = true;
        if (w->collect == 2 && w->sheet) {
            w->sheet[w->sheet_len] = 0;
            ok = read_sheet(w, w->sheet);
        }
        w->collect = 0;
        return ok;
    }
    if (w->stack[w->depth].has_text && w->text_len) {
        w->cur = tag_name(w->stack[w->depth].tag);
        if (w->text[w->text_len - 1] == ' ') w->text_len--;
        w->text[w->text_len] = 0;
        begin(w, OP_TEXT);
        put_str(w, w->text);
        if (!finish(w)) return false;
    }
    w->text_len = 0;
    w->depth--;
    begin(w, OP_END);
    return finish(w);
}

static bool on_text(void *user, const char *text, uint16_t len)
{
    writer_t *w = (writer_t *)user;
    if (w->collect == 2) {
        char *grown = (char *)realloc(w->sheet, w->sheet_len + len + 1);
        if (!grown) return fail(w, "out of memory", NULL);
        w->sheet = grown;
        memcpy(w->sheet + w->sheet_len, text, len);
        w->sheet_len += len;
        return true;
    }
    if (w->collect || !w->depth || !w->stack[w->depth].has_text) return true;
    for (uint16_t i = 0; i < len; i++) {        /* runs of white space become one space, and the start loses it */
        char c = text[i];
        bool space = c == ' ' || c == '\t' || c == '\r' || c == '\n';
        if (space && (!w->text_len || w->text[w->text_len - 1] == ' ')) continue;
        if (w->text_len < TEXT_MAX) w->text[w->text_len++] = space ? ' ' : c;
    }
    return true;
}

bool mui_bundle_compile_screen(const char *text, size_t len, uint8_t **out, uint32_t *size, char error[96])
{
    static const mui_xml_handler_t handler = { on_start, on_end, on_text };
    writer_t *w = (writer_t *)calloc(1, sizeof *w);
    uint8_t head[16] = { 'M', 'U', 'V', '2', 2 };
    mui_xml_t x;
    *out = NULL;
    *size = 0;
    error[0] = 0;
    if (!w) {
        snprintf(error, 96, "out of memory");
        return false;
    }
    w->x = &x;
    mui_xml_init(&x, &handler, w);
    bool ok = append(w, head, sizeof head);
    if (ok) ok = mui_xml_feed(&x, text, len) && mui_xml_finish(&x);
    if (ok && !w->deepest) ok = fail(w, "the screen has no element", NULL);
    if (ok && w->size > 0x7FFFFFFFu) ok = fail(w, "the screen is too large", NULL);
    free(w->sheet);
    while (w->rules) { rule_t *next = w->rules->next; free(w->rules); w->rules = next; }
    if (!ok) {
        if (w->why) snprintf(error, 96, "%s", w->why);
        else snprintf(error, 96, "line %u: %s", (unsigned)x.line, mui_xml_error_text(x.error));
        free(w->data);
        free(w);
        return false;
    }
    const uint32_t total = (uint32_t)w->size;
    for (int i = 0; i < 3; i++) w->data[5 + i] = (uint8_t)(w->needs >> (8 * i));
    for (int i = 0; i < 4; i++) w->data[8 + i] = (uint8_t)(total >> (8 * i));
    w->data[12] = (uint8_t)w->longest;
    w->data[13] = (uint8_t)(w->longest >> 8);
    w->data[14] = w->deepest;
    *out = w->data;
    *size = total;
    free(w);
    return true;
}
