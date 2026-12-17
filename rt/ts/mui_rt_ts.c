/* The TinyScript binding. */
#include <stdio.h>
#include <string.h>

#include "mui/mui_rt_ts.h"
#include "tinyscript.h"

#if !MUI_RT_SCRIPTS
#error "The TinyScript binding needs MUI_RT_SCRIPTS."
#endif
#if !MUI_RT_HANDLERS
#error "The TinyScript binding needs MUI_RT_HANDLERS, because it runs the handlers."
#endif
#if TS_BIND && !MUI_RT_WATCH
#error "Script bindings need MUI_RT_WATCH, because they follow the elements that they read."
#endif

#ifndef MUI_RT_TS_STORE
#define MUI_RT_TS_STORE 1           /* The `store` object. */
#endif
#ifndef MUI_RT_TS_BINDS
#define MUI_RT_TS_BINDS 8           /* Bindings that can be live at one time. */
#endif
#ifndef MUI_RT_TS_BIND_DEPS
#define MUI_RT_TS_BIND_DEPS 3       /* Elements that one binding's expression can read. */
#endif
#ifndef MUI_RT_TS_BIND_PASSES
#define MUI_RT_TS_BIND_PASSES 8     /* Rounds of bindings that one `mui_rt_tick()` runs before it drops the rest. */
#endif
#ifndef MUI_RT_TS_TEXT
#define MUI_RT_TS_TEXT 96           /* The longest text that `begin()` can collect. */
#endif

/* ------------------------------------------------------------------ elements
 * A script holds an element as its pointer. A script can change a number, so
 * every use first asks the core whether the pointer is an object in the live
 * tree. A stale handle to a deleted element is refused, unless a new element
 * has reused its memory. */

static Val handle_for(mui_obj_t *obj) { return (Val)obj; }

static mui_obj_t *object_for(Val h)
{
    return mui_obj_valid((const mui_obj_t *)h) ? (mui_obj_t *)h : NULL;
}

/* ------------------------------------------------------------- output and errors */

static char g_error[96];
static char g_line[96];                 /* what `print` wrote outside begin() */
static size_t g_line_len;
static char g_text[MUI_RT_TS_TEXT];     /* what `print` wrote after begin() */
static char g_read[MUI_RT_TS_TEXT];     /* the text that the last `element.text` read */
static size_t g_text_len;
static bool g_collect;                  /* is begin() active? */

/* TinyScript calls this for every character that `print` writes */
void outchar(int c)
{
    if (g_collect) {
        if (g_text_len < sizeof g_text - 1) g_text[g_text_len++] = (char)c;
        return;
    }
    if (c == '\n' || g_line_len == sizeof g_line - 1) {
        g_line[g_line_len] = 0;
        if (g_line_len) mui_rt_log(g_line);
        g_line_len = 0;
        if (c == '\n') return;
    }
    g_line[g_line_len++] = (char)c;
}

static const char *error_text(int code)
{
    switch (code) {
    case TS_ERR_NOMEM: return "out of memory";
    case TS_ERR_SYNTAX: return "syntax error";
    case TS_ERR_UNKNOWN_SYM: return "unknown name";
    case TS_ERR_BADARGS: return "wrong arguments";
    case TS_ERR_TOOMANYARGS: return "too many arguments";
    case TS_ERR_OUTOFBOUNDS: return "index out of bounds";
    case TS_ERR_STOPPED: return "stopped";
    case TS_ERR_MEMBER: return "no such element or member";
    default: return "error";
    }
}

/* The text of a value that is a string, or NULL. A builtin must check, because
 * a script can pass a number where a string belongs. */
static const char *str_of(Val v)
{
    const char *s = TinyScript_String(v);
    if (!s && (const char *)v == g_text) s = g_text;
    if (!s && (const char *)v == g_read) s = g_read;
    return s;
}

/* Writes a number or a string to a property. A number that goes to a text
 * property becomes its decimal text, so `count.text = n` works. */
