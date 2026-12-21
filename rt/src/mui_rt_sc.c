/* SPDX-License-Identifier: Apache-2.0 */
/* Joins the script VM to the runtime: handlers, elements, and screens. */
#include <string.h>

#include "mui_sc_bc.h"
#include "mui_rt_internal.h"

#include "mui/mui_rt_sc.h"
#include "mui/mui_rt_assets.h"

#if MUI_USE_SCRIPTS && MUI_USE_PAGES

static mui_sc_vm_t g_vm;
/* One structure costs less code than separate variables. See `storage_state` in mui_asset.c. */
static struct script_state {
    bool on;
    bool dirty, binding;
    const mui_bundle_t *bundle;
    uint8_t *code;                  /* room for one screen's code, from storage */
    uint32_t code_size;
    uint32_t runs;                  /* `g_vm.runs` when the bindings last ran */
    mui_obj_t *target;              /* the object of the handler that runs */
    void *taken;                    /* the memory that the engine allocated, or NULL */
    mui_asset_t image;
} g_sc;

#define BIND_PASSES 4               /* Rounds of bindings in one tick, for one that reads what another writes. */

static char *add_number(char *to, uint32_t n)
{
    char digits[11], *d = digits + sizeof digits - 1;
    *d = 0;
    do *--d = (char)('0' + n % 10u); while ((n /= 10u) != 0);
    return mui_rt_add_text(to, d, sizeof digits);
}

static void report(const char *what, mui_sc_status_t status)
{
    char line[20];
    add_number(mui_rt_add_text(line, "line ", 5), g_vm.fault_line);
    mui_rt_log_about(what, mui_sc_status_text(status), g_vm.fault_line ? line : NULL);
}

#define SELF "~self"                /* names `g_sc.target` when it has no `id` */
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
    (void)user;
    if (!mui_sc_signature(&g_vm, name) && mui_rt_call_handler(obj, event, name)) return;     /* it is in C */
    mui_obj_t *const before = g_sc.target;     /* a handler's writes can raise another event */
    g_sc.target = obj;
    run(name, obj);
    g_sc.target = before;
}

static mui_obj_t *element(const char *id)
{
    if (!strcmp(id, SELF)) return g_sc.target;
    mui_rt_doc_t *page = mui_rt_page();
    return page ? mui_rt_find(page, id) : mui_rt_find_any(id);
}

static bool get(const char *id, const char *property, int32_t *number, const char **text, void *user)
{
    (void)user;
    mui_obj_t *o = element(id);
    if (o && g_sc.binding) mui_rt_watch(o);        /* a change of it runs the bindings again */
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
    g_sc.dirty = true;
    return text ? mui_rt_prop_set_str(o, property, text) : mui_rt_prop_set_num(o, property, number);
}

/* The number in a copy's `id`, "#12", or 0 */
#if MUI_USE_TEMPLATES
static int32_t copy_number(const mui_obj_t *copy)
{
    const char *id = copy ? mui_rt_id(copy) : NULL;
    int32_t n = 0;
    if (id && id[0] == '#')
        for (const char *p = id + 1; *p >= '0' && *p <= '9' && n < 100000000; p++) n = n * 10 + (*p - '0');
    return n;
}
#endif

static const mui_event_t handler_events[] = { MUI_EV_CLICKED, MUI_EV_CHANGED, MUI_EV_SUBMIT };

