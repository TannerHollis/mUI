/* SPDX-License-Identifier: Apache-2.0 */
/* Builds widgets from the operations of a compiled screen, and owns what a
 * document allocates. `rt/tools/mui_screen_write.c` writes the operations. */
#include <string.h>

#include "mui_rt_internal.h"
#include "mui/mui_rt_target.h"

/* ----------------------------------------------------------------- registry */

/* One structure costs less code than separate variables. See `storage_state` in mui_asset.c. */
static struct runtime_state {
    uint8_t ntags;
    const mui_rt_tag_t *const *tags;            /* the program's own */
    const mui_rt_source_t *source;
    mui_rt_resolve_t resolve;
    void *resolve_user;
#if MUI_USE_SCRIPTS
    const mui_rt_script_engine_t *engine;
    void *engine_user;
#endif
    mui_rt_doc_t *creating;                     /* the document whose tag is running `create` */
    mui_rt_doc_t *live;
    const char *missing;                        /* the font or image that a tag asked for and nobody has */
    mui_rt_handler_t dispatch;
    void *dispatch_user;
} g_rt;

void mui_rt_register(const mui_rt_tag_t *const *tags, uint8_t count) { g_rt.tags = tags; g_rt.ntags = tags ? count : 0; }
void mui_rt_set_source(const mui_rt_source_t *source) { g_rt.source = source; }

/* Every tag: the program's own first, then the built-in ones. NULL for one that is off. */
#define ALL_TAGS ((unsigned)g_rt.ntags + MUI_RT_TAG_COUNT)
static const mui_rt_tag_t *tag_at(unsigned i) { return i < g_rt.ntags ? g_rt.tags[i] : mui_rt_tags[i - g_rt.ntags]; }

bool mui_rt_member(mui_obj_t *o, const char *name, bool write, int32_t *value)
{
    for (unsigned i = 0; i < ALL_TAGS; i++) {
        const mui_rt_tag_t *t = tag_at(i);
        if (t && t->member && t->member(o, name, write, value)) return true;
    }
    return false;
}
void mui_rt_set_resolver(mui_rt_resolve_t resolve, void *user) { g_rt.resolve = resolve; g_rt.resolve_user = user; }
#if MUI_USE_SCRIPTS
void mui_rt_reset_scripts(void)
{
    if (g_rt.engine && g_rt.engine->reset) g_rt.engine->reset(g_rt.engine_user);
}

bool mui_rt_call_function(const char *name)
{
    return g_rt.engine && g_rt.engine->call && g_rt.engine->call(g_rt.engine_user, name);
}

void mui_rt_set_script_engine(const mui_rt_script_engine_t *engine, void *user)
{
    g_rt.engine = engine;
    g_rt.engine_user = user;
    if (engine) mui_rt_attach();
}
#endif

static const mui_rt_tag_t *find_tag(uint8_t id)
{
    for (unsigned i = 0; i < g_rt.ntags; i++)
        if (g_rt.tags[i] && g_rt.tags[i]->id == id) return g_rt.tags[i];
    return id < MUI_RT_TAG_COUNT ? mui_rt_tags[id] : NULL;
}

/* ---------------------------------------------------------------- arguments */

/* Reads the next bytes of an operation from storage into the window. Returns
 * false at the end of the operation. */
static bool refill(mui_rt_args_t *a)
{
    if (!a->asset || a->pos >= a->stop) return false;
    const uint32_t n = a->stop - a->pos < MUI_MAX_WINDOW ? a->stop - a->pos : MUI_MAX_WINDOW;
    mui_asset_read(a->asset, a->pos, a->window, n);
    a->window[n] = 0;
    a->pos += n;
    a->at = a->window;
    a->end = a->window + n;
    return true;
}

uint8_t mui_rt_u8(mui_rt_args_t *a)
{
    if (a->at >= a->end && !refill(a)) return 0;
    return *a->at++;
}

int16_t mui_rt_i16(mui_rt_args_t *a)
{
    uint8_t lo = mui_rt_u8(a);
    return (int16_t)(lo | (mui_rt_u8(a) << 8));
}

uint32_t mui_rt_u32(mui_rt_args_t *a)
{
    uint32_t lo = (uint16_t)mui_rt_i16(a);
    return lo | ((uint32_t)(uint16_t)mui_rt_i16(a) << 16);
}

const char *mui_rt_str(mui_rt_args_t *a)
{
    if (a->at >= a->end) refill(a);
    const char *s = (const char *)a->at;
    const uint8_t *zero = a->at < a->end ? (const uint8_t *)memchr(a->at, 0, (size_t)(a->end - a->at)) : NULL;
    if (!zero) {                        /* none left, or damaged: a string never crosses the window */
        a->at = a->end;
        return "";
    }
    a->at = zero + 1;
    return s;
}