#if TS_BIND
static void note_read(mui_obj_t *o);
static void touch(mui_obj_t *o);
static void touch_variables(void);
static void touch_all(void);
#define NOTE_READ(o) note_read(o)
#define TOUCH(o) touch(o)
#define TOUCH_VARIABLES() touch_variables()
#define TOUCH_ALL() touch_all()
#if MUI_CFG_ANIM
static void touch_animation(mui_obj_t *o);
#define TOUCH_ANIMATION(o) touch_animation(o)
#endif
#else
#define NOTE_READ(o) ((void)0)
#define TOUCH(o) ((void)0)
#define TOUCH_VARIABLES() ((void)0)
#define TOUCH_ALL() ((void)0)
#endif
#ifndef TOUCH_ANIMATION
#define TOUCH_ANIMATION(o) ((void)0)
#endif

static bool set_prop_raw(mui_obj_t *o, const char *name, Val v)
{
    char number[12];
    const char *text = str_of(v);
    if (text) return mui_rt_prop_set_str(o, name, text);
    if (mui_rt_prop_set_num(o, name, (int32_t)v)) return true;
    snprintf(number, sizeof number, "%d", (int)v);
    return mui_rt_prop_set_str(o, name, number);
}

/* Writes a member, and tells the bindings that read the element */
static bool set_prop(mui_obj_t *o, const char *name, Val v)
{
    bool ok = set_prop_raw(o, name, v);
    if (ok) TOUCH(o);
    return ok;
}

/* ------------------------------------------------------------------ functions */

static Val fail(const char *what)
{
    mui_rt_log(what);
    return 0;
}

static Val fn_get(Val h, Val prop, Val u2, Val u3)
{
    int32_t num = 0;
    const char *str = NULL, *name = str_of(prop);
    mui_obj_t *o = object_for(h);
    (void)u2; (void)u3;
    if (!o || !name || mui_rt_prop_get(o, name, &num, &str) != MUI_RT_PROP_NUM) return fail("get: no such element or property");
    NOTE_READ(o);
    return num;
}

static Val fn_set(Val h, Val prop, Val value, Val u3)
{
    mui_obj_t *o = object_for(h);
    const char *name = str_of(prop);
    (void)u3;
    if (!o || !name) return fail("set: no such element or property");
    return set_prop(o, name, value) ? 1 : fail("set: no such element or property");
}

static Val fn_find(Val id, Val u1, Val u2, Val u3)
{
    const char *name = str_of(id);
    mui_obj_t *o = name ? mui_rt_find_any(name) : NULL;
    (void)u1; (void)u2; (void)u3;
    return o ? handle_for(o) : 0;
}

static Val fn_begin(Val u0, Val u1, Val u2, Val u3)
{
    (void)u0; (void)u1; (void)u2; (void)u3;
    g_collect = true;
    g_text_len = 0;
    return 0;
}

static Val fn_text(Val u0, Val u1, Val u2, Val u3)
{
    (void)u0; (void)u1; (void)u2; (void)u3;
    g_collect = false;
    while (g_text_len && g_text[g_text_len - 1] == '\n') g_text_len--;     /* print ends a line */
    g_text[g_text_len] = 0;
    return (Val)g_text;
}

static Val fn_append(Val parent, Val xml, Val u2, Val u3)
{
    const char *id = str_of(parent), *text = str_of(xml);
    mui_rt_error_t err;
    (void)u2; (void)u3;
#if MUI_RT_XML
    if (!id || !text) return fail("append: needs an id and XML text");
    return mui_rt_append(id, text, strlen(text), &err) ? 1 : fail("append: the XML or the parent is wrong");
#else
    (void)id; (void)text; (void)err;
    return fail("append: this firmware has no XML parser");
#endif
}

static Val fn_remove(Val h, Val u1, Val u2, Val u3)
{
    mui_obj_t *o = object_for(h);
    (void)u1; (void)u2; (void)u3;
    Val ok = o ? mui_rt_remove_obj(o) : 0;
    TOUCH_ALL();
    return ok;
}