static bool sys(unsigned what, const int32_t *numbers, const char *const *texts, int32_t *result, void *user)
{
    (void)user;
    switch (what) {
#if MUI_USE_TIMERS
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
#if MUI_USE_TOUCH_EXTRAS
        const mui_obj_t *from = mui_event_source();
        const char *id = from ? mui_rt_id(from) : NULL;
        if (id && strlen(id) < MUI_MAX_SCRIPT_ID) {
            strcpy((char *)texts[0], id);
            *result = 1;
        }
#endif
        return true;
    }
#if MUI_USE_TEMPLATES
    case MUI_SC_SYS_ADD: {                  /* no parent: the current screen */
        mui_obj_t *into = NULL;
        if (*texts[0] && !(into = element(texts[0]))) return false;
        *result = copy_number(mui_rt_add(into, texts[1]));
        return true;
    }
    case MUI_SC_SYS_COPY:
        *result = copy_number(mui_rt_copy_of(g_sc.target));
        return true;
#endif
    case MUI_SC_SYS_MILLIS:
        *result = (int32_t)g_millis;
        return true;
    case MUI_SC_SYS_STOP:
#if MUI_USE_TOUCH_EXTRAS
        mui_event_stop();
#endif
        return true;
    default:
        break;
    }
    mui_obj_t *o = element(texts[0]);
    if (!o) return false;
    switch (what) {
    case MUI_SC_SYS_ON:
        *result = mui_rt_on(o, handler_events[numbers[0] % 3], texts[1]);
        return true;
    case MUI_SC_SYS_OFF:
        *result = mui_rt_on(o, handler_events[numbers[0] % 3], NULL);
        return true;
    case MUI_SC_SYS_GET: {
        int32_t n = 0;
        const char *text = NULL;
        if (g_sc.binding) mui_rt_watch(o);
        *result = mui_rt_prop_get(o, texts[1], &n, &text) == MUI_RT_PROP_NUM ? n : 0;
        return true;
    }
    case MUI_SC_SYS_SET:
        *result = mui_rt_prop_set_num(o, texts[1], numbers[0]);
        if (*result) g_sc.dirty = true;
        return true;
    case MUI_SC_SYS_ITEMS:
        *result = mui_rt_set_items(o, texts[1]);
        g_sc.dirty = true;
        return true;
    case MUI_SC_SYS_POINT_SET:
    case MUI_SC_SYS_POINT: {                /* the chart's tag answers to these names */
        char point[24];
        if ((uint32_t)numbers[0] > 255 || numbers[1] < -1 || numbers[1] > 0xFFFF) return false;
        const bool write = what == MUI_SC_SYS_POINT_SET;
        int32_t value = write ? numbers[2] : 0;
        char *p = add_number(mui_rt_add_text(point, numbers[1] < 0 ? "+" : "#", 1), (uint32_t)numbers[0]);
        if (numbers[1] >= 0) add_number(mui_rt_add_text(p, ".", 1), (uint32_t)numbers[1]);
        if (!mui_rt_member(o, point, write, &value)) return false;
        *result = write ? 1 : value;
        return true;
    }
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
#if MUI_USE_ANIM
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
 * is copied into `g_sc.code`. */
static const void *screen_code(unsigned screen, uint32_t size, void *user)
{
    (void)user;
    char name[16];                  /* "@" and any 32-bit number, so that GCC can prove that it fits */
    mui_asset_t a;
    uint32_t n;
    add_number(mui_rt_add_text(name, "@", 1), screen & 255u);
    if (!mui_bundle_find(g_sc.bundle, name, MUI_BUNDLE_SCRIPT, &a, &n) || n != size) return NULL;
    if (a.mem) return a.mem;
    if (size > g_sc.code_size) return NULL;
    mui_asset_read(&a, 0, g_sc.code, size);
    return g_sc.code;
}

#if MUI_USE_ASSETS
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
    if (g_vm.runs != g_sc.runs) g_sc.dirty = true;    /* a handler, a timer, or an event of the firmware ran */
    for (int pass = 0; g_sc.dirty && pass < BIND_PASSES; pass++) {
        g_sc.dirty = false;
        g_sc.binding = true;
        g_vm.fault_line = 0;
        mui_sc_status_t status = mui_sc_bindings(&g_vm);
        g_sc.binding = false;
        if (status != MUI_SC_OK) report("bind", status);
    }
    g_sc.dirty = false;
    g_sc.runs = g_vm.runs;
}

