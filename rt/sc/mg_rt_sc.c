/* Joins the script VM to the runtime: handlers, elements, and screens. */
#include <stdio.h>
#include <string.h>

#include "mgui/mg_rt_sc.h"

#if MG_RT_SCRIPTS && MG_RT_HANDLERS && MG_RT_IDS && MG_RT_PAGES

/* In mg_rt_nav.c */
void mg_rt_nav_set_shown(void (*shown)(const char *name));

static mg_sc_vm_t g_vm;
static bool g_on;
static const mg_bundle_t *g_bundle;
static mg_asset_t g_image;
static bool g_dirty, g_binding;
static uint32_t g_runs;            /* `g_vm.runs` when the bindings last ran */

#define BIND_PASSES 4               /* Rounds of bindings in one tick, for one that reads what another writes. */

static void report(const char *what, mg_sc_status_t status)
{
    char text[96];
    if (g_vm.fault_line)
        snprintf(text, sizeof text, "%.32s: %s, line %u", what, mg_sc_status_text(status), (unsigned)g_vm.fault_line);
    else
        snprintf(text, sizeof text, "%.32s: %s", what, mg_sc_status_text(status));
    mg_rt_log(text);
}

/* Runs a handler. `obj` is the element that sent the event, or NULL. */
static bool run(const char *name, const mg_obj_t *obj)
{
    const char *signature = mg_sc_signature(&g_vm, name);
    mg_sc_status_t status = MG_SC_E_NAME;
    mg_sc_value_t self;
    g_vm.fault_line = 0;
    if (signature && !strcmp(signature, "v")) {
        status = mg_sc_call(&g_vm, name, "v", NULL, NULL);
    } else if (signature && !strcmp(signature, "ve")) {
        const char *id = obj ? mg_rt_id(obj) : NULL;
        if (id && mg_sc_element(&g_vm, id, &self)) status = mg_sc_call(&g_vm, name, "ve", &self, NULL);
    }
    if (status != MG_SC_OK) report(name, status);
    return status == MG_SC_OK;
}

static void dispatch(mg_obj_t *obj, mg_event_t event, const char *name, void *user)
{
    (void)event;
    (void)user;
    run(name, obj);
}

static mg_obj_t *element(const char *id)
{
    mg_rt_doc_t *page = mg_rt_page();
    return page ? mg_rt_find(page, id) : mg_rt_find_any(id);
}

static bool get(const char *id, const char *property, int32_t *number, const char **text, void *user)
{
    (void)user;
    mg_obj_t *o = element(id);
#if MG_RT_WATCH
    if (o && g_binding) mg_rt_watch(o);         /* a change of it runs the bindings again */
#endif
    mg_rt_prop_t type = o ? mg_rt_prop_get(o, property, number, text) : MG_RT_PROP_NONE;
    return type == (strcmp(property, "text") ? MG_RT_PROP_NUM : MG_RT_PROP_STR);
}

static bool set(const char *id, const char *property, int32_t number, const char *text, void *user)
{
    (void)user;
    mg_obj_t *o = element(id);
    if (!o) return false;
    int32_t n = 0;
    const char *old = NULL;
    mg_rt_prop_t type = mg_rt_prop_get(o, property, &n, &old);
    /* a write that changes nothing redraws nothing, and ends a chain of bindings */
    if (text ? type == MG_RT_PROP_STR && !strcmp(old, text) : type == MG_RT_PROP_NUM && n == number) return true;
    g_dirty = true;
    return text ? mg_rt_prop_set_str(o, property, text) : mg_rt_prop_set_num(o, property, number);
}

static bool sys(unsigned what, const int32_t *numbers, const char *const *texts, int32_t *result, void *user)
{
    (void)user;
    switch (what) {
#if MG_RT_TIMERS
    case MG_SC_SYS_AFTER:
    case MG_SC_SYS_EVERY:
        if (numbers[0] >= 0) *result = mg_rt_timer_start((uint32_t)numbers[0], what == MG_SC_SYS_EVERY, texts[0]);
        return true;
    case MG_SC_SYS_CANCEL:
        *result = mg_rt_timer_cancel((int)numbers[0]);
        return true;
#endif
    case MG_SC_SYS_NAVIGATE:
        *result = mg_rt_navigate(texts[0]);
        return true;
    case MG_SC_SYS_BACK:
        *result = mg_rt_back();
        return true;
    case MG_SC_SYS_FIND:
        *result = element(texts[0]) != NULL;
        return true;
    default:
        break;
    }
    mg_obj_t *o = element(texts[0]);
    if (!o) return false;
    switch (what) {
    case MG_SC_SYS_REMOVE:
        *result = mg_rt_remove_obj(o);
        return true;
    case MG_SC_SYS_CLEAR:
        for (mg_obj_t *c = o->child, *next; c; c = next) {
            next = c->next;
            mg_rt_remove_obj(c);
        }
        *result = 1;
        return true;
#if MG_RT_XML
    case MG_SC_SYS_APPEND: {
        mg_rt_error_t error;
        *result = mg_rt_append_to(o, texts[1], strlen(texts[1]), &error);
        return true;
    }
#endif
#if MG_CFG_ANIM
    case MG_SC_SYS_ANIMATE:
        if (numbers[1] < 0 || numbers[1] > 65535) return false;
        *result = mg_rt_prop_animate(o, texts[1], numbers[0], (uint16_t)numbers[1], NULL);
        return true;
#endif
    case MG_SC_SYS_IS: {
        static const char *const names[] = { "x", "y", "w", "h", "hidden", "enabled", "opacity", "checked", "value",
                                             "selected", "text" };
        int32_t n;
        const char *text;
        if ((uint32_t)numbers[0] >= sizeof names / sizeof names[0]) return false;
        *result = mg_rt_prop_get(o, names[numbers[0]], &n, &text) != MG_RT_PROP_NONE;
        return true;
    }
    default:
        return false;               /* this firmware leaves it out */
    }
}