#if MUI_RT_PAGES
static Val fn_navigate(Val page, Val u1, Val u2, Val u3)
{
    const char *name = str_of(page);
    (void)u1; (void)u2; (void)u3;
    return name && mui_rt_navigate(name) ? 1 : fail("navigate: needs a page name");
}

static Val fn_back(Val u0, Val u1, Val u2, Val u3)
{
    (void)u0; (void)u1; (void)u2; (void)u3;
    return mui_rt_back();
}
#endif

#if MUI_CFG_ANIM
static Val fn_animate(Val h, Val prop, Val to, Val ms)
{
    mui_obj_t *o = object_for(h);
    const char *name = str_of(prop);
    if (!o || !name || ms < 0 || ms > 65535) return fail("animate: no such element or property");
    TOUCH_ANIMATION(o);
    return mui_rt_prop_animate(o, name, (int32_t)to, (uint16_t)ms, NULL);
}
#endif

#if MUI_RT_TIMERS
static Val start_timer(Val ms, Val handler, bool repeat)
{
    const char *name = str_of(handler);
    if (ms < 0 || !name) return fail("timer: needs a time and a function name");
    return mui_rt_timer_start((uint32_t)ms, repeat, name);
}
static Val fn_after(Val ms, Val fn, Val u2, Val u3) { (void)u2; (void)u3; return start_timer(ms, fn, false); }
static Val fn_every(Val ms, Val fn, Val u2, Val u3) { (void)u2; (void)u3; return start_timer(ms, fn, true); }
static Val fn_cancel(Val t, Val u1, Val u2, Val u3)
{
    (void)u1; (void)u2; (void)u3;
    return mui_rt_timer_cancel((int)t);
}
#endif

static Val fn_call(Val native, Val arg, Val u2, Val u3)
{
    char number[16];
    const char *name = str_of(native), *text = str_of(arg);
    int32_t result = 0;
    (void)u2; (void)u3;
    if (!text) {
        snprintf(number, sizeof number, "%d", (int)arg);
        text = number;
    }
    if (!name || !mui_rt_call_native(name, text, &result)) return fail("call: no such function");
    return result;
}

static Val fn_log(Val v, Val u1, Val u2, Val u3)
{
    char number[16];
    const char *text = str_of(v);
    (void)u1; (void)u2; (void)u3;
    if (!text) {
        snprintf(number, sizeof number, "%d", (int)v);
        text = number;
    }
    mui_rt_log(text);
    return 0;
}

/* ----------------------------------------------------------------------- templates
 * A template is a string with $1 to $9 where values go, and $$ for a dollar. */

#if TS_METHODS
static size_t expand(const char *tpl, const Val *a, int n, char *out)
{
    size_t len = 0;
    for (; *tpl; tpl++) {
        if (*tpl == '$' && tpl[1] == '$') {
            if (out) out[len] = '$';
            len++;
            tpl++;
        } else if (*tpl == '$' && tpl[1] >= '1' && tpl[1] <= '9') {
            int i = tpl[1] - '1';
            tpl++;
            if (i < n) {
                char number[12];
                const char *s = str_of(a[i]);
                size_t l;
                if (!s) { snprintf(number, sizeof number, "%d", (int)a[i]); s = number; }
                l = strlen(s);
                if (out) memcpy(out + len, s, l);
                len += l;
            }
        } else {
            if (out) out[len] = *tpl;
            len++;
        }
    }
    if (out) out[len] = 0;
    return len;
}

/* element.add(template, a, b, c): fills the template, and adds the result */
static bool add_fragment(mui_obj_t *o, const Val *a, int n)
{
    const char *tpl = n > 0 ? str_of(a[0]) : NULL;
    mui_rt_error_t err;
    size_t len;
    char *buf;
    bool ok;
    if (!tpl) return false;
    len = expand(tpl, a + 1, n - 1, NULL);
    buf = (char *)mui_malloc(len + 1);
    if (!buf) return false;
    expand(tpl, a + 1, n - 1, buf);
#if MUI_RT_XML
    ok = mui_rt_append_to(o, buf, len, &err);
#else
    (void)err;
    (void)o;
    ok = false;                 /* templates are XML text */
#endif
    mui_free(buf);
    return ok;
}
#endif

