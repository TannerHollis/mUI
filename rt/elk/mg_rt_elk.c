/* The Elk binding. */
#include <stdio.h>
#include <string.h>

#include "elk.h"
#include "mgui/mg_rt_elk.h"

#if !MG_RT_SCRIPTS
#error "The Elk binding needs MG_RT_SCRIPTS."
#endif

#ifndef MG_RT_ELK_STR
#define MG_RT_ELK_STR 128           /* The longest string that a script can pass in. */
#endif

static struct js *g_js;
static char g_error[96];

static void remember(const char *msg)
{
    size_t n = strlen(msg);
    if (n >= sizeof g_error) n = sizeof g_error - 1;
    memcpy(g_error, msg, n);
    g_error[n] = 0;
}

/* Copies a JavaScript string into a buffer, and returns false if it doesn't fit */
static bool take(struct js *js, jsval_t v, char *out, size_t cap)
{
    size_t len = 0;
    const char *s = js_getstr(js, v, &len);
    if (!s || len >= cap) return false;
    memcpy(out, s, len);
    out[len] = 0;
    return true;
}

static mg_obj_t *widget(struct js *js, jsval_t idv, char *id, jsval_t *err)
{
    if (!take(js, idv, id, MG_RT_ELK_STR)) { *err = js_mkerr(js, "id too long"); return NULL; }
    mg_obj_t *o = mg_rt_find_any(id);
    if (!o) *err = js_mkerr(js, "no element '%s'", id);
    return o;
}

static jsval_t fn_get(struct js *js, jsval_t *args, int nargs)
{
    char id[MG_RT_ELK_STR], prop[24];
    jsval_t err = js_mkundef();
    int32_t num = 0;
    const char *str = NULL;
    if (!js_chkargs(args, nargs, "ss")) return js_mkerr(js, "get(id, property)");
    mg_obj_t *o = widget(js, args[0], id, &err);
    if (!o) return err;
    if (!take(js, args[1], prop, sizeof prop)) return js_mkerr(js, "bad property");
    switch (mg_rt_prop_get(o, prop, &num, &str)) {
    case MG_RT_PROP_NUM:
        if (!strcmp(prop, "hidden") || !strcmp(prop, "enabled") || !strcmp(prop, "checked"))
            return num ? js_mktrue() : js_mkfalse();
        return js_mknum((double)num);
    case MG_RT_PROP_STR: return js_mkstr(js, str, strlen(str));
    default: return js_mkerr(js, "'%s' isn't supported by this element", prop);
    }
}

static jsval_t fn_set(struct js *js, jsval_t *args, int nargs)
{
    char id[MG_RT_ELK_STR], prop[24], text[MG_RT_ELK_STR];
    jsval_t err = js_mkundef();
    bool ok;
    if (!js_chkargs(args, nargs, "ssj")) return js_mkerr(js, "set(id, property, value)");
    mg_obj_t *o = widget(js, args[0], id, &err);
    if (!o) return err;
    if (!take(js, args[1], prop, sizeof prop)) return js_mkerr(js, "bad property");
    switch (js_type(args[2])) {
    case JS_STR:
        if (!take(js, args[2], text, sizeof text)) return js_mkerr(js, "string too long");
        ok = mg_rt_prop_set_str(o, prop, text);
        break;
    case JS_NUM: ok = mg_rt_prop_set_num(o, prop, (int32_t)js_getnum(args[2])); break;
    case JS_TRUE: case JS_FALSE: ok = mg_rt_prop_set_num(o, prop, js_getbool(args[2])); break;
    default: return js_mkerr(js, "bad value");
    }
    return ok ? js_mkundef() : js_mkerr(js, "'%s' isn't supported by this element", prop);
}

/* str(value) turns a number into text, because Elk can't add a number to a string */
static jsval_t fn_str(struct js *js, jsval_t *args, int nargs)
{
    char buf[16];
    if (nargs != 1) return js_mkerr(js, "str(value)");
    switch (js_type(args[0])) {
    case JS_NUM: snprintf(buf, sizeof buf, "%d", (int)js_getnum(args[0])); break;
    case JS_TRUE: snprintf(buf, sizeof buf, "true"); break;
    case JS_FALSE: snprintf(buf, sizeof buf, "false"); break;
    case JS_STR: return args[0];
    default: return js_mkerr(js, "str() can't convert this value");
    }
    return js_mkstr(js, buf, strlen(buf));
}