void mui_rt_bytes(mui_rt_args_t *a, void *dst, uint32_t len)
{
    uint8_t *d = (uint8_t *)dst;
    uint32_t n = a->at < a->end ? (uint32_t)(a->end - a->at) : 0;
    if (n > len) n = len;
    memcpy(d, a->at, n);
    a->at += n;
    d += n;
    len -= n;
    n = a->asset && a->stop > a->pos ? a->stop - a->pos : 0;    /* the rest, straight from storage */
    if (n > len) n = len;
    if (n) mui_asset_read(a->asset, a->pos, d, n);
    a->pos += n;
    memset(d + n, 0, len - n);
}

/* ----------------------------------------------------------------- documents */

/* Copies at most `cap - 1` bytes and ends the string. Returns the length. */
static size_t copy_str(char *dst, const char *src, size_t cap)
{
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
    return n;
}

typedef struct blk { struct blk *next; } blk_t;
typedef struct id_blk { struct id_blk *next; mui_obj_t *obj; char id[1]; } id_blk_t;
typedef struct { blk_t b; const char *name[3]; char text[1]; } handler_blk_t;
typedef struct { blk_t b; mui_style_t style; } style_blk_t;
typedef struct own_blk { struct own_blk *next; mui_obj_t *obj; } own_blk_t;

/* The rows that `mui_rt_set_items()` gave a widget: pointers, then their text */
typedef struct items_blk { struct items_blk *next; mui_obj_t *obj; } items_blk_t;

/* A font or an image of the bundle: `mui_font_t` and `mui_image_t` both hold only
 * where their data is. It is among the document's `blocks`. */
typedef struct resource_blk { blk_t b; struct resource_blk *next; mui_asset_t asset; } resource_blk_t;

struct mui_rt_doc {
    mui_obj_t *root;
    own_blk_t *owned;       /* popups that the document opened, outside its tree */
    blk_t *blocks;          /* styles and handler records */
    items_blk_t *items;
    id_blk_t *ids;
    resource_blk_t *resources;
    struct mui_rt_doc *live_next;               /* the list of loaded documents */
};

static void *doc_alloc(mui_rt_doc_t *d, size_t size)
{
    blk_t *b = (blk_t *)mui_malloc(size);
    if (!b) return NULL;
    b->next = d->blocks;
    d->blocks = b;
    return b;
}

const void *mui_rt_keep_data(const void *data, size_t size)
{
    blk_t *b = g_rt.creating ? (blk_t *)doc_alloc(g_rt.creating, sizeof *b + size) : NULL;
    if (!b) return NULL;
    if (data) memcpy(b + 1, data, size);
    return b + 1;
}

const char *mui_rt_keep(const char *text)
{
    return text ? (const char *)mui_rt_keep_data(text, strlen(text) + 1) : NULL;
}

static char g_missing_name[sizeof ((mui_rt_error_t *)0)->tag];

const void *mui_rt_resolve(char kind, const char *name)
{
    typedef char same_layout[sizeof(mui_font_t) == sizeof(mui_asset_t) && sizeof(mui_image_t) == sizeof(mui_asset_t) ? 1 : -1];
    (void)sizeof(same_layout);
    if (!name) return NULL;
    const void *own = g_rt.resolve ? g_rt.resolve(kind, name, g_rt.resolve_user) : NULL;
    if (own) return own;
    mui_asset_t asset;
    uint32_t size;
    if (g_rt.creating && g_rt.source && g_rt.source->find(name, kind == 'f' ? MUI_BUNDLE_FONT : MUI_BUNDLE_IMAGE, &asset, &size)) {
        resource_blk_t *r = g_rt.creating->resources;
        while (r && (r->asset.mem != asset.mem || r->asset.addr != asset.addr)) r = r->next;
        if (r) return &r->asset;        /* one for each asset, however many elements use it */
        r = (resource_blk_t *)doc_alloc(g_rt.creating, sizeof *r);
        if (!r) return NULL;
        r->asset = asset;
        r->next = g_rt.creating->resources;
        g_rt.creating->resources = r;
        return &r->asset;
    }
    copy_str(g_missing_name, name, sizeof g_missing_name);
    g_rt.missing = g_missing_name;
    return NULL;
}

bool mui_rt_own(mui_obj_t *obj)
{
    if (!g_rt.creating || !obj) return false;
    own_blk_t *o = (own_blk_t *)mui_malloc(sizeof *o);
    if (!o) return false;
    o->obj = obj;
    o->next = g_rt.creating->owned;
    g_rt.creating->owned = o;
    return true;
}

mui_obj_t *mui_rt_root(const mui_rt_doc_t *doc) { return doc ? doc->root : NULL; }

mui_obj_t *mui_rt_find(const mui_rt_doc_t *doc, const char *id)
{
    if (!doc || !id) return NULL;
    for (const id_blk_t *e = doc->ids; e; e = e->next)
        if (!strcmp(e->id, id)) return mui_obj_valid(e->obj) ? e->obj : NULL;  /* a deleted element has no id */
    return NULL;
}

bool mui_rt_doc_live(const mui_rt_doc_t *doc)
{
    for (const mui_rt_doc_t *d = g_rt.live; d; d = d->live_next)
        if (d == doc) return true;
    return false;
}

const char *mui_rt_id(const mui_obj_t *obj)
{
    for (const mui_rt_doc_t *d = g_rt.live; d; d = d->live_next)
        for (const id_blk_t *e = d->ids; e; e = e->next)
            if (e->obj == obj) return e->id;
    (void)obj;
    return NULL;
}