/* ----------------------------------------------------------------------- the store */

#if MUI_RT_TS_STORE
static const mui_rt_ts_store_t *g_store;
static char g_store_token;              /* its address is the value of the name `store` */

void mui_rt_ts_set_store(const mui_rt_ts_store_t *store) { g_store = store; }

#if TS_METHODS
/* store.get("key", default) */
static int store_call(const char *method, int n, const Val *a, Val *out)
{
    const char *key = n > 0 ? str_of(a[0]) : NULL;
    int32_t v;
    if (strcmp(method, "get") || n < 2 || !key) return TS_ERR_MEMBER;
#if TS_BIND
    TinyScript_var_reads++;
#endif
    *out = g_store->get(key, &v) ? v : a[1];
    return TS_ERR_OK;
}
#endif
#endif

/* ------------------------------------------------------------------------ bindings
 * `bind box.w = slider.value * 2` keeps the expression, and the engine
 * evaluates it again when something that it reads changes. While it evaluates,
 * the engine records the elements that the expression reads, and whether it
 * reads a variable. An element counts as changed when the user changes it (the
 * runtime calls `touch()` through `mui_rt_set_watch()`), when a script writes
 * one of its members, and when C code calls `mui_rt_changed()`. Every variable
 * counts as changed after a script runs. A changed element marks the bindings
 * that read it, and `engine_tick()` evaluates the marked ones in slot order,
 * again and again until nothing is marked, up to MUI_RT_TS_BIND_PASSES times.
 * Then it drops the bindings that are still marked. A number is written when it
 * changes. A string is written when it differs from the member's text. A
 * binding whose expression fails, or whose element is gone, is dropped. */

#if TS_BIND
typedef struct {
    mui_obj_t *dst;
    const char *member, *expr;
    Val last;
    mui_obj_t *dep[MUI_RT_TS_BIND_DEPS];   /* the elements that the expression reads */
    uint8_t ndep;
    bool primed, vars;                      /* vars: the expression reads a variable */
} bind_t;
static bind_t g_bind[MUI_RT_TS_BINDS];
static uint16_t g_pending;                  /* a bit for each binding that must run */
static uint16_t g_animating;                /* a bit for each binding that waits for an animation */
static bind_t *g_rec;                       /* the binding that is being evaluated */
static bool g_rec_full;

/* Remembers that the expression being evaluated reads an element */
static void note_read(mui_obj_t *o)
{
    if (!g_rec) return;
    for (uint8_t i = 0; i < g_rec->ndep; i++)
        if (g_rec->dep[i] == o) return;
    if (g_rec->ndep >= MUI_RT_TS_BIND_DEPS) { g_rec_full = true; return; }
    g_rec->dep[g_rec->ndep++] = o;
    mui_rt_watch(o);
}

static void bind_drop(bind_t *b, const char *why)
{
    b->dst = NULL;
    mui_rt_log(why);
}

/* Sets the bit of each binding that reads `o` in `mask` */
static void mark_readers(mui_obj_t *o, uint16_t *mask)
{
    for (int i = 0; i < MUI_RT_TS_BINDS; i++)
        for (uint8_t d = 0; g_bind[i].dst && d < g_bind[i].ndep; d++)
            if (g_bind[i].dep[d] == o) *mask |= (uint16_t)(1u << i);
}

/* An element changed, so the bindings that read it must run. NULL means that
 * anything may have changed. */
static void touch(mui_obj_t *o)
{
    if (o) mark_readers(o, &g_pending);
    else touch_all();
}

/* Script code ran, so a variable may have changed */
static void touch_variables(void)
{
    for (int i = 0; i < MUI_RT_TS_BINDS; i++)
        if (g_bind[i].dst && g_bind[i].vars) g_pending |= (uint16_t)(1u << i);
}

