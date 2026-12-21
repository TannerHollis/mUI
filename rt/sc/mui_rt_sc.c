/* SPDX-License-Identifier: Apache-2.0 */
/* Joins the script VM to the runtime: handlers, elements, and screens. */
#include <string.h>

#include "mui_sc_bc.h"

#include "mui/mui_rt_sc.h"
#include "mui/mui_rt_assets.h"

#if MUI_RT_SCRIPTS && MUI_RT_HANDLERS && MUI_RT_IDS && MUI_RT_PAGES

/* In mui_rt_nav.c */
void mui_rt_nav_set_shown(void (*shown)(const char *name));

static mui_sc_vm_t g_vm;
static bool g_on;
static const mui_bundle_t *g_bundle;
static mui_asset_t g_image;
static uint8_t *g_code;              /* room for one screen's code, from storage */
static uint32_t g_code_size;
static bool g_dirty, g_binding;
static uint32_t g_runs;            /* `g_vm.runs` when the bindings last ran */

#define BIND_PASSES 4               /* Rounds of bindings in one tick, for one that reads what another writes. */

/* This file builds its few short texts itself, so that the firmware needs no
 * `printf()`. `add_text()` copies at most `max` bytes and returns the new end. */
static char *add_text(char *to, const char *text, size_t max)
{
    while (max-- && *text) *to++ = *text++;
    *to = 0;
    return to;
}

static char *add_number(char *to, uint32_t n)
{
    char digits[11], *d = digits + sizeof digits - 1;
    *d = 0;
    do *--d = (char)('0' + n % 10u); while ((n /= 10u) != 0);
    return add_text(to, d, sizeof digits);
}

static void report(const char *what, mui_sc_status_t status)
{
    char text[128], *p = add_text(text, what, 32);
    p = add_text(p, ": ", 2);
    p = add_text(p, mui_sc_status_text(status), 64);
    if (g_vm.fault_line) add_number(add_text(p, ", line ", 7), g_vm.fault_line);
    mui_rt_log(text);
}

#define SELF "~self"                /* names `g_target` when it has no `id` */
static mui_obj_t *g_target;          /* the object of the handler that runs */
static uint32_t g_millis;            /* what `millis()` returns */

/* Runs a handler. `obj` is the element that sent the event, or NULL. */
static bool run(const char *name, const mui_obj_t *obj)
{
    const char *signature = mui_sc_signature(&g_vm, name);
    mui_sc_status_t status = MUI_SC_E_NAME;
    mui_sc_value_t self;
    g_vm.fault_line = 0;
    if (signature && !strcmp(signature, "v")) {
        status = mui_sc_call(&g_vm, name, "v", NULL, NULL);
    } else if (signature && !strcmp(signature, "ve")) {
        const char *id = obj ? mui_rt_id(obj) : NULL;
        if (obj && !id) id = SELF;          /* an element with no `id` can still be `self` */
        if (id && mui_sc_element(&g_vm, id, &self)) status = mui_sc_call(&g_vm, name, "ve", &self, NULL);
    }
    if (status != MUI_SC_OK) report(name, status);
    return status == MUI_SC_OK;
}


static void dispatch(mui_obj_t *obj, mui_event_t event, const char *name, void *user)
{
    (void)event;
    (void)user;
    mui_obj_t *const before = g_target;     /* a handler's writes can raise another event */
    g_target = obj;
    run(name, obj);
    g_target = before;
}

static mui_obj_t *element(const char *id)
{
    if (!strcmp(id, SELF)) return g_target;
    mui_rt_doc_t *page = mui_rt_page();
    return page ? mui_rt_find(page, id) : mui_rt_find_any(id);
}

static bool get(const char *id, const char *property, int32_t *number, const char **text, void *user)
{
    (void)user;
    mui_obj_t *o = element(id);
#if MUI_RT_WATCH
    if (o && g_binding) mui_rt_watch(o);        /* a change of it runs the bindings again */
#endif
    mui_rt_prop_t type = o ? mui_rt_prop_get(o, property, number, text) : MUI_RT_PROP_NONE;
    return type == (strcmp(property, "text") ? MUI_RT_PROP_NUM : MUI_RT_PROP_STR);
}

