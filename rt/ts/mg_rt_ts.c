/* The TinyScript binding. */
#include <stdio.h>
#include <string.h>

#include "mgui/mg_rt_ts.h"
#include "tinyscript.h"

#if !MG_RT_SCRIPTS
#error "The TinyScript binding needs MG_RT_SCRIPTS."
#endif

#ifndef MG_RT_TS_HANDLES
#define MG_RT_TS_HANDLES 32         /* Elements that scripts can name at one time. */
#endif
#ifndef MG_RT_TS_TEXT
#define MG_RT_TS_TEXT 96            /* The longest text that `begin()` can collect. */
#endif

/* ------------------------------------------------------------------ handles
 * A script holds an integer: a slot in this table, and a count that changes when
 * the slot is reused, so an old handle can't reach a new element. */

static struct { mg_obj_t *obj; uint8_t gen; } g_handle[MG_RT_TS_HANDLES];
static uint8_t g_next;

static Val handle_for(mg_obj_t *obj)
{
    for (int i = 0; i < MG_RT_TS_HANDLES; i++)
        if (g_handle[i].obj == obj) return (Val)(i | (g_handle[i].gen << 8)) + 1;
    int slot = g_next;
    g_next = (uint8_t)((g_next + 1) % MG_RT_TS_HANDLES);
    g_handle[slot].obj = obj;
    g_handle[slot].gen++;
    return (Val)(slot | (g_handle[slot].gen << 8)) + 1;      /* 0 is never a handle */
}

static mg_obj_t *object_for(Val h)
{
    h -= 1;
    unsigned slot = (unsigned)h & 0xFF;
    if (h < 0 || slot >= MG_RT_TS_HANDLES || g_handle[slot].gen != (uint8_t)(h >> 8)) return NULL;
    return g_handle[slot].obj;
}

/* ------------------------------------------------------------- output and errors */

static char g_error[96];
static char g_line[96];                 /* what `print` wrote outside begin() */
static size_t g_line_len;
static char g_text[MG_RT_TS_TEXT];      /* what `print` wrote after begin() */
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
        if (g_line_len) mg_rt_log(g_line);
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
    default: return "error";
    }
}

/* The text of a value that is a string, or NULL. A builtin must check, because
 * a script can pass a number where a string belongs. */
static const char *str_of(Val v)
{
    const char *s = TinyScript_String(v);
    if (!s && (const char *)v == g_text) s = g_text;
    return s;
}

/* ------------------------------------------------------------------ functions */

static Val fail(const char *what)
{
    mg_rt_log(what);
    return 0;
}

static Val fn_get(Val h, Val prop, Val u2, Val u3)
{
    int32_t num = 0;
    const char *str = NULL, *name = str_of(prop);
    mg_obj_t *o = object_for(h);
    (void)u2; (void)u3;
    if (!o || !name || mg_rt_prop_get(o, name, &num, &str) != MG_RT_PROP_NUM) return fail("get: no such element or property");
    return num;
}

static Val fn_set(Val h, Val prop, Val value, Val u3)
{
    mg_obj_t *o = object_for(h);
    const char *name = str_of(prop), *text = str_of(value);
    bool ok;
    (void)u3;
    if (!o || !name) return fail("set: no such element or property");
    ok = text ? mg_rt_prop_set_str(o, name, text) : mg_rt_prop_set_num(o, name, (int32_t)value);
    return ok ? 1 : fail("set: no such element or property");
}

static Val fn_find(Val id, Val u1, Val u2, Val u3)
{
    const char *name = str_of(id);
    mg_obj_t *o = name ? mg_rt_find_any(name) : NULL;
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
    mg_rt_error_t err;
    (void)u2; (void)u3;
    if (!id || !text) return fail("append: needs an id and XML text");
    return mg_rt_append(id, text, strlen(text), &err) ? 1 : fail("append: the XML or the parent is wrong");
}

static Val fn_remove(Val h, Val u1, Val u2, Val u3)
{
    mg_obj_t *o = object_for(h);
    const char *id = o ? mg_rt_id(o) : NULL;
    (void)u1; (void)u2; (void)u3;
    if (!o) return 0;
    if (id) return mg_rt_remove(id);
    mg_obj_delete(o);                       /* an element with no id can't be found by name */
    return 1;
}

#if MG_RT_PAGES
static Val fn_navigate(Val page, Val u1, Val u2, Val u3)
{
    const char *name = str_of(page);
    (void)u1; (void)u2; (void)u3;
    return name && mg_rt_navigate(name) ? 1 : fail("navigate: needs a page name");
}

static Val fn_back(Val u0, Val u1, Val u2, Val u3)
{
    (void)u0; (void)u1; (void)u2; (void)u3;
    return mg_rt_back();
}
#endif

#if MG_CFG_ANIM
static Val fn_animate(Val h, Val prop, Val to, Val ms)
{
    mg_obj_t *o = object_for(h);
    const char *name = str_of(prop);
    if (!o || !name || ms < 0 || ms > 65535) return fail("animate: no such element or property");
    return mg_rt_prop_animate(o, name, (int32_t)to, (uint16_t)ms, NULL);
}
#endif