/* An element was removed, or C code changed something that the runtime can't see.
 * A binding whose element is gone is dropped at once. A deleted element stays in the
 * tree, marked dead, until the core sweeps it, so the check can't mistake a new
 * element at the same address for the old one. Then every binding runs again. */
static void touch_all(void)
{
    for (int i = 0; i < MUI_RT_TS_BINDS; i++) {
        bind_t *b = &g_bind[i];
        bool gone = b->dst && !mui_obj_valid(b->dst);
        for (uint8_t d = 0; b->dst && d < b->ndep; d++)
            if (!mui_obj_valid(b->dep[d])) gone = true;
        if (gone) bind_drop(b, "bind: dropped");
        else if (b->dst) g_pending |= (uint16_t)(1u << i);
    }
}

#if MUI_CFG_ANIM
/* A script animated an element: the bindings that read it run when it stops */
static void touch_animation(mui_obj_t *o) { mark_readers(o, &g_animating); }
#endif

static void bind_update(bind_t *b)
{
    Val v = 0;
    int32_t num;
    int rc, reads = TinyScript_var_reads;
    const char *text, *cur = NULL;
    mui_obj_t *o = object_for((Val)b->dst);
    if (!o) { bind_drop(b, "bind: dropped"); return; }
    b->ndep = 0;
    g_rec = b;
    g_rec_full = false;
    rc = TinyScript_Eval(b->expr, &v);
    g_rec = NULL;
    b->vars = TinyScript_var_reads != reads;
    if (rc != TS_ERR_OK) { bind_drop(b, "bind: dropped"); return; }
    if (g_rec_full) { bind_drop(b, "bind: too many sources"); return; }
    text = str_of(v);
    if (text) {
        if (mui_rt_prop_get(o, b->member, &num, &cur) != MUI_RT_PROP_STR || strcmp(cur, text))
            set_prop(o, b->member, v);
    } else if (!b->primed || v != b->last) {
        set_prop(o, b->member, v);
        b->last = v;
        b->primed = true;
    }
}

static int host_bind(Val v, const char *member, const char *expr)
{
    mui_obj_t *o = object_for(v);
    bind_t *slot = NULL;
    if (!o) return TS_ERR_MEMBER;
    for (int i = 0; i < MUI_RT_TS_BINDS; i++) {
        if (g_bind[i].dst == o && g_bind[i].member == member) { slot = &g_bind[i]; break; }   /* bind again */
        if (!g_bind[i].dst && !slot) slot = &g_bind[i];
    }
    if (!slot) return TS_ERR_NOMEM;
    memset(slot, 0, sizeof *slot);
    slot->dst = o;
    slot->member = member;
    slot->expr = expr;
    bind_update(slot);
    return slot->dst ? TS_ERR_OK : TS_ERR_MEMBER;
}

/* Runs the marked bindings. Called from `mui_rt_tick()`. */
static void engine_tick(void *user, uint32_t ms)
{
    (void)user; (void)ms;
#if MUI_CFG_ANIM
    for (int i = 0; g_animating && i < MUI_RT_TS_BINDS; i++) {
        bool busy = false;
        if (!(g_animating & (1u << i))) continue;
        for (uint8_t d = 0; d < g_bind[i].ndep; d++)
            if (mui_anim_running(g_bind[i].dep[d])) busy = true;
        if (!busy) { g_animating &= (uint16_t)~(1u << i); g_pending |= (uint16_t)(1u << i); }
    }
#endif
    for (int pass = 0; g_pending && pass < MUI_RT_TS_BIND_PASSES; pass++) {
        uint16_t run = g_pending;
        g_pending = 0;
        for (int i = 0; i < MUI_RT_TS_BINDS; i++)
            if ((run & (1u << i)) && g_bind[i].dst) bind_update(&g_bind[i]);
    }
    for (int i = 0; g_pending && i < MUI_RT_TS_BINDS; i++)
        if ((g_pending & (1u << i)) && g_bind[i].dst) bind_drop(&g_bind[i], "bind: loop dropped");
    g_pending = 0;
}
#endif