mui_obj_t *mui_rt_find_any(const char *id)
{
    for (mui_rt_doc_t *d = g_rt.live; d; d = d->live_next) {
        mui_obj_t *o = mui_rt_find(d, id);
        if (o) return o;
    }
    (void)id;
    return NULL;
}

void mui_rt_unload(mui_rt_doc_t *doc)
{
    if (!mui_rt_doc_live(doc)) return;
    for (mui_rt_doc_t **p = &g_rt.live; *p; p = &(*p)->live_next)
        if (*p == doc) { *p = doc->live_next; break; }
#if MUI_USE_SCRIPTS && MUI_USE_TIMERS
    if (!g_rt.live) mui_rt_timer_cancel_all();       /* a timer must not outlive every document */
#endif
#if MUI_USE_SCRIPTS
    if (g_rt.engine && g_rt.engine->unload) g_rt.engine->unload(g_rt.engine_user, doc);
#endif
    while (doc->owned) {                            /* a popup belongs to the page that opened it */
        own_blk_t *n = doc->owned->next;
        if (mui_obj_valid(doc->owned->obj)) mui_obj_delete(doc->owned->obj);
        mui_free(doc->owned);
        doc->owned = n;
    }
    mui_obj_delete(doc->root);
    while (doc->ids) { id_blk_t *n = doc->ids->next; mui_free(doc->ids); doc->ids = n; }
    while (doc->items) { items_blk_t *n = doc->items->next; mui_free(doc->items); doc->items = n; }
    while (doc->blocks) { blk_t *n = doc->blocks->next; mui_free(doc->blocks); doc->blocks = n; }
    mui_free(doc);
}

/* ------------------------------------------------------------------ handlers */

static const mui_rt_handler_entry_t *g_table;
static uint8_t g_table_count;

void mui_rt_set_dispatch(mui_rt_handler_t dispatch, void *user) { g_rt.dispatch = dispatch; g_rt.dispatch_user = user; }

bool mui_rt_call_handler(mui_obj_t *obj, mui_event_t event, const char *name)
{
    for (uint8_t i = 0; i < g_table_count; i++)
        if (!strcmp(g_table[i].name, name)) { g_table[i].cb(obj, event, NULL); return true; }
    return false;
}

void mui_rt_set_handlers(const mui_rt_handler_entry_t *table, uint8_t count)
{
    g_table = table;
    g_table_count = count;
}

static void run_handler(mui_obj_t *obj, mui_event_t ev, void *user)
{
    const handler_blk_t *h = (const handler_blk_t *)user;
    if (ev >= 3 || !h->name[ev]) return;
#if MUI_USE_PAGES
    /* A name that starts with '@' is built in: `goto="page"` and `back` */
    if (h->name[ev][0] == '@') {
#if MUI_USE_TOUCH_EXTRAS
        mui_event_stop();               /* the innermost `goto` or `back` wins over a parent's */
#endif
        if (!strncmp(h->name[ev], "@goto:", 6)) mui_rt_navigate(h->name[ev] + 6);
        else if (!strcmp(h->name[ev], "@back")) mui_rt_back();
        return;
    }
#endif
    if (g_rt.dispatch) g_rt.dispatch(obj, ev, h->name[ev], g_rt.dispatch_user);
    else mui_rt_call_handler(obj, ev, h->name[ev]);
}

static mui_rt_watch_t g_watch;

/* Runs the element's handler, and then tells the watcher about a change */
static void trampoline(mui_obj_t *obj, mui_event_t ev, void *user)
{
    run_handler(obj, ev, user);
    if (ev == MUI_EV_CHANGED && g_watch) g_watch(obj);
}

void mui_rt_set_watch(mui_rt_watch_t fn) { g_watch = fn; }
void mui_rt_changed(mui_obj_t *obj) { if (g_watch) g_watch(obj); }

/* HANDLERS: the names for a click, a change, and a submit, of `len` bytes. An
 * empty name is no handler. The compiler writes `goto` and `back` as the names
 * "@goto:page" and "@back". */
static bool put_handlers(mui_rt_doc_t *doc, mui_obj_t *obj, mui_rt_args_t *a)
{
    if (a->at >= a->end) refill(a);
    const size_t len = (size_t)(a->end - a->at);    /* only strings: all in the window */
    handler_blk_t *h = (handler_blk_t *)doc_alloc(doc, sizeof *h + len);
    if (!h) return false;
    memcpy(h->text, a->at, len);
    h->text[len] = 0;
    const char *t = h->text, *end = h->text + len;
    for (int i = 0; i < 3; i++) {
        h->name[i] = t < end && *t ? t : NULL;
        if (t < end) t += strlen(t) + 1;
    }
    mui_obj_set_callback(obj, trampoline, h);
    return true;
}

/* ------------------------------------------------------------ the load state */

typedef struct { mui_obj_t *obj; const mui_rt_tag_t *tag; uint8_t fixed; } frame_t;