#if MG_RT_TIMERS
/* after(ms, "handler") and every(ms, "handler") return a timer id */
static jsval_t start_timer(struct js *js, jsval_t *args, int nargs, bool repeat)
{
    char name[MG_RT_TIMER_NAME];
    if (!js_chkargs(args, nargs, "ds")) return js_mkerr(js, "after(ms, \"handler\")");
    if (!take(js, args[1], name, sizeof name)) return js_mkerr(js, "handler name too long");
    int id = mg_rt_timer_start((uint32_t)js_getnum(args[0]), repeat, name);
    return id ? js_mknum(id) : js_mkerr(js, "no free timer");
}
static jsval_t fn_after(struct js *js, jsval_t *args, int nargs) { return start_timer(js, args, nargs, false); }
static jsval_t fn_every(struct js *js, jsval_t *args, int nargs) { return start_timer(js, args, nargs, true); }

static jsval_t fn_cancel(struct js *js, jsval_t *args, int nargs)
{
    if (!js_chkargs(args, nargs, "d")) return js_mkerr(js, "cancel(timer)");
    return mg_rt_timer_cancel((int)js_getnum(args[0])) ? js_mktrue() : js_mkfalse();
}
#endif

#if MG_CFG_ANIM
/* animate(id, property, to, ms) or animate(id, property, to, ms, "ease") */
static jsval_t fn_animate(struct js *js, jsval_t *args, int nargs)
{
    char id[MG_RT_ELK_STR], prop[24], ease[16];
    jsval_t err = js_mkundef();
    bool has_ease = nargs == 5;
    if (!js_chkargs(args, nargs, has_ease ? "ssdds" : "ssdd")) return js_mkerr(js, "animate(id, property, to, ms, ease)");
    mg_obj_t *o = widget(js, args[0], id, &err);
    if (!o) return err;
    if (!take(js, args[1], prop, sizeof prop)) return js_mkerr(js, "bad property");
    if (has_ease && !take(js, args[4], ease, sizeof ease)) return js_mkerr(js, "bad easing");
    double ms = js_getnum(args[3]);
    if (ms < 0 || ms > 65535) return js_mkerr(js, "bad duration");
    return mg_rt_prop_animate(o, prop, (int32_t)js_getnum(args[2]), (uint16_t)ms, has_ease ? ease : NULL)
        ? js_mkundef() : js_mkerr(js, "can't animate '%s'", prop);
}
#endif

/* append(parentId, xml) adds elements, and remove(id) deletes one */
static jsval_t fn_append(struct js *js, jsval_t *args, int nargs)
{
    char parent[MG_RT_ELK_STR];
    size_t len = 0;
    mg_rt_error_t err;
    if (!js_chkargs(args, nargs, "ss") || !take(js, args[0], parent, sizeof parent))
        return js_mkerr(js, "append(parentId, xml)");
    const char *xml = js_getstr(js, args[1], &len);
    if (!mg_rt_append(parent, xml, len, &err)) return js_mkerr(js, "append failed: %s", mg_rt_error_text(&err));
    return js_mkundef();
}

static jsval_t fn_remove(struct js *js, jsval_t *args, int nargs)
{
    char id[MG_RT_ELK_STR];
    if (!js_chkargs(args, nargs, "s") || !take(js, args[0], id, sizeof id)) return js_mkerr(js, "remove(id)");
    return mg_rt_remove(id) ? js_mkundef() : js_mkerr(js, "no element '%s'", id);
}

#if MG_RT_PAGES
/* navigate("page") and back() change the page after the handler returns */
static jsval_t fn_navigate(struct js *js, jsval_t *args, int nargs)
{
    char name[MG_RT_PAGE_NAME];
    if (!js_chkargs(args, nargs, "s") || !take(js, args[0], name, sizeof name)) return js_mkerr(js, "navigate(page)");
    return mg_rt_navigate(name) ? js_mkundef() : js_mkerr(js, "can't go to '%s'", name);
}

static jsval_t fn_back(struct js *js, jsval_t *args, int nargs)
{
    (void)args;
    if (nargs) return js_mkerr(js, "back()");
    return mg_rt_back() ? js_mkundef() : js_mkerr(js, "no page to go back to");
}
#endif

/* call("name", arg) runs a function that the firmware registered, and returns its number */
static jsval_t fn_call(struct js *js, jsval_t *args, int nargs)
{
    char name[24], arg[MG_RT_ELK_STR];
    int32_t result = 0;
    if (nargs < 1 || nargs > 2 || !take(js, args[0], name, sizeof name)) return js_mkerr(js, "call(name, argument)");
    arg[0] = 0;
    if (nargs == 2) {
        if (js_type(args[1]) == JS_NUM) snprintf(arg, sizeof arg, "%d", (int)js_getnum(args[1]));
        else if (!take(js, args[1], arg, sizeof arg)) return js_mkerr(js, "bad argument");
    }
    if (!mg_rt_call_native(name, arg, &result)) return js_mkerr(js, "no function '%s'", name);
    return js_mknum((double)result);
}