/* ------------------------------------------------------------------------ members
 * `title.text`, `box.w = 20`, and a bare id such as `title` come from here. */

static int host_resolve(const char *name, Val *out)
{
    mui_obj_t *o;
#if MUI_RT_TS_STORE
    if (g_store && !strcmp(name, "store")) { *out = (Val)&g_store_token; return 1; }
#endif
    o = mui_rt_find_any(name);
    if (o) *out = handle_for(o);
    return o != NULL;
}

static int host_get(Val v, const char *member, Val *out)
{
    int32_t num = 0;
    const char *str = NULL;
    mui_obj_t *o;
#if MUI_RT_TS_STORE
    if (v == (Val)&g_store_token) {
#if TS_BIND
        TinyScript_var_reads++;                                         /* the store counts as a variable */
#endif
        *out = (g_store && g_store->get(member, &num)) ? num : 0;       /* a key that isn't there is 0 */
        return g_store ? TS_ERR_OK : TS_ERR_MEMBER;
    }
#endif
    o = object_for(v);
    if (!o) return TS_ERR_MEMBER;
    NOTE_READ(o);
    switch (mui_rt_prop_get(o, member, &num, &str)) {
    case MUI_RT_PROP_NUM: *out = num; return TS_ERR_OK;
    case MUI_RT_PROP_STR:
        snprintf(g_read, sizeof g_read, "%s", str);
        *out = (Val)g_read;
        return TS_ERR_OK;
    default: return TS_ERR_MEMBER;
    }
}

static int host_set(Val v, const char *member, Val value)
{
    mui_obj_t *o;
#if MUI_RT_TS_STORE
    if (v == (Val)&g_store_token) return (g_store && !str_of(value) && g_store->set(member, (int32_t)value)) ? TS_ERR_OK : TS_ERR_MEMBER;
#endif
    o = object_for(v);
    if (!o) return TS_ERR_MEMBER;
    return set_prop(o, member, value) ? TS_ERR_OK : TS_ERR_MEMBER;
}

#if TS_METHODS
static int host_call(Val v, const char *m, int n, const Val *a, Val *out)
{
    mui_obj_t *o;
    *out = 0;
#if MUI_RT_TS_STORE
    if (v == (Val)&g_store_token) return g_store ? store_call(m, n, a, out) : TS_ERR_MEMBER;
#endif
    o = object_for(v);
    if (!o) return TS_ERR_MEMBER;
    if (!strcmp(m, "show") || !strcmp(m, "hide")) {
        *out = mui_rt_prop_set_num(o, "hidden", m[0] == 'h');
        TOUCH(o);
    } else if (!strcmp(m, "enable") || !strcmp(m, "disable")) {
        *out = mui_rt_prop_set_num(o, "enabled", m[0] == 'e');
        TOUCH(o);
    } else if (!strcmp(m, "remove")) {
        *out = mui_rt_remove_obj(o);
        TOUCH_ALL();
    } else if (!strcmp(m, "clear")) {
        for (mui_obj_t *c = o->child, *next; c; c = next) {
            next = c->next;
            mui_rt_remove_obj(c);
        }
        TOUCH_ALL();
    } else if (!strcmp(m, "add")) {
        *out = add_fragment(o, a, n);
    } else if (!strcmp(m, "animate")) {
#if MUI_CFG_ANIM
        const char *prop = n >= 3 ? str_of(a[0]) : NULL;
        if (!prop || a[2] < 0 || a[2] > 65535) return TS_ERR_MEMBER;
        TOUCH_ANIMATION(o);
        *out = mui_rt_prop_animate(o, prop, (int32_t)a[1], (uint16_t)a[2], n > 3 ? str_of(a[3]) : NULL);
#else
        return TS_ERR_MEMBER;
#endif
    } else {
        return TS_ERR_MEMBER;
    }
    return TS_ERR_OK;
}
#endif

/* --------------------------------------------------------------- the interpreter */