static bool set(const char *id, const char *property, int32_t number, const char *text, void *user)
{
    (void)user;
    mui_obj_t *o = element(id);
    if (!o) return false;
    int32_t n = 0;
    const char *old = NULL;
    mui_rt_prop_t type = mui_rt_prop_get(o, property, &n, &old);
    /* a write that changes nothing redraws nothing, and ends a chain of bindings */
    if (text ? type == MUI_RT_PROP_STR && !strcmp(old, text) : type == MUI_RT_PROP_NUM && n == number) return true;
    g_dirty = true;
    return text ? mui_rt_prop_set_str(o, property, text) : mui_rt_prop_set_num(o, property, number);
}

/* The number in a copy's `id`, "#12", or 0 */
#if MUI_SC_TEMPLATES
static int32_t copy_number(const mui_obj_t *copy)
{
    const char *id = copy ? mui_rt_id(copy) : NULL;
    int32_t n = 0;
    if (id && id[0] == '#')
        for (const char *p = id + 1; *p >= '0' && *p <= '9' && n < 100000000; p++) n = n * 10 + (*p - '0');
    return n;
}
#endif

#if MUI_RT_HANDLERS && MUI_SC_ATTACH
static const mui_event_t handler_events[] = { MUI_EV_CLICKED, MUI_EV_CHANGED, MUI_EV_SUBMIT };
#endif