#if MG_RT_TIMERS
static Val start_timer(Val ms, Val handler, bool repeat)
{
    const char *name = str_of(handler);
    if (ms < 0 || !name) return fail("timer: needs a time and a function name");
    return mg_rt_timer_start((uint32_t)ms, repeat, name);
}
static Val fn_after(Val ms, Val fn, Val u2, Val u3) { (void)u2; (void)u3; return start_timer(ms, fn, false); }
static Val fn_every(Val ms, Val fn, Val u2, Val u3) { (void)u2; (void)u3; return start_timer(ms, fn, true); }
static Val fn_cancel(Val t, Val u1, Val u2, Val u3)
{
    (void)u1; (void)u2; (void)u3;
    return mg_rt_timer_cancel((int)t);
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
    if (!name || !mg_rt_call_native(name, text, &result)) return fail("call: no such function");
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
    mg_rt_log(text);
    return 0;
}

/* --------------------------------------------------------------- the interpreter */

typedef struct src_blk { struct src_blk *next; char text[1]; } src_blk_t;

static void *g_memory;
static size_t g_memory_size;
static bool g_ready;
static src_blk_t *g_sources;            /* Functions point into their script, so it must stay. */

static void free_sources(void)
{
    while (g_sources) { src_blk_t *n = g_sources->next; mg_free(g_sources); g_sources = n; }
}

static bool run_text(const char *text, int save_strings, int top_level)
{
    int rc = TinyScript_Run(text, save_strings, top_level);
    if (rc == TS_ERR_OK) return true;
    snprintf(g_error, sizeof g_error, "%s", error_text(rc));
    mg_rt_log(g_error);
    return false;
}

/* Starts a fresh interpreter with the functions and constants that scripts use */
static bool setup(void)
{
    static const struct { const char *name; int type; Val value; } defs[] = {
        { "get", CFUNC(2), (Val)fn_get }, { "set", CFUNC(3), (Val)fn_set },
        { "find", CFUNC(1), (Val)fn_find },
        { "begin", CFUNC(0), (Val)fn_begin }, { "text", CFUNC(0), (Val)fn_text },
        { "append", CFUNC(2), (Val)fn_append }, { "remove", CFUNC(1), (Val)fn_remove },
        { "call", CFUNC(2), (Val)fn_call }, { "log", CFUNC(1), (Val)fn_log },
#if MG_RT_PAGES
        { "navigate", CFUNC(1), (Val)fn_navigate }, { "back", CFUNC(0), (Val)fn_back },
#endif
#if MG_CFG_ANIM
        { "animate", CFUNC(4), (Val)fn_animate },
#endif
#if MG_RT_TIMERS
        { "after", CFUNC(2), (Val)fn_after }, { "every", CFUNC(2), (Val)fn_every },
        { "cancel", CFUNC(1), (Val)fn_cancel },
#endif
        { "CLICK", INT, 0 }, { "CHANGE", INT, 1 }, { "SUBMIT", INT, 2 },
    };
    free_sources();
    g_collect = false;
    g_ready = TinyScript_Init(g_memory, (int)g_memory_size) == TS_ERR_OK;
    for (size_t i = 0; g_ready && i < sizeof defs / sizeof defs[0]; i++)
        g_ready = TinyScript_Define(defs[i].name, defs[i].type, defs[i].value) == TS_ERR_OK;
    return g_ready;
}

/* An id becomes a variable that holds the element's handle */
static void define_id(const char *id, mg_obj_t *obj, void *user)
{
    (void)user;
    if (TinyScript_Define(id, INT, handle_for(obj)) != TS_ERR_OK) mg_rt_log("too many elements for TinyScript");
}

bool mg_rt_ts_exec(const char *source)
{
    g_error[0] = 0;
    return g_ready && run_text(source, 1, 1);
}

const char *mg_rt_ts_last_error(void) { return g_error; }

static bool engine_run(void *user, const char *type, const char *source, mg_rt_doc_t *doc)
{
    (void)user;
    if (strcmp(type, "tinyscript") && strcmp(type, "ts")) return true;
    if (!g_ready) return false;
    /* A script keeps its text, because its functions point into it */
    size_t n = strlen(source);
    src_blk_t *blk = (src_blk_t *)mg_malloc(sizeof *blk + n);
    if (!blk) { snprintf(g_error, sizeof g_error, "out of memory"); return false; }
    memcpy(blk->text, source, n + 1);
    blk->next = g_sources;
    g_sources = blk;
    mg_rt_each_id(doc, define_id, NULL);
    g_error[0] = 0;
    return run_text(blk->text, 1, 1);
}

static void engine_unload(void *user, mg_rt_doc_t *doc)
{
    (void)user; (void)doc;
    memset(g_handle, 0, sizeof g_handle);       /* the elements are gone */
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
    memset(g_handle, 0, sizeof g_handle);
    if (g_ready) setup();
}

static const mg_rt_script_engine_t k_engine = { engine_run, engine_unload, engine_call, engine_reset };

static void dispatch(mg_obj_t *obj, mg_event_t ev, const char *name, void *user)
{
    char call[64];
    (void)user;
    if (!g_ready) return;
    if (snprintf(call, sizeof call, "%s(%d,%d)", name, (int)handle_for(obj), (int)ev) >= (int)sizeof call) return;
    g_error[0] = 0;
    run_text(call, 0, 0);
}

bool mg_rt_ts_init(void *memory, size_t size)
{
    g_error[0] = 0;
    g_memory = memory;
    g_memory_size = size;
    memset(g_handle, 0, sizeof g_handle);
    if (!setup()) return false;
    mg_rt_set_script_engine(&k_engine, NULL);
    mg_rt_set_dispatch(dispatch, NULL);
    return true;
}

void mg_rt_ts_deinit(void)
{
    mg_rt_set_script_engine(NULL, NULL);
    mg_rt_set_dispatch(NULL, NULL);
    free_sources();
    g_ready = false;
}