struct mui_rt_load {
    mui_rt_doc_t *doc;
    mui_rt_error_t error;
    mui_obj_t *base;            /* where the top elements go */
    mui_obj_t *made;            /* the element of the template being copied */
    uint8_t made_count;
    uint8_t depth;              /* the open elements */
    uint16_t copy;              /* the number of a template's copy, or 0 */
};

/* Writes "#12" for 12, and returns its length */
static size_t number_text(char *out, unsigned n)
{
    char digits[5];
    size_t len = 0;
    int d = 0;
    do digits[d++] = (char)('0' + n % 10); while ((n /= 10) != 0 && d < 5);
    out[len++] = '#';
    while (d) out[len++] = digits[--d];
    out[len] = 0;
    return len;
}

/* Names `obj`: `id` in a screen, `#<copy>.id` in a template's copy, and
 * `#<copy>` for a copy itself, which has an empty `id` */
static bool add_id(mui_rt_doc_t *doc, mui_obj_t *obj, uint16_t copy, const char *id)
{
    char number[8];
    size_t n = 0, len = strlen(id);
    if (copy) {
        n = number_text(number, copy);
        if (len) number[n++] = '.';
    }
    id_blk_t *e = (id_blk_t *)mui_malloc(sizeof *e + n + len);
    if (!e) return false;
    e->obj = obj;
    memcpy(e->id, number, n);
    memcpy(e->id + n, id, len + 1);
    e->next = doc->ids;
    doc->ids = e;
    return true;
}

static bool set_error(struct mui_rt_load *L, mui_rt_status_t status, const char *tag)
{
    if (L->error.status == MUI_RT_OK) {
        L->error.status = status;
        if (tag) copy_str(L->error.tag, tag, sizeof L->error.tag);
    }
    return false;
}

/* The operations of a compiled screen. Each is a code, a length of 2 bytes, and
 * the data. An element is NEW, its parts, its children, TEXT, and END. */
enum {
    OP_NEW = 1,                 /* the tag's number, then the tag's arguments */
    OP_END,
    OP_RECT,                    /* a mask, then x, y, w, h: those that bits 0 to 3 name; bits 4 to 7 make one a percentage */
    OP_FLAGS,                   /* 1: hidden; 2: disabled */
    OP_TOUCH,                   /* a `mui_touch_t` */
    OP_OPACITY,
    OP_FONT,                    /* a name, for the resolver */
    OP_ID,
    OP_HANDLERS,                /* three names: click, change, and submit */
    OP_PLACE,                   /* the container's kind, then what its tag's `place` reads */
    OP_STYLE,                   /* a mask of the S_ bits, then the fields that it names, in order */
    OP_TEXT                     /* the text inside the element */
};
#define S_ACCENT  0x01          /* u32: accent and accent_hover */
#define S_PANEL   0x02          /* u32: a panel's own color */
#define S_TEXT    0x04          /* u32 */
#define S_SURFACE 0x08          /* u32 */
#define S_RADIUS  0x10          /* u8 */
#define S_BORDER  0x20          /* u8 */
#define S_BCOLOR  0x40          /* u32; without it, the border color is the text color if there is a border */
#define S_SHADOW  0x80          /* u8 */

#define SCREEN_HEAD 16          /* "MUV2", the format, the needs (3 bytes), the size, the longest operation (2 bytes), the depth, 0 */
#define SCREEN_FORMAT 2

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

#if MUI_USE_STYLES
static bool put_style(mui_rt_doc_t *doc, mui_obj_t *obj, mui_rt_args_t *a)
{
    style_blk_t *s = (style_blk_t *)doc_alloc(doc, sizeof *s);
    if (!s) return false;
    const uint8_t m = mui_rt_u8(a);
    s->style = *mui_obj_style(obj);         /* inherit, then change */
    if (m & S_ACCENT) s->style.accent = s->style.accent_hover = mui_rt_u32(a);
#if MUI_USE_PANEL
    if (m & S_PANEL) mui_panel_set_color(obj, mui_rt_u32(a));
#endif
    if (m & S_TEXT) s->style.text = mui_rt_u32(a);
    if (m & S_SURFACE) s->style.surface = mui_rt_u32(a);
    if (m & S_RADIUS) s->style.radius = mui_rt_u8(a);
#if MUI_USE_STYLES
    if (m & S_BORDER) s->style.border = mui_rt_u8(a);
    s->style.border_color = m & S_BCOLOR ? mui_rt_u32(a) : s->style.border ? s->style.text : 0;
#endif
#if MUI_USE_SHADOW
    if (m & S_SHADOW) {
        s->style.shadow = mui_rt_u8(a);
        s->style.shadow_dy = 2;
        s->style.shadow_alpha = 90;
        s->style.shadow_color = 0;
    }
#endif
    mui_obj_set_style(obj, &s->style);
    return true;
}
#endif

/* RECT: sets the position and the size. A value that the screen leaves out keeps
 * what the widget has, such as a size that fits its text. */