static bool sys(unsigned what, const int32_t *numbers, const char *const *texts, int32_t *result, void *user)
{
    (void)user;
    switch (what) {
#if MUI_RT_TIMERS
    case MUI_SC_SYS_AFTER:
    case MUI_SC_SYS_EVERY:
        if (numbers[0] >= 0) *result = mui_rt_timer_start((uint32_t)numbers[0], what == MUI_SC_SYS_EVERY, texts[0]);
        return true;
    case MUI_SC_SYS_CANCEL:
        *result = mui_rt_timer_cancel((int)numbers[0]);
        return true;
#endif
    case MUI_SC_SYS_NAVIGATE:
        *result = mui_rt_navigate(texts[0]);
        return true;
    case MUI_SC_SYS_BACK:
        *result = mui_rt_back();
        return true;
    case MUI_SC_SYS_FIND:
        *result = element(texts[0]) != NULL;
        return true;
    case MUI_SC_SYS_SOURCE: {
#if MUI_CFG_CLICK_UP
        const mui_obj_t *from = mui_event_source();
        const char *id = from ? mui_rt_id(from) : NULL;
        if (id && strlen(id) < MUI_SC_ID) {
            strcpy((char *)texts[0], id);
            *result = 1;
        }
#endif
        return true;
    }
#if MUI_SC_TEMPLATES
    case MUI_SC_SYS_ADD: {                  /* no parent: the current screen */
        mui_obj_t *into = NULL;
        if (*texts[0] && !(into = element(texts[0]))) return false;
        *result = copy_number(mui_rt_add(into, texts[1]));
        return true;
    }
    case MUI_SC_SYS_COPY:
        *result = copy_number(mui_rt_copy_of(g_target));
        return true;
#endif
    case MUI_SC_SYS_MILLIS:
        *result = (int32_t)g_millis;
        return true;
    case MUI_SC_SYS_STOP:
#if MUI_CFG_CLICK_UP
        mui_event_stop();
#endif
        return true;
    default:
        break;
    }
    mui_obj_t *o = element(texts[0]);
    if (!o) return false;
    switch (what) {
#if MUI_RT_HANDLERS && MUI_SC_ATTACH
    case MUI_SC_SYS_ON:
        *result = mui_rt_on(o, handler_events[numbers[0] % 3], texts[1]);
        return true;
    case MUI_SC_SYS_OFF:
        *result = mui_rt_on(o, handler_events[numbers[0] % 3], NULL);
        return true;
#endif
    case MUI_SC_SYS_GET: {
        int32_t n = 0;
        const char *text = NULL;
#if MUI_RT_WATCH
        if (g_binding) mui_rt_watch(o);
#endif
        *result = mui_rt_prop_get(o, texts[1], &n, &text) == MUI_RT_PROP_NUM ? n : 0;
        return true;
    }
    case MUI_SC_SYS_SET:
        *result = mui_rt_prop_set_num(o, texts[1], numbers[0]);
        if (*result) g_dirty = true;
        return true;
#if MUI_SC_LISTS
    case MUI_SC_SYS_ITEMS:
        *result = mui_rt_set_items(o, texts[1]);
        g_dirty = true;
        return true;
    case MUI_SC_SYS_POINT_SET:
    case MUI_SC_SYS_POINT: {                /* the chart's tag answers to these names */
        char point[24];
        if ((uint32_t)numbers[0] > 255 || numbers[1] < -1 || numbers[1] > 0xFFFF) return false;
        const bool write = what == MUI_SC_SYS_POINT_SET;
        int32_t value = write ? numbers[2] : 0;
        char *p = add_number(add_text(point, numbers[1] < 0 ? "+" : "#", 1), (uint32_t)numbers[0]);
        if (numbers[1] >= 0) add_number(add_text(p, ".", 1), (uint32_t)numbers[1]);
        if (!mui_rt_member(o, point, write, &value)) return false;
        *result = write ? 1 : value;
        return true;
    }
#endif
    case MUI_SC_SYS_FOCUS:
        mui_focus(o);
        *result = 1;
        return true;
    case MUI_SC_SYS_REMOVE:
        *result = mui_rt_remove_obj(o);
        return true;
    case MUI_SC_SYS_CLEAR:
        for (mui_obj_t *c = o->child, *next; c; c = next) {
            next = c->next;
            mui_rt_remove_obj(c);
        }
        *result = 1;
        return true;
#if MUI_CFG_ANIM
    case MUI_SC_SYS_ANIMATE:
        if (numbers[1] < 0 || numbers[1] > 65535) return false;
        static const char *const eases[] = MUI_SC_EASE_NAMES;
        *result = mui_rt_prop_animate(o, texts[1], numbers[0], (uint16_t)numbers[1],
                                      (uint32_t)numbers[2] < sizeof eases / sizeof eases[0] ? eases[numbers[2]] : NULL);
        return true;
#endif
    case MUI_SC_SYS_IS: {
        static const char *const names[] = MUI_SC_PROP_NAMES;
        int32_t n;
        const char *text;
        if ((uint32_t)numbers[0] >= sizeof names / sizeof names[0]) return false;
        *result = mui_rt_prop_get(o, names[numbers[0]], &n, &text) != MUI_RT_PROP_NONE;
        return true;
    }
    default:
        return false;               /* this firmware leaves it out */
    }
}

static void print(const char *text, void *user)
{
    (void)user;
    mui_rt_log(text);
}

/* Each screen's code is the entry "@<number>". Code that the CPU can't address
 * is copied into `g_code`. */
static const void *screen_code(unsigned screen, uint32_t size, void *user)
{
    (void)user;
    char name[16];                  /* "@" and any 32-bit number, so that GCC can prove that it fits */
    mui_asset_t a;
    uint32_t n;
    add_number(add_text(name, "@", 1), screen & 255u);
    if (!mui_bundle_find(g_bundle, name, MUI_BUNDLE_SCRIPT, &a, &n) || n != size) return NULL;
    if (a.mem) return a.mem;
    if (size > g_code_size) return NULL;
    mui_asset_read(&a, 0, g_code, size);
    return g_code;
}

#if MUI_SC_ASSETS
static int32_t asset_find(const char *name, void *user)
{
    (void)user;
    return mui_rt_asset(name);
}

static int32_t asset_size(int32_t handle, void *user)
{
    (void)user;
    mui_asset_t a;
    uint32_t size;
    return mui_rt_asset_at(handle, &a, &size) && size <= INT32_MAX ? (int32_t)size : -1;
}