typedef struct src_blk {
    struct src_blk *next;
#if TS_ON
    unsigned on;                        /* the number of an `on` handler's function, plus 1, or 0 */
    bool defined;                       /* has the function of an `on` handler been defined? */
#endif
    char text[1];
} src_blk_t;

static void *g_memory;
static size_t g_memory_size;
static bool g_ready;
static src_blk_t *g_sources;            /* Functions point into their script, so it must stay. */

static void free_sources(void)
{
    while (g_sources) { src_blk_t *n = g_sources->next; mui_free(g_sources); g_sources = n; }
}

static bool run_text(const char *text, int save_strings, int top_level)
{
    int rc = TinyScript_Run(text, save_strings, top_level);
    TOUCH_VARIABLES();
    if (rc == TS_ERR_OK) return true;
    snprintf(g_error, sizeof g_error, "%s", error_text(rc));
    mui_rt_log(g_error);
    return false;
}

#if TS_ON
static unsigned g_on_count;

/* on element.event { body }: keeps the body as the text of a function, and attaches
 * its name. The function is defined when the first event arrives (see
 * `define_on()`), because a function that a running function, an `if`, or a
 * `while` defines would disappear when that block ends. */
static int host_on(Val v, const char *event, const char *body, unsigned len)
{
    mui_obj_t *o = object_for(v);
    mui_event_t ev;
    char name[14];
    src_blk_t *blk;
    size_t head;
    if (!o) return TS_ERR_MEMBER;
    if (!strcmp(event, "click")) ev = MUI_EV_CLICKED;
    else if (!strcmp(event, "change")) ev = MUI_EV_CHANGED;
    else if (!strcmp(event, "submit")) ev = MUI_EV_SUBMIT;
    else return TS_ERR_MEMBER;
    blk = (src_blk_t *)mui_malloc(sizeof *blk + len + 48);
    if (!blk) return TS_ERR_NOMEM;
    blk->on = ++g_on_count;
    blk->defined = false;
    snprintf(name, sizeof name, "onh%u", blk->on - 1);
    head = (size_t)snprintf(blk->text, len + 48, "func %s(who, event) {", name);
    memcpy(blk->text + head, body, len);
    memcpy(blk->text + head + len, "}", 2);
    blk->next = g_sources;                      /* the function points into this text */
    g_sources = blk;
    return mui_rt_on(o, ev, name) ? TS_ERR_OK : TS_ERR_MEMBER;
}

/* Defines the function of an `on` handler the first time that it is needed. Returns
 * false if its text is wrong. */
static bool define_on(const char *name)
{
    unsigned n = 0;
    if (name[0] != 'o' || name[1] != 'n' || name[2] != 'h' || name[3] < '0' || name[3] > '9') return true;
    for (name += 3; *name >= '0' && *name <= '9'; name++) n = n * 10 + (unsigned)(*name - '0');
    for (src_blk_t *b = g_sources; b; b = b->next) {
        if (b->on != n + 1 || b->defined) continue;
        b->defined = true;
        return run_text(b->text, 1, 1);
    }
    return true;
}
#endif

static const TinyScript_Host k_host = {
    host_resolve, host_get, host_set,
#if TS_METHODS
    host_call,
#else
    NULL,
#endif
#if TS_BIND
    host_bind,
#else
    NULL,
#endif
#if TS_ON
    host_on,
#else
    NULL,
#endif
};