static void put_rect(mui_obj_t *obj, mui_obj_t *parent, mui_rt_args_t *a, uint8_t *fixed)
{
    mui_rect_t pr = mui_obj_screen_rect(parent), r = mui_obj_screen_rect(obj);
    int16_t v[4] = { obj->rect.x, obj->rect.y, r.w, r.h };
    const uint8_t m = mui_rt_u8(a);
    for (unsigned i = 0; i < 4; i++)
        if ((m >> i) & 1u) {
            int32_t n = mui_rt_i16(a);
            if ((m >> (i + 4)) & 1u) n = n * (i & 1u ? pr.h : pr.w) / 100;
            v[i] = (int16_t)n;
        }
    *fixed = (uint8_t)((m >> 2) & 3u);
    mui_obj_set_pos(obj, v[0], v[1]);
    mui_obj_set_size(obj, v[2], v[3]);
}

/* Runs one operation, whose data `a` reads. Returns false if the screen is
 * damaged, or `L->error` says what failed. */
static bool run_op(struct mui_rt_load *L, frame_t *stack, uint8_t op, mui_rt_args_t a)
{
    frame_t *f = &stack[L->depth];
    mui_obj_t *obj = f->obj, *parent = obj ? obj : L->base;
    char name[8];
    if (op == OP_NEW) {
        const uint8_t id = mui_rt_u8(&a);
        const mui_rt_tag_t *tag = find_tag(id);
        if (L->depth >= MUI_MAX_DEPTH) return false;
        number_text(name, id);
        if (!tag) return set_error(L, MUI_RT_E_TAG, name);
        f[1].tag = tag;
        f[1].fixed = 0;
        f[1].obj = NULL;                /* a template's `<mui>` only holds its element */
        if (!L->copy || L->depth) {
            g_rt.creating = L->doc;
            g_rt.missing = NULL;
            f[1].obj = tag->create(parent, &a);
            g_rt.creating = NULL;
            if (!f[1].obj) return set_error(L, g_rt.missing ? MUI_RT_E_RESOURCE : MUI_RT_E_ATTR, g_rt.missing ? g_rt.missing : name);
            if (L->copy && L->depth == 1) {     /* a popup, such as a dialog, isn't under `parent` */
                L->made = f[1].obj;
                L->made_count++;
            }
        }
        L->depth++;
        return true;
    }
    if (!L->depth) return false;        /* a part needs an element */
    if (op == OP_END) {
        L->depth--;
        return true;
    }
    if (!obj) return op <= OP_TEXT;     /* the parts of a template's `<mui>` don't apply */
    parent = stack[L->depth - 1].obj ? stack[L->depth - 1].obj : L->base;
    switch (op) {
    case OP_RECT: put_rect(obj, parent, &a, &f->fixed); break;
    case OP_FLAGS: {
        const uint8_t flags = mui_rt_u8(&a);
        if (flags & 1u) mui_obj_set_hidden(obj, true);
        if (flags & 2u) mui_obj_set_enabled(obj, false);
        break;
    }
#if MUI_USE_TOUCH_EXTRAS
    case OP_TOUCH: mui_obj_set_touch(obj, (mui_touch_t)mui_rt_u8(&a)); break;
#endif
#if MUI_USE_OPACITY
    case OP_OPACITY: mui_obj_set_opacity(obj, mui_rt_u8(&a)); break;
#endif
    case OP_FONT: {
        const char *font_name = mui_rt_str(&a);
        g_rt.creating = L->doc;
        const mui_font_t *font = (const mui_font_t *)mui_rt_resolve('f', font_name);
        g_rt.creating = NULL;
        if (!font) return set_error(L, MUI_RT_E_RESOURCE, font_name);
        mui_obj_set_font(obj, font);
        break;
    }
    case OP_ID: return add_id(L->doc, obj, L->copy, mui_rt_str(&a)) || set_error(L, MUI_RT_E_MEMORY, "id");
    case OP_HANDLERS: return put_handlers(L->doc, obj, &a) || set_error(L, MUI_RT_E_MEMORY, "handler");
    case OP_PLACE:
        /* a child of a flex container or a grid: the container's tag places it */
        for (unsigned i = 0; i < ALL_TAGS; i++) {
            const mui_rt_tag_t *t = tag_at(i);
            if (t && t->place) {
                mui_rt_args_t place = a;
                t->place(obj, &place);
            }
        }
        break;
#if MUI_USE_STYLES
    case OP_STYLE: return put_style(L->doc, obj, &a) || set_error(L, MUI_RT_E_MEMORY, "style");
#endif
    case OP_TEXT:
        if (f->tag->text) f->tag->text(obj, mui_rt_str(&a), f->fixed);
        break;
    default: return false;              /* an operation that this firmware leaves out: the needs say which */
    }
    return true;
}

/* Runs the operations of a compiled screen of `size` bytes. Returns false if the
 * data is damaged, or `L->error` says what failed. */