static void touch(mui_obj_t *o)
{
    (void)o;
    g_sc.dirty = true;
}

static void engine_stop(void *user) { (void)user; mui_rt_sc_stop(); }

static const mui_rt_script_engine_t k_engine = { engine_unload, engine_call, engine_reset, engine_tick, engine_stop };

static void shown(const char *name)
{
    g_vm.fault_line = 0;
    mui_sc_status_t status = mui_sc_enter(&g_vm, mui_bundle_screen(g_sc.bundle, name));
    if (status != MUI_SC_OK) report(name, status);
}

/* ------------------------------------------------------------------ memory */

#define UP4(n) (((n) + 3u) & ~3u)
#define MOST 0x0FFFFFFFu            /* no part of a right image is this large, and a sum of a few still fits */


static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* What an image needs: for the variables and the stack, and, in external storage, for
 * the first part of the image and for the code of one screen. False if it's damaged. */
typedef struct { uint32_t run, resident, code; } need_t;
static bool image_needs(const mui_asset_t *image, uint32_t size, uint32_t extra, need_t *n)
{
    uint8_t h[MUI_SC_HEADER_SIZE];
    memset(n, 0, sizeof *n);
    if (size < sizeof h) return false;
    mui_asset_read(image, 0, h, sizeof h);
    n->run = mui_sc_memory_size(h, extra);
    const uint32_t resident = mui_sc_resident_size(h);
    if (!n->run || n->run > MOST || !resident || resident > size || size > MOST) return false;
    if (image->mem) return true;
    n->resident = resident;
    uint32_t at = mui_sc_screens_offset(h);
    for (unsigned left = h[36] | ((unsigned)h[37] << 8); left; left--, at += MUI_SC_SCREEN) {
        uint8_t e[MUI_SC_SCREEN];
        if (at > resident || resident - at < sizeof e) return false;
        mui_asset_read(image, at, e, sizeof e);
        const uint32_t code = rd32(e + 8), literals = rd32(e + 12);
        if (code > MOST || literals > MOST) return false;
        if (code + literals > n->code) n->code = code + literals;
    }
    return true;
}

static uint32_t total(const need_t *n) { return UP4(n->run) + UP4(n->resident) + UP4(n->code); }

uint32_t mui_rt_sc_memory_size(const mui_bundle_t *bundle, uint32_t extra)
{
    mui_asset_t image;
    uint32_t size;
    need_t n;
    return mui_bundle_find(bundle, "main", MUI_BUNDLE_SCRIPT, &image, &size) && image_needs(&image, size, extra, &n) ? total(&n) : 0;
}

static void say_needs(uint32_t bytes)
{
    char number[24];
    mui_rt_add_text(add_number(number, bytes), " bytes", 6);
    mui_rt_log_about("the scripts need memory", number, NULL);
}

static mui_sc_status_t start(const mui_bundle_t *bundle, const mui_rt_sc_config_t *config);

mui_sc_status_t mui_rt_sc_start(const mui_bundle_t *bundle, const mui_rt_sc_config_t *config)
{
    mui_rt_sc_stop();
    const mui_sc_status_t status = start(bundle, config);
    if (status != MUI_SC_OK) {
        mui_free_as(MUI_MEM_SCRIPT, g_sc.taken);
        g_sc.taken = NULL;
    }
    return status;
}

