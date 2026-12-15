/* The MicroPython binding. It uses no MP_QSTR constants, because the embed
 * package only generates names for MicroPython's own sources. Names are
 * interned at run time with qstr_from_str() instead. */
#include <string.h>

#include "mgui/mg_rt_py.h"

#include "port/micropython_embed.h"
#include "py/compile.h"
#include "py/gc.h"
#include "py/mphal.h"
#include "py/nlr.h"
#include "py/objmodule.h"
#include "py/runtime.h"

#ifndef MG_RT_PY_HANDLES
#define MG_RT_PY_HANDLES 64         /* Widgets that Python can hold at one time. */
#endif
#ifndef MG_RT_PY_DOCS
#define MG_RT_PY_DOCS 4             /* Documents whose ids `mgui.find()` searches. */
#endif

/* ------------------------------------------------------------------ handles
 * Python never sees a pointer. It holds a small integer: the slot in this
 * table, and a count that changes when the slot is reused. */

static struct { mg_obj_t *obj; uint8_t gen; } g_handle[MG_RT_PY_HANDLES];
static uint8_t g_next;
static mg_rt_doc_t *g_docs[MG_RT_PY_DOCS];
static mp_obj_dict_t *g_module_globals;
static char g_error[160];

static mp_int_t handle_for(mg_obj_t *obj)
{
    for (int i = 0; i < MG_RT_PY_HANDLES; i++)
        if (g_handle[i].obj == obj) return i | (g_handle[i].gen << 8);
    int slot = g_next;
    g_next = (uint8_t)((g_next + 1) % MG_RT_PY_HANDLES);
    g_handle[slot].obj = obj;
    g_handle[slot].gen++;
    return slot | (g_handle[slot].gen << 8);
}

static mg_obj_t *object_for(mp_obj_t h)
{
    mp_int_t v = mp_obj_get_int(h);
    unsigned slot = (unsigned)v & 0xFF;
    if (slot >= MG_RT_PY_HANDLES || g_handle[slot].gen != (uint8_t)(v >> 8) || !g_handle[slot].obj)
        mp_raise_ValueError(MP_ERROR_TEXT("stale widget"));
    return g_handle[slot].obj;
}

/* ----------------------------------------------------------- the mgui module */