static bool screen_read(struct mui_rt_load *L, const mui_asset_t *asset, uint32_t size)
{
    uint8_t h[SCREEN_HEAD];
    if (size < SCREEN_HEAD) return false;
    mui_asset_read(asset, 0, h, SCREEN_HEAD);
    if (memcmp(h, "MUV2", 4) || h[4] != SCREEN_FORMAT || rd32(h + 8) != size) return false;
    /* what the screen uses, in 3 bytes: refuse it before it builds anything */
    const uint32_t missing = (uint32_t)(h[5] | (h[6] << 8) | ((uint32_t)h[7] << 16)) & ~mui_rt_have_mask();
    for (unsigned bit = 0; missing && bit < MUI_RT_NEED_COUNT; bit++)
        if (missing & (1u << bit)) return set_error(L, MUI_RT_E_FEATURE, mui_rt_need_name(bit));
    /* fixed limits, on the stack: the open elements, and the window that holds
     * the strings of an operation; the head says what the screen needs */
    const uint16_t window = (uint16_t)(h[12] | (h[13] << 8));
    if (h[14] > MUI_MAX_DEPTH) return set_error(L, MUI_RT_E_MEMORY, "depth");
    if (!asset->mem && window > MUI_MAX_WINDOW) return set_error(L, MUI_RT_E_MEMORY, "window");
    frame_t stack[MUI_MAX_DEPTH + 1];
    uint8_t data[MUI_MAX_WINDOW + 1];
    stack[0].obj = NULL;
    stack[0].tag = NULL;
    L->depth = 0;
    const uint16_t failures = mui_mem_failures();
    bool ok = true;
    for (uint32_t off = SCREEN_HEAD; ok && off < size;) {
        uint8_t r[3];
        uint16_t len = 0;
        ok = size - off >= sizeof r;
        if (ok) {
            mui_asset_read(asset, off, r, sizeof r);
            len = (uint16_t)(r[1] | (r[2] << 8));
            ok = len <= size - off - sizeof r;
        }
        if (!ok) break;
        off += (uint32_t)sizeof r;
        mui_rt_args_t a;
        a.window = data;
        if (asset->mem) {               /* mapped: the operation in place */
            a.at = asset->mem + off;
            a.end = a.at + len;
            a.asset = NULL;
        } else {                        /* storage: through the window */
            a.at = a.end = data;
            a.asset = asset;
        }
        a.pos = off;
        a.stop = off + len;
        off += len;
        ok = run_op(L, stack, r[0], a);
        if (mui_mem_failures() != failures) {     /* memory ran out, whatever the tag said */
            L->error.status = MUI_RT_OK;
            ok = set_error(L, MUI_RT_E_MEMORY, NULL);
        }
    }
    return ok && !L->depth;
}

/* A new document under `parent`, with an empty root the size of `parent` */
static mui_rt_doc_t *new_doc(mui_obj_t *parent)
{
    mui_rt_doc_t *d = parent ? (mui_rt_doc_t *)mui_malloc(sizeof *d) : NULL;
    if (!d) return NULL;
#if MUI_USE_PAGES
    mui_rt_attach();
#endif
    memset(d, 0, sizeof *d);
    d->root = mui_obj_new(parent, &mui_plain_class, sizeof(mui_obj_t));
    if (!d->root) {
        mui_free(d);
        return NULL;
    }
    d->live_next = g_rt.live;
    g_rt.live = d;
    mui_rect_t pr = mui_obj_screen_rect(parent);
    mui_obj_set_size(d->root, pr.w, pr.h);
    return d;
}

mui_rt_doc_t *mui_rt_load_screen(mui_obj_t *parent, const mui_asset_t *asset, uint32_t size, mui_rt_error_t *error)
{
    struct mui_rt_load L;
    memset(&L, 0, sizeof L);
    L.doc = asset ? new_doc(parent) : NULL;
    if (!L.doc) {
        L.error.status = MUI_RT_E_MEMORY;
    } else {
        L.base = L.doc->root;
        if (!screen_read(&L, asset, size)) set_error(&L, MUI_RT_E_READ, NULL);
    }
    if (error) *error = L.error;
    if (L.error.status) {
        mui_rt_unload(L.doc);
        return NULL;
    }
    mui_obj_invalidate(L.doc->root);
    return L.doc;
}

const char *mui_rt_error_text(const mui_rt_error_t *e)
{
    switch (e->status) {
    case MUI_RT_OK: return "ok";
    case MUI_RT_E_TAG: return "unknown element";
    case MUI_RT_E_MEMORY: return "out of memory";
    case MUI_RT_E_ATTR: return "an attribute is missing or not usable";
    case MUI_RT_E_READ: return "storage failed";
    case MUI_RT_E_FEATURE: return "the screen needs a feature that this firmware leaves out";
    case MUI_RT_E_RESOURCE: return "no such font or image";
    }
    return "unknown error";
}

/* ------------------------------------------------------- changing a document */

/* Returns the loaded document that holds `o`, or NULL */
static mui_rt_doc_t *owner_of(const mui_obj_t *o)
{
    const mui_obj_t *top = o;
    while (top && top->parent && top->parent->parent) top = top->parent;     /* the child of the screen */
    for (; o; o = o->parent)
        for (mui_rt_doc_t *d = g_rt.live; d; d = d->live_next)
            if (d->root == o) return d;
    for (mui_rt_doc_t *d = g_rt.live; d; d = d->live_next)         /* a popup is outside the tree */
        for (const own_blk_t *own = d->owned; own; own = own->next)
            if (own->obj == top) return d;
    return NULL;
}