static bool asset_read(int32_t handle, uint32_t offset, void *data, uint32_t len, void *user)
{
    (void)user;
    mui_asset_t a;
    uint32_t size;
    if (!mui_rt_asset_at(handle, &a, &size)) return false;
    mui_asset_read(&a, offset, data, len);
    return true;
}
#endif

/* The `<script>` of a screen is in the image already */
static void engine_unload(void *user, mui_rt_doc_t *doc) { (void)user; (void)doc; }
static bool engine_call(void *user, const char *function) { (void)user; return run(function, NULL); }

/* A page is about to load: leave the screen. The root's variables stay. */
static void engine_reset(void *user)
{
    (void)user;
    mui_sc_status_t status = mui_sc_enter(&g_vm, 0);     /* runs the page's `on_close` */
    if (status != MUI_SC_OK) report("on_close", status);
}

static void engine_tick(void *user, uint32_t ms)
{
    (void)user;
    g_millis += ms;
    if (g_vm.runs != g_runs) g_dirty = true;    /* a handler, a timer, or an event of the firmware ran */
    for (int pass = 0; g_dirty && pass < BIND_PASSES; pass++) {
        g_dirty = false;
        g_binding = true;
        g_vm.fault_line = 0;
        mui_sc_status_t status = mui_sc_bindings(&g_vm);
        g_binding = false;
        if (status != MUI_SC_OK) report("bind", status);
    }
    g_dirty = false;
    g_runs = g_vm.runs;
}

#if MUI_RT_WATCH
static void touch(mui_obj_t *o)
{
    (void)o;
    g_dirty = true;
}
#endif

static const mui_rt_script_engine_t k_engine = { engine_unload, engine_call, engine_reset, engine_tick };

static void shown(const char *name)
{
    g_vm.fault_line = 0;
    mui_sc_status_t status = mui_sc_enter(&g_vm, mui_bundle_screen(g_bundle, name));
    if (status != MUI_SC_OK) report(name, status);
}

/* The script feature's block, for a start with no memory of its own */
#if MUI_RT_MEM_SCRIPT
void *mui_rt_mem_take(size_t n);
void mui_rt_mem_give(void *p);
static uint8_t *g_taken;                /* the block taken from your allocator, or NULL */
static void script_release(void)
{
    mui_rt_mem_give(g_taken);
    g_taken = NULL;
}
#else
static uint64_t g_mui_script[(MUI_RT_MEM_SCRIPT_SIZE + 7u) / 8u];  /* the size tools report it apart */
static void script_release(void) {}
#endif