static mui_sc_status_t start(const mui_bundle_t *bundle, const mui_rt_sc_config_t *config)
{
    uint32_t size;
    if (!mui_bundle_find(bundle, "main", MUI_BUNDLE_SCRIPT, &g_sc.image, &size)) return MUI_SC_E_NAME;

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
#if MUI_USE_ASSETS
    hooks.asset_find = asset_find;
    hooks.asset_size = asset_size;
    hooks.asset_read = asset_read;
    mui_rt_assets_bundle(bundle);
#endif

    g_sc.code = NULL;
    g_sc.code_size = 0;
    const uint8_t *image = g_sc.image.mem;
    need_t n;
    if (!image_needs(&g_sc.image, size, config->extra, &n)) return MUI_SC_E_IMAGE;
    uint8_t *memory = (uint8_t *)config->memory;
    size_t left = config->memory_size;
    if (memory) {
        const size_t skip = (size_t)(0u - (uintptr_t)memory) & 3u;
        left = left > skip ? left - skip : 0;
        memory += skip;
        if (left < total(&n)) say_needs(total(&n));     /* it can still be enough: a script may never go that deep */
    } else {
        left = total(&n);
        memory = (uint8_t *)(g_sc.taken = mui_malloc_as(MUI_MEM_SCRIPT, left));
        if (!memory) {
            say_needs(total(&n));
            return MUI_SC_E_MEMORY;
        }
    }
    if (!image) {       /* external storage: copy the first part, and make room for one screen's code */
        if (left < UP4(n.resident) + UP4(n.code)) return MUI_SC_E_MEMORY;
        mui_asset_read(&g_sc.image, 0, memory, n.resident);
        image = memory;
        g_sc.code = memory + UP4(n.resident);
        g_sc.code_size = n.code;
        memory = g_sc.code + UP4(n.code);
        left -= UP4(n.resident) + UP4(n.code);
    }

    mui_sc_status_t status = mui_sc_init(&g_vm, image, size, memory, left, config->boards, config->board_count, &hooks);
    if (status != MUI_SC_OK) return status;
    {   /* what the scripts use must be in this firmware: say which switch is off */
        unsigned have = 0;
        have |= MUI_SC_NEEDS_ARRAYS;
#if MUI_USE_STRINGS
        have |= MUI_SC_NEEDS_STRINGS;
#endif
#if MUI_USE_TEMPLATES
        have |= MUI_SC_NEEDS_TEMPLATES;
#endif
        have |= MUI_SC_NEEDS_ATTACH;
        have |= MUI_SC_NEEDS_LISTS;
#if MUI_USE_TIMERS
        have |= MUI_SC_NEEDS_TIMERS;
#endif
#if MUI_USE_ANIM
        have |= MUI_SC_NEEDS_ANIM;
#endif
#if MUI_USE_ASSETS
        have |= MUI_SC_NEEDS_ASSETS;
#endif
        have |= MUI_SC_NEEDS_WATCH;
#if MUI_USE_ANIM
        have |= MUI_SC_NEEDS_EASING;
#endif
        static const char *const names[] = MUI_SC_NEEDS_NAMES;
        const unsigned missing = MUI_SC_NEEDS_OF(image) & ~have & ~MUI_SC_NEEDS_FLOAT;
        for (unsigned bit = 1; missing && bit < MUI_SC_NEEDS_COUNT; bit++)
            if (missing >> bit & 1u) {
                mui_rt_log_about("the scripts need", names[bit], NULL);
                return MUI_SC_E_FEATURE;
            }
    }
    g_sc.bundle = bundle;
    g_sc.on = true;
    mui_rt_set_script_engine(&k_engine, NULL);
    mui_rt_set_dispatch(dispatch, NULL);
    mui_rt_nav_set_shown(shown);
    mui_rt_set_watch(touch);
    g_sc.dirty = true;
    return MUI_SC_OK;
}

void mui_rt_sc_stop(void)
{
    if (!g_sc.on) return;
    g_sc.on = false;
    mui_free_as(MUI_MEM_SCRIPT, g_sc.taken);
    g_sc.taken = NULL;
    mui_rt_set_script_engine(NULL, NULL);
    mui_rt_set_dispatch(NULL, NULL);
    mui_rt_set_watch(NULL);
    mui_rt_nav_set_shown(NULL);
}

mui_sc_vm_t *mui_rt_sc_vm(void) { return g_sc.on ? &g_vm : NULL; }

#endif