static const char *g_rows;          /* the rows that `mui_rt_set_items()` is giving */

bool mui_rt_set_items(mui_obj_t *obj, const char *text)
{
    /* the widget's tag does the work, so only the widgets that you register are linked */
    int32_t done = 0;
    g_rows = text;
    const bool known = obj && mui_rt_member(obj, "items", true, &done);
    g_rows = NULL;
    return known && done;
}

bool mui_rt_take_items(mui_obj_t *obj, void (*set)(mui_obj_t *o, const char *const *items, uint16_t count))
{
    mui_rt_doc_t *doc = owner_of(obj);
    const char *text = g_rows;
    if (!doc || !text || !set) return false;
    size_t len = strlen(text), count = len ? 1 : 0;
    for (size_t i = 0; i < len; i++) count += text[i] == '|';
    if (count > MUI_MAX_ITEMS) count = MUI_MAX_ITEMS;
    items_blk_t *b = (items_blk_t *)mui_malloc(sizeof *b + count * sizeof(char *) + len + 1);
    if (!b) return false;
    const char **rows = (const char **)(b + 1);
    char *p = (char *)(rows + count);
    memcpy(p, text, len + 1);
    for (size_t i = 0; i < count; i++) {
        rows[i] = p;
        p = strchr(p, '|');
        if (p) *p++ = 0;
    }
    set(obj, rows, (uint16_t)count);
    for (items_blk_t **old = &doc->items; *old; old = &(*old)->next)
        if ((*old)->obj == obj) {                   /* the widget no longer points at them */
            items_blk_t *gone = *old;
            *old = gone->next;
            mui_free(gone);
            break;
        }
    b->obj = obj;
    b->next = doc->items;
    doc->items = b;
    return true;
}

/* Forgets the ids of an element and of everything under it */
static void purge_ids(mui_rt_doc_t *doc, const mui_obj_t *o)
{
    for (const mui_obj_t *c = o->child; c; c = c->next) purge_ids(doc, c);
    for (id_blk_t **p = &doc->ids; *p;) {
        if ((*p)->obj == o) { id_blk_t *dead = *p; *p = dead->next; mui_free(dead); }
        else p = &(*p)->next;
    }
}

/* ---------------------------------------------------------------- templates */

static mui_obj_t *last_child(const mui_obj_t *o)
{
    mui_obj_t *c = o->child;
    while (c && c->next) c = c->next;
    return c;
}

static const mui_rt_template_t *g_templates;
static size_t g_ntemplates;
static uint16_t g_copies;

void mui_rt_set_templates(const mui_rt_template_t *templates, size_t count)
{
    g_templates = templates;
    g_ntemplates = count;
}

static bool template_find(const char *name, mui_asset_t *asset, uint32_t *size)
{
    for (size_t i = 0; i < g_ntemplates; i++)
        if (!strcmp(g_templates[i].name, name)) {
            asset->mem = (const uint8_t *)g_templates[i].data;
            asset->addr = 0;
            *size = g_templates[i].size;
            return true;
        }
    return g_rt.source && g_rt.source->find(name, MUI_BUNDLE_TEMPLATE, asset, size);
}

/* The `<mui>` element of the screen that the user sees, or NULL */
static mui_obj_t *current_screen(void)
{
    mui_rt_doc_t *d = NULL;
#if MUI_USE_PAGES
    d = mui_rt_page();
#endif
    if (!d) d = g_rt.live;                 /* the newest document */
    if (!d) return NULL;
    return d->root->child ? d->root->child : d->root;
}

mui_obj_t *mui_rt_add(mui_obj_t *parent, const char *name)
{
    mui_asset_t asset;
    uint32_t size;
    if (!parent) parent = current_screen();
    mui_rt_doc_t *doc = owner_of(parent);
    if (!doc || !name || !template_find(name, &asset, &size)) return NULL;
    struct mui_rt_load L;
    memset(&L, 0, sizeof L);
    L.doc = doc;
    L.base = parent;
    /* scripts keep a copy's number in 12 bits, so numbers come round again */
    char number[8];
    do {
        g_copies = g_copies >= 4095 ? 1 : (uint16_t)(g_copies + 1);
        number_text(number, g_copies);
    } while (mui_rt_find_any(number));
    L.copy = g_copies;
    mui_obj_t *before = last_child(parent);

    bool ok = screen_read(&L, &asset, size) && !L.error.status;
    mui_obj_t *copy = L.made;
    ok = ok && L.made_count == 1 && add_id(doc, copy, L.copy, "");      /* one element */
    if (!ok) {
        mui_obj_t *first = before ? before->next : parent->child;
        /* a popup, such as a dialog, isn't among the children */
        if (copy && mui_obj_valid(copy) && copy->parent != parent) mui_obj_delete(copy);
        for (mui_obj_t *c = first, *next; c; c = next) {
            next = c->next;
            purge_ids(doc, c);
            mui_obj_delete(c);
        }
        copy = NULL;
    } else {
        mui_obj_invalidate(parent);
    }
    return copy;
}