/* log(text) sends text to the firmware's log */
static jsval_t fn_log(struct js *js, jsval_t *args, int nargs)
{
    char text[MG_RT_ELK_STR];
    if (nargs != 1) return js_mkerr(js, "log(text)");
    if (js_type(args[0]) == JS_NUM) snprintf(text, sizeof text, "%d", (int)js_getnum(args[0]));
    else if (!take(js, args[0], text, sizeof text)) return js_mkerr(js, "bad text");
    mg_rt_log(text);
    return js_mkundef();
}

/* Runs source, and returns false if it ends in an error */
static bool run(const char *source)
{
    if (!g_js) return false;
    jsval_t r = js_eval(g_js, source, strlen(source));
    if (js_type(r) == JS_ERR) {
        remember(js_str(g_js, r));
        mg_rt_log(g_error);
        return false;
    }
    return true;
}

bool mg_rt_elk_exec(const char *source)
{
    g_error[0] = 0;
    return run(source);
}

const char *mg_rt_elk_last_error(void) { return g_error; }

static bool engine_run(void *user, const char *type, const char *source, mg_rt_doc_t *doc)
{
    (void)user; (void)doc;
    if (strcmp(type, "javascript") && strcmp(type, "js") && strcmp(type, "text/javascript")) return true;
    g_error[0] = 0;
    return run(source);
}

static void engine_unload(void *user, mg_rt_doc_t *doc) { (void)user; (void)doc; }

static bool engine_call(void *user, const char *function)
{
    char call[MG_RT_ELK_STR];
    (void)user;
    if (snprintf(call, sizeof call, "%s();", function) >= (int)sizeof call) return false;
    return run(call);
}

static void engine_reset(void *user);

static const mg_rt_script_engine_t k_engine = { engine_run, engine_unload, engine_call, engine_reset };

static void dispatch(mg_obj_t *obj, mg_event_t ev, const char *name, void *user)
{
    char call[MG_RT_ELK_STR + 40];
    const char *id = mg_rt_id(obj);
    (void)user;
    if (!id) id = "";
    for (const char *p = id; *p; p++)
        if (*p == '"' || *p == '\\') return;                    /* it couldn't be quoted */
    if (snprintf(call, sizeof call, "%s(\"%s\",%d);", name, id, (int)ev) >= (int)sizeof call) return;
    g_error[0] = 0;
    run(call);
}

static void *g_memory;
static size_t g_memory_size;

/* Creates a fresh interpreter, with the functions that scripts can call */
static bool setup(void)
{
    g_js = js_create(g_memory, g_memory_size);
    if (!g_js) return false;
    jsval_t glob = js_glob(g_js);
    js_set(g_js, glob, "get", js_mkfun(fn_get));
    js_set(g_js, glob, "set", js_mkfun(fn_set));
    js_set(g_js, glob, "str", js_mkfun(fn_str));
    js_set(g_js, glob, "call", js_mkfun(fn_call));
    js_set(g_js, glob, "log", js_mkfun(fn_log));
    js_set(g_js, glob, "append", js_mkfun(fn_append));
    js_set(g_js, glob, "remove", js_mkfun(fn_remove));
#if MG_RT_PAGES
    js_set(g_js, glob, "navigate", js_mkfun(fn_navigate));
    js_set(g_js, glob, "back", js_mkfun(fn_back));
#endif
#if MG_RT_TIMERS
    js_set(g_js, glob, "after", js_mkfun(fn_after));
    js_set(g_js, glob, "every", js_mkfun(fn_every));
    js_set(g_js, glob, "cancel", js_mkfun(fn_cancel));
#endif
#if MG_CFG_ANIM
    js_set(g_js, glob, "animate", js_mkfun(fn_animate));
#endif
    js_set(g_js, glob, "CLICK", js_mknum(0));
    js_set(g_js, glob, "CHANGE", js_mknum(1));
    js_set(g_js, glob, "SUBMIT", js_mknum(2));
    return true;
}

static void engine_reset(void *user)
{
    (void)user;
    if (g_js) setup();
}

bool mg_rt_elk_init(void *memory, size_t size)
{
    g_error[0] = 0;
    g_memory = memory;
    g_memory_size = size;
    if (!setup()) return false;
    mg_rt_set_script_engine(&k_engine, NULL);
    mg_rt_set_dispatch(dispatch, NULL);
    return true;
}

void mg_rt_elk_deinit(void)
{
    mg_rt_set_script_engine(NULL, NULL);
    mg_rt_set_dispatch(NULL, NULL);
    g_js = NULL;
}
