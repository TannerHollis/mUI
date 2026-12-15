/* The Elk binding. */
#include <stdio.h>
#include <string.h>

#include "elk.h"
#include "mgui/mg_rt_elk.h"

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

/* Runs source, and returns false if it ends in an error */
static bool run(const char *source)
{
    if (!g_js) return false;
    jsval_t r = js_eval(g_js, source, strlen(source));
    if (js_type(r) == JS_ERR) {
        remember(js_str(g_js, r));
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

static const mg_rt_script_engine_t k_engine = { engine_run, engine_unload };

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

bool mg_rt_elk_init(void *memory, size_t size)
{
    g_error[0] = 0;
    g_js = js_create(memory, size);
    if (!g_js) return false;
    jsval_t glob = js_glob(g_js);
    js_set(g_js, glob, "get", js_mkfun(fn_get));
    js_set(g_js, glob, "set", js_mkfun(fn_set));
    js_set(g_js, glob, "str", js_mkfun(fn_str));
    js_set(g_js, glob, "CLICK", js_mknum(0));
    js_set(g_js, glob, "CHANGE", js_mknum(1));
    js_set(g_js, glob, "SUBMIT", js_mknum(2));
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