mui_obj_t *mui_rt_copy_of(const mui_obj_t *obj)
{
    for (; obj; obj = obj->parent)
        for (const mui_rt_doc_t *d = g_rt.live; d; d = d->live_next)
            for (const id_blk_t *e = d->ids; e; e = e->next)
                if (e->obj == obj && e->id[0] == '#' && !strchr(e->id, '.')) return e->obj;
    return NULL;
}

mui_obj_t *mui_rt_part(const mui_obj_t *copy, const char *name)
{
    if (!copy || !name) return NULL;
    for (const mui_rt_doc_t *d = g_rt.live; d; d = d->live_next)
        for (const id_blk_t *e = d->ids; e; e = e->next)
            if (e->obj == copy && e->id[0] == '#' && !strchr(e->id, '.')) {
                size_t n = strlen(e->id);
                for (const id_blk_t *p = d->ids; p; p = p->next)
                    if (!strncmp(p->id, e->id, n) && p->id[n] == '.' && !strcmp(p->id + n + 1, name))
                        return mui_obj_valid(p->obj) ? p->obj : NULL;
            }
    return NULL;
}

bool mui_rt_remove_obj(mui_obj_t *o)
{
    mui_rt_doc_t *doc = owner_of(o);
    if (!o || !doc || doc->root == o) return false;         /* a document's root goes with unload */
    purge_ids(doc, o);
    mui_obj_delete(o);
    return true;
}

bool mui_rt_remove(const char *id)
{
    return mui_rt_remove_obj((id && *id) ? mui_rt_find_any(id) : NULL);
}

bool mui_rt_watch(mui_obj_t *obj)
{
    mui_rt_doc_t *doc = owner_of(obj);
    handler_blk_t *h;
    if (!doc) return false;
    if (obj->cb == trampoline) return true;                 /* it has handlers already */
#if MUI_USE_TOUCH_EXTRAS
    /* a callback would make it block touches, and the user can't change it: a write reports through
     * `mui_rt_changed()` */
    if (!obj->cb && obj->cls->through) return true;
#endif
    if (obj->cb) return false;                              /* the firmware's own callback */
    h = (handler_blk_t *)doc_alloc(doc, sizeof *h);
    if (!h) return false;
    h->name[0] = h->name[1] = h->name[2] = NULL;
    mui_obj_set_callback(obj, trampoline, h);
    return true;
}

bool mui_rt_on(mui_obj_t *obj, mui_event_t ev, const char *function)
{
    mui_rt_doc_t *doc = owner_of(obj);
    const handler_blk_t *old = (obj && obj->cb == trampoline) ? (const handler_blk_t *)obj->user : NULL;
    size_t total;
    handler_blk_t *h;
    char *p;
    if (!doc || ev > MUI_EV_SUBMIT) return false;
    if (!function || !*function) {                      /* detach, in place: nothing to allocate */
        if (old) ((handler_blk_t *)obj->user)->name[ev] = NULL;
        return true;
    }
    if (old && old->name[ev] && !strcmp(old->name[ev], function)) return true;
    total = strlen(function) + 1;
    for (int i = 0; old && i < 3; i++)
        if (i != (int)ev && old->name[i]) total += strlen(old->name[i]) + 1;
    h = (handler_blk_t *)doc_alloc(doc, sizeof *h + total);
    if (!h) return false;
    p = h->text;
    for (int i = 0; i < 3; i++) {
        const char *name = (i == (int)ev) ? function : (old ? old->name[i] : NULL);
        h->name[i] = NULL;
        if (name) { h->name[i] = p; p += copy_str(p, name, strlen(name) + 1) + 1; }
    }
    mui_obj_set_callback(obj, trampoline, h);
    return true;
}

#if MUI_USE_PAGES
void mui_rt_end(void)
{
#if MUI_USE_SCRIPTS
#if MUI_USE_TIMERS
    mui_rt_timer_cancel_all();
#endif
    if (g_rt.engine && g_rt.engine->stop) g_rt.engine->stop(g_rt.engine_user);     /* first, so that no script runs from here on */
#endif
    mui_rt_nav_reset();
    while (g_rt.live) mui_rt_unload(g_rt.live);
}

static void hook(uint32_t ms, bool end)
{
    if (end) {
        mui_rt_end();
        mui_rt_set_page_parent(NULL);       /* it is about to be deleted */
        return;
    }
#if MUI_USE_SCRIPTS && MUI_USE_TIMERS
    mui_rt_timers_run(ms);
#endif
    mui_rt_poll();
#if MUI_USE_SCRIPTS
    if (g_rt.engine && g_rt.engine->tick) g_rt.engine->tick(g_rt.engine_user, ms);
#endif
    (void)ms;
}

void mui_rt_attach(void) { mui_rt_hook = hook; }
#endif

void mui_rt_each_id(const mui_rt_doc_t *doc, void (*fn)(const char *id, mui_obj_t *obj, void *user), void *user)
{
    for (const id_blk_t *e = doc->ids; e; e = e->next) fn(e->id, e->obj, user);
}