/* Starts a fresh interpreter with the functions and constants that scripts use */
static bool setup(void)
{
    static const struct { const char *name; int type; Val value; } defs[] = {
        { "get", CFUNC(2), (Val)fn_get }, { "set", CFUNC(3), (Val)fn_set },
        { "find", CFUNC(1), (Val)fn_find },
        { "begin", CFUNC(0), (Val)fn_begin }, { "text", CFUNC(0), (Val)fn_text },
        { "append", CFUNC(2), (Val)fn_append }, { "remove", CFUNC(1), (Val)fn_remove },
        { "call", CFUNC(2), (Val)fn_call }, { "log", CFUNC(1), (Val)fn_log },
#if MUI_RT_PAGES
        { "navigate", CFUNC(1), (Val)fn_navigate }, { "back", CFUNC(0), (Val)fn_back },
#endif
#if MUI_CFG_ANIM
        { "animate", CFUNC(4), (Val)fn_animate },
#endif
#if MUI_RT_TIMERS
        { "after", CFUNC(2), (Val)fn_after }, { "every", CFUNC(2), (Val)fn_every },
        { "cancel", CFUNC(1), (Val)fn_cancel },
#endif
        { "CLICK", INT, 0 }, { "CHANGE", INT, 1 }, { "SUBMIT", INT, 2 },
    };
    free_sources();
    g_collect = false;
    g_ready = TinyScript_Init(g_memory, (int)g_memory_size) == TS_ERR_OK;
#if TS_BIND
    memset(g_bind, 0, sizeof g_bind);
    g_pending = g_animating = 0;
#endif
#if TS_ON
    g_on_count = 0;
#endif
    TinyScript_SetHost(&k_host);
    for (size_t i = 0; g_ready && i < sizeof defs / sizeof defs[0]; i++)
        g_ready = TinyScript_Define(defs[i].name, defs[i].type, defs[i].value) == TS_ERR_OK;
    return g_ready;
}

bool mui_rt_ts_exec(const char *source)
{
    g_error[0] = 0;
    return g_ready && run_text(source, 1, 1);
}

const char *mui_rt_ts_last_error(void) { return g_error; }

static bool engine_run(void *user, const char *type, const char *source, mui_rt_doc_t *doc)
{
    (void)user;
    if (strcmp(type, "tinyscript") && strcmp(type, "ts")) return true;
    if (!g_ready) return false;
    /* A script keeps its text, because its functions point into it */
    size_t n = strlen(source);
    src_blk_t *blk = (src_blk_t *)mui_malloc(sizeof *blk + n);
    if (!blk) { snprintf(g_error, sizeof g_error, "out of memory"); return false; }
    memcpy(blk->text, source, n + 1);
#if TS_ON
    blk->on = 0;
    blk->defined = false;
#endif
    blk->next = g_sources;
    g_sources = blk;
    g_error[0] = 0;
    return run_text(blk->text, 1, 1);
}

static void engine_unload(void *user, mui_rt_doc_t *doc)
{
    (void)user; (void)doc;
}

static bool engine_call(void *user, const char *function)
{
    char call[48];
    (void)user;
    if (!g_ready || snprintf(call, sizeof call, "%s()", function) >= (int)sizeof call) return false;
    g_error[0] = 0;
    return run_text(call, 0, 0);
}

static void engine_reset(void *user)
{
    (void)user;
    if (g_ready) setup();
}

static const mui_rt_script_engine_t k_engine = {
    engine_run, engine_unload, engine_call, engine_reset,
#if TS_BIND
    engine_tick
#else
    NULL
#endif
};

static void dispatch(mui_obj_t *obj, mui_event_t ev, const char *name, void *user)
{
    char call[96];
    (void)user;
    if (!g_ready) return;
    if (snprintf(call, sizeof call, "%s(%lld,%d)", name, (long long)handle_for(obj), (int)ev) >= (int)sizeof call) return;
    g_error[0] = 0;
#if TS_ON
    if (!define_on(name)) return;
#endif
    run_text(call, 0, 0);
}

bool mui_rt_ts_init(void *memory, size_t size)
{
    g_error[0] = 0;
    g_memory = memory;
    g_memory_size = size;
    if (!setup()) return false;
    mui_rt_set_script_engine(&k_engine, NULL);
    mui_rt_set_dispatch(dispatch, NULL);
#if TS_BIND
    mui_rt_set_watch(touch);
#endif
    return true;
}

void mui_rt_ts_deinit(void)
{
    mui_rt_set_script_engine(NULL, NULL);
    mui_rt_set_dispatch(NULL, NULL);
    free_sources();
    g_ready = false;
}