static void print(const char *text, void *user)
{
    (void)user;
    mg_rt_log(text);
}

static bool read_image(uint32_t offset, void *data, uint32_t size, void *user)
{
    (void)user;
    mg_asset_read(&g_image, offset, data, size);
    return true;
}

/* The `<script>` of a screen is in the image already */
static bool engine_run(void *user, const char *type, const char *source, mg_rt_doc_t *doc)
{
    (void)user;
    (void)source;
    (void)doc;
    return !strcmp(type, "mgs");
}

static void engine_unload(void *user, mg_rt_doc_t *doc) { (void)user; (void)doc; }
static bool engine_call(void *user, const char *function) { (void)user; return run(function, NULL); }

/* A page is about to load: leave the screen. The root's variables stay. */
static void engine_reset(void *user)
{
    (void)user;
    mg_sc_enter(&g_vm, 0);
}

static void engine_tick(void *user, uint32_t ms)
{
    (void)user;
    (void)ms;
    if (g_vm.runs != g_runs) g_dirty = true;    /* a handler, a timer, or an event of the firmware ran */
    for (int pass = 0; g_dirty && pass < BIND_PASSES; pass++) {
        g_dirty = false;
        g_binding = true;
        g_vm.fault_line = 0;
        mg_sc_status_t status = mg_sc_bindings(&g_vm);
        g_binding = false;
        if (status != MG_SC_OK) report("bind", status);
    }
    g_dirty = false;
    g_runs = g_vm.runs;
}

#if MG_RT_WATCH
static void touch(mg_obj_t *o)
{
    (void)o;
    g_dirty = true;
}
#endif

static const mg_rt_script_engine_t k_engine = { engine_run, engine_unload, engine_call, engine_reset, engine_tick };

static void shown(const char *name)
{
    g_vm.fault_line = 0;
    mg_sc_status_t status = mg_sc_enter(&g_vm, mg_bundle_screen(g_bundle, name));
    if (status != MG_SC_OK) report(name, status);
}

mg_sc_status_t mg_rt_sc_start(const mg_bundle_t *bundle, const mg_rt_sc_config_t *config)
{
    uint32_t size;
    mg_rt_sc_stop();
    if (!mg_bundle_find(bundle, "main", MG_BUNDLE_SCRIPT, &g_image, &size)) return MG_SC_E_NAME;

    mg_sc_hooks_t hooks;
    memset(&hooks, 0, sizeof hooks);
    hooks.load = config->load;
    hooks.save = config->save;
    hooks.user = config->user;
    hooks.step_limit = config->step_limit;
    hooks.print = print;
    hooks.get = get;
    hooks.set = set;
    hooks.sys = sys;

    const uint8_t *image = g_image.mem;
    uint8_t *memory = (uint8_t *)config->memory;
    size_t left = config->memory_size;
    if (!image) {       /* external storage: copy the first part, and make room for one screen's code */
        uint8_t header[MG_SC_HEADER_SIZE];
        if (size < sizeof header) return MG_SC_E_IMAGE;
        mg_asset_read(&g_image, 0, header, sizeof header);
        uint32_t resident = mg_sc_resident_size(header);
        if (!resident || resident > size) return MG_SC_E_IMAGE;
        size_t first = ((size_t)resident + 3u) & ~(size_t)3u;
        if (first > left) return MG_SC_E_MEMORY;
        mg_asset_read(&g_image, 0, memory, resident);
        image = memory;
        memory += first;
        left -= first;
        hooks.code_size = mg_sc_code_buffer_size(image);
        size_t code = ((size_t)hooks.code_size + 3u) & ~(size_t)3u;
        if (code > left) return MG_SC_E_MEMORY;
        hooks.code = memory;
        hooks.read = read_image;
        memory += code;
        left -= code;
    }

    mg_sc_status_t status = mg_sc_init(&g_vm, image, size, memory, left, config->boards, config->board_count, &hooks);
    if (status != MG_SC_OK) return status;
    g_bundle = bundle;
    g_on = true;
    mg_rt_set_script_engine(&k_engine, NULL);
    mg_rt_set_dispatch(dispatch, NULL);
    mg_rt_nav_set_shown(shown);
#if MG_RT_WATCH
    mg_rt_set_watch(touch);
#endif
    g_dirty = true;
    return MG_SC_OK;
}

void mg_rt_sc_stop(void)
{
    if (!g_on) return;
    g_on = false;
    mg_rt_set_script_engine(NULL, NULL);
    mg_rt_set_dispatch(NULL, NULL);
#if MG_RT_WATCH
    mg_rt_set_watch(NULL);
#endif
    mg_rt_nav_set_shown(NULL);
}

mg_sc_vm_t *mg_rt_sc_vm(void) { return g_on ? &g_vm : NULL; }

#endif