static mp_obj_t mod_find(mp_obj_t id_in)
{
    const char *id = mp_obj_str_get_str(id_in);
    for (int i = MG_RT_PY_DOCS - 1; i >= 0; i--) {
        mg_obj_t *o = g_docs[i] ? mg_rt_find(g_docs[i], id) : NULL;
        if (o) return mp_obj_new_int(handle_for(o));
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(mod_find_obj, mod_find);

static void unsupported(void) { mp_raise_ValueError(MP_ERROR_TEXT("not supported by this widget")); }

static mp_obj_t mod_get(mp_obj_t h, mp_obj_t name_in)
{
    mg_obj_t *o = object_for(h);
    const char *n = mp_obj_str_get_str(name_in);
    if (!strcmp(n, "x")) return mp_obj_new_int(o->rect.x);
    if (!strcmp(n, "y")) return mp_obj_new_int(o->rect.y);
    if (!strcmp(n, "w")) return mp_obj_new_int(o->rect.w);
    if (!strcmp(n, "h")) return mp_obj_new_int(o->rect.h);
    if (!strcmp(n, "hidden")) return mp_obj_new_bool((o->flags & MG_F_HIDDEN) != 0);
    if (!strcmp(n, "enabled")) return mp_obj_new_bool(!(o->flags & MG_F_DISABLED));
    if (!strcmp(n, "text")) {
        const char *t = NULL;
#if MG_USE_LABEL
        if (mg_is_label(o)) t = mg_label_text(o);
#endif
#if MG_USE_TEXTFIELD
        if (mg_is_textfield(o)) t = mg_textfield_text(o);
#endif
        if (!t) unsupported();
        return mp_obj_new_str(t, strlen(t));
    }
#if MG_USE_CHECKBOX
    if (!strcmp(n, "checked") && mg_is_checkbox(o)) return mp_obj_new_bool(mg_checkbox_checked(o));
#endif
#if MG_USE_TOGGLE
    if (!strcmp(n, "checked") && mg_is_toggle(o)) return mp_obj_new_bool(mg_toggle_on(o));
#endif
#if MG_USE_SLIDER
    if (!strcmp(n, "value") && mg_is_slider(o)) return mp_obj_new_int(mg_slider_value(o));
#endif
    unsupported();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(mod_get_obj, mod_get);

static mp_obj_t mod_set(mp_obj_t h, mp_obj_t name_in, mp_obj_t v)
{
    mg_obj_t *o = object_for(h);
    const char *n = mp_obj_str_get_str(name_in);
    if (!strcmp(n, "x")) mg_obj_set_pos(o, (int16_t)mp_obj_get_int(v), o->rect.y);
    else if (!strcmp(n, "y")) mg_obj_set_pos(o, o->rect.x, (int16_t)mp_obj_get_int(v));
    else if (!strcmp(n, "w")) mg_obj_set_size(o, (int16_t)mp_obj_get_int(v), o->rect.h);
    else if (!strcmp(n, "h")) mg_obj_set_size(o, o->rect.w, (int16_t)mp_obj_get_int(v));
    else if (!strcmp(n, "hidden")) mg_obj_set_hidden(o, mp_obj_is_true(v));
    else if (!strcmp(n, "enabled")) mg_obj_set_enabled(o, mp_obj_is_true(v));
#if MG_CFG_OPACITY
    else if (!strcmp(n, "opacity")) {
        mp_int_t a = mp_obj_get_int(v);
        mg_obj_set_opacity(o, (uint8_t)(a < 0 ? 0 : a > 255 ? 255 : a));
    }
#endif
    else if (!strcmp(n, "text")) {
        const char *t = mp_obj_str_get_str(v);
        bool done = false;
#if MG_USE_LABEL
        if (mg_is_label(o)) { mg_label_set_text(o, t); done = true; }
#endif
#if MG_USE_BUTTON
        if (mg_is_button(o)) { mg_button_set_text(o, t); done = true; }
#endif
#if MG_USE_TEXTFIELD
        if (mg_is_textfield(o)) { mg_textfield_set(o, t); done = true; }
#endif
        if (!done) unsupported();
    } else if (!strcmp(n, "checked")) {
        bool done = false;
#if MG_USE_CHECKBOX
        if (mg_is_checkbox(o)) { mg_checkbox_set(o, mp_obj_is_true(v)); done = true; }
#endif
#if MG_USE_TOGGLE
        if (mg_is_toggle(o)) { mg_toggle_set(o, mp_obj_is_true(v)); done = true; }
#endif
        if (!done) unsupported();
    } else if (!strcmp(n, "value")) {
        bool done = false;
#if MG_USE_SLIDER
        if (mg_is_slider(o)) { mg_slider_set(o, (int16_t)mp_obj_get_int(v)); done = true; }
#endif
#if MG_USE_PROGRESS
        if (mg_is_progress(o)) { mg_progress_set(o, (int16_t)mp_obj_get_int(v)); done = true; }
#endif
        if (!done) unsupported();
    } else {
        unsupported();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_3(mod_set_obj, mod_set);

/* The Python half of the module. A widget is a small object whose properties
 * call the two functions above. */
static const char k_prelude[] =
    "CLICK = 0\n"
    "CHANGE = 1\n"
    "SUBMIT = 2\n"
    "def _prop(n):\n"
    "    return property(lambda s: _get(s._h, n), lambda s, v: _set(s._h, n, v))\n"
    "class Widget:\n"
    "    def __init__(self, h):\n"
    "        self._h = h\n"
    "    text = _prop('text')\n"
    "    x = _prop('x')\n"
    "    y = _prop('y')\n"
    "    w = _prop('w')\n"
    "    h = _prop('h')\n"
    "    hidden = _prop('hidden')\n"
    "    enabled = _prop('enabled')\n"
    "    opacity = _prop('opacity')\n"
    "    checked = _prop('checked')\n"
    "    value = _prop('value')\n"
    "def find(i):\n"
    "    h = _find(i)\n"
    "    return None if h is None else Widget(h)\n";

/* --------------------------------------------------------------- running code */

static void capture(void *data, const char *str, size_t len)
{
    (void)data;
    size_t n = strlen(g_error);
    if (len > sizeof g_error - 1 - n) len = sizeof g_error - 1 - n;
    memcpy(g_error + n, str, len);
    g_error[n + len] = 0;
}
static const mp_print_t k_capture = { NULL, capture };

static void report(mp_obj_t exc)
{
    g_error[0] = 0;
    mp_obj_print_exception(&k_capture, exc);
    mp_obj_print_exception(&mp_plat_print, exc);
}

/* Compiles and runs source with the given global namespace */
static bool run_in(mp_obj_dict_t *globals, const char *source, const char *name)
{
    nlr_buf_t nlr;
    mp_obj_dict_t *saved_globals = mp_globals_get(), *saved_locals = mp_locals_get();
    bool ok = false;
    if (nlr_push(&nlr) == 0) {
        if (globals) { mp_globals_set(globals); mp_locals_set(globals); }
        mp_lexer_t *lex = mp_lexer_new_from_str_len(qstr_from_str(name), source, strlen(source), 0);
        mp_parse_tree_t tree = mp_parse(lex, MP_PARSE_FILE_INPUT);
        mp_obj_t fn = mp_compile(&tree, lex->source_name, true);
        mp_call_function_0(fn);
        nlr_pop();
        ok = true;
    } else {
        report((mp_obj_t)nlr.ret_val);
    }
    mp_globals_set(saved_globals);
    mp_locals_set(saved_locals);
    return ok;
}

bool mg_rt_py_exec(const char *source)
{
    g_error[0] = 0;
    return run_in(NULL, source, "<exec>");
}

const char *mg_rt_py_last_error(void) { return g_error; }

/* ----------------------------------------------------------- runtime hookups */

static bool engine_run(void *user, const char *type, const char *source, mg_rt_doc_t *doc)
{
    (void)user;
    if (strcmp(type, "micropython") && strcmp(type, "python") && strcmp(type, "text/python")) return true;
    int free_slot = -1;
    for (int i = 0; i < MG_RT_PY_DOCS; i++) {
        if (g_docs[i] == doc) { free_slot = i; break; }
        if (!g_docs[i] && free_slot < 0) free_slot = i;
    }
    if (free_slot < 0) { free_slot = 0; }                      /* the oldest slot gives way */
    g_docs[free_slot] = doc;
    g_error[0] = 0;
    return run_in(NULL, source, "<script>");
}

static void engine_unload(void *user, mg_rt_doc_t *doc)
{
    (void)user;
    for (int i = 0; i < MG_RT_PY_DOCS; i++)
        if (g_docs[i] == doc) g_docs[i] = NULL;
    /* Widgets from the document are gone, so no handle may use them again */
    memset(g_handle, 0, sizeof g_handle);
}

static const mg_rt_script_engine_t k_engine = { engine_run, engine_unload };

static void dispatch(mg_obj_t *obj, mg_event_t ev, const char *name, void *user)
{
    (void)user;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        mp_obj_t fn = mp_load_global(qstr_from_str(name));
        mp_obj_t cls = mp_obj_dict_get(MP_OBJ_FROM_PTR(g_module_globals), MP_OBJ_NEW_QSTR(qstr_from_str("Widget")));
        mp_obj_t widget = mp_call_function_1(cls, mp_obj_new_int(handle_for(obj)));
        mp_call_function_2(fn, widget, mp_obj_new_int((mp_int_t)ev));
        nlr_pop();
    } else {
        report((mp_obj_t)nlr.ret_val);
    }
}

bool mg_rt_py_init(void *heap, size_t heap_size, void *stack_top)
{
    memset(g_handle, 0, sizeof g_handle);
    memset(g_docs, 0, sizeof g_docs);
    g_error[0] = 0;
    mp_embed_init(heap, heap_size, stack_top);

    mp_obj_t module = mp_obj_new_module(qstr_from_str("mgui"));
    g_module_globals = mp_obj_module_get_globals(module);
    mp_obj_dict_store(MP_OBJ_FROM_PTR(g_module_globals), MP_OBJ_NEW_QSTR(qstr_from_str("_find")), MP_OBJ_FROM_PTR(&mod_find_obj));
    mp_obj_dict_store(MP_OBJ_FROM_PTR(g_module_globals), MP_OBJ_NEW_QSTR(qstr_from_str("_get")), MP_OBJ_FROM_PTR(&mod_get_obj));
    mp_obj_dict_store(MP_OBJ_FROM_PTR(g_module_globals), MP_OBJ_NEW_QSTR(qstr_from_str("_set")), MP_OBJ_FROM_PTR(&mod_set_obj));
    if (!run_in(g_module_globals, k_prelude, "<mgui>")) return false;

    mg_rt_set_script_engine(&k_engine, NULL);
    mg_rt_set_dispatch(dispatch, NULL);
    return true;
}

void mg_rt_py_deinit(void)
{
    mg_rt_set_script_engine(NULL, NULL);
    mg_rt_set_dispatch(NULL, NULL);
    mp_embed_deinit();
    g_module_globals = NULL;
}