mui_sc_status_t mui_rt_sc_start(const mui_bundle_t *bundle, const mui_rt_sc_config_t *config)
{
    uint32_t size;
    mui_rt_sc_stop();
    if (!mui_bundle_find(bundle, "main", MUI_BUNDLE_SCRIPT, &g_image, &size)) return MUI_SC_E_NAME;

    mui_sc_hooks_t hooks;
    memset(&hooks, 0, sizeof hooks);
    hooks.load = config->load;
    hooks.save = config->save;
    hooks.user = config->user;
    hooks.step_limit = config->step_limit;
    hooks.print = print;
    hooks.get = get;
    hooks.set = set;
    hooks.sys = sys;
    hooks.screen = screen_code;
#if MUI_SC_ASSETS
    hooks.asset_find = asset_find;
    hooks.asset_size = asset_size;
    hooks.asset_read = asset_read;
    mui_rt_assets_bundle(bundle);
#endif

    g_code = NULL;
    g_code_size = 0;
    const uint8_t *image = g_image.mem;
    uint8_t *memory = (uint8_t *)config->memory;
    size_t left = config->memory_size;
    if (!memory) {                      /* the script feature's block */
        script_release();
#if MUI_RT_MEM_SCRIPT
        if (!left) left = MUI_RT_MEM_SCRIPT_SIZE;
        memory = g_taken = (uint8_t *)mui_rt_mem_take(left);
        if (!memory) return MUI_SC_E_MEMORY;
#else
        memory = (uint8_t *)g_mui_script;
        left = sizeof g_mui_script;
#endif
    }
    if (!image) {       /* external storage: copy the first part, and make room for one screen's code */
        uint8_t header[MUI_SC_HEADER_SIZE];
        if (size < sizeof header) return MUI_SC_E_IMAGE;
        mui_asset_read(&g_image, 0, header, sizeof header);
        uint32_t resident = mui_sc_resident_size(header);
        if (!resident || resident > size) return MUI_SC_E_IMAGE;
        size_t first = ((size_t)resident + 3u) & ~(size_t)3u;
        if (first > left) return MUI_SC_E_MEMORY;
        mui_asset_read(&g_image, 0, memory, resident);
        image = memory;
        memory += first;
        left -= first;
        g_code_size = mui_sc_code_buffer_size(image);
        size_t code = ((size_t)g_code_size + 3u) & ~(size_t)3u;
        if (code > left) return MUI_SC_E_MEMORY;
        g_code = memory;
        memory += code;
        left -= code;
    }

    mui_sc_status_t status = mui_sc_init(&g_vm, image, size, memory, left, config->boards, config->board_count, &hooks);
    if (status != MUI_SC_OK) return status;
    {   /* what the scripts use must be in this firmware: say which switch is off */
        unsigned have = 0;
#if MUI_SC_ARRAYS
        have |= MUI_SC_NEEDS_ARRAYS;
#endif
#if MUI_SC_STRINGS
        have |= MUI_SC_NEEDS_STRINGS;
#endif
#if MUI_SC_TEMPLATES
        have |= MUI_SC_NEEDS_TEMPLATES;
#endif
#if MUI_SC_ATTACH && MUI_RT_HANDLERS
        have |= MUI_SC_NEEDS_ATTACH;
#endif
#if MUI_SC_LISTS
        have |= MUI_SC_NEEDS_LISTS;
#endif
#if MUI_RT_TIMERS
        have |= MUI_SC_NEEDS_TIMERS;
#endif
#if MUI_CFG_ANIM
        have |= MUI_SC_NEEDS_ANIM;
#endif
#if MUI_SC_ASSETS
        have |= MUI_SC_NEEDS_ASSETS;
#endif
#if MUI_RT_WATCH
        have |= MUI_SC_NEEDS_WATCH;
#endif
#if MUI_CFG_EASING_EXTRA
        have |= MUI_SC_NEEDS_EASING;
#endif
        static const char *const names[] = MUI_SC_NEEDS_NAMES;
        const unsigned missing = MUI_SC_NEEDS_OF(image) & ~have & ~MUI_SC_NEEDS_FLOAT;
        for (unsigned bit = 1; missing && bit < MUI_SC_NEEDS_COUNT; bit++)
            if (missing >> bit & 1u) {
                char text[64], *p = add_text(text, "the scripts need ", 17);
                add_text(p, names[bit], 30);
                mui_rt_log(text);
                return MUI_SC_E_FEATURE;
            }
    }
    g_bundle = bundle;
    g_on = true;
    mui_rt_set_script_engine(&k_engine, NULL);
    mui_rt_set_dispatch(dispatch, NULL);
    mui_rt_nav_set_shown(shown);
#if MUI_RT_WATCH
    mui_rt_set_watch(touch);
#endif
    g_dirty = true;
    return MUI_SC_OK;
}

void mui_rt_sc_stop(void)
{
    script_release();                   /* also after a start that failed */
    if (!g_on) return;
    g_on = false;
    mui_rt_set_script_engine(NULL, NULL);
    mui_rt_set_dispatch(NULL, NULL);
#if MUI_RT_WATCH
    mui_rt_set_watch(NULL);
#endif
    mui_rt_nav_set_shown(NULL);
}

mui_sc_vm_t *mui_rt_sc_vm(void) { return g_on ? &g_vm : NULL; }

#else
#error "the muis engine needs MUI_RT_SCRIPTS, MUI_RT_HANDLERS, MUI_RT_IDS, and MUI_RT_PAGES"
#endif
