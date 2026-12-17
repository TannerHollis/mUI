/* Builds widgets from XML events, and owns what a document allocates. */
#include <string.h>

#include "mgui/mg_rt.h"

#ifndef MG_RT_COLOR_NAMES
#define MG_RT_COLOR_NAMES 1
#endif

/* ----------------------------------------------------------------- registry */

static const mg_rt_tag_t *const *g_tags;
static uint8_t g_ntags;
static mg_rt_resolve_t g_resolve;
static void *g_resolve_user;

void mg_rt_register(const mg_rt_tag_t *const *tags, uint8_t count) { g_tags = tags; g_ntags = count; }

bool mg_rt_member(mg_obj_t *o, const char *name, bool write, int32_t *value)
{
    for (uint8_t i = 0; i < g_ntags; i++)
        if (g_tags[i] && g_tags[i]->member && g_tags[i]->member(o, name, write, value)) return true;
    return false;
}
void mg_rt_set_resolver(mg_rt_resolve_t resolve, void *user) { g_resolve = resolve; g_resolve_user = user; }
#if MG_RT_SCRIPTS
static const mg_rt_script_engine_t *g_engine;
static void *g_engine_user;
void mg_rt_reset_scripts(void)
{
    if (g_engine && g_engine->reset) g_engine->reset(g_engine_user);
}

bool mg_rt_call_function(const char *name)
{
    return g_engine && g_engine->call && g_engine->call(g_engine_user, name);
}

void mg_rt_set_script_engine(const mg_rt_script_engine_t *engine, void *user)
{
    g_engine = engine;
    g_engine_user = user;
}
#endif

const void *mg_rt_resolve(char kind, const char *name)
{
    return g_resolve && name ? g_resolve(kind, name, g_resolve_user) : NULL;
}

static const mg_rt_tag_t *find_tag(const char *name)
{
    for (uint8_t i = 0; i < g_ntags; i++)
        if (g_tags[i] && !strcmp(g_tags[i]->name, name)) return g_tags[i];
    return NULL;
}

/* --------------------------------------------------------------- attributes */

const char *mg_rt_attr(const mg_rt_attrs_t *a, const char *name)
{
    for (uint8_t i = 0; i < a->count; i++)
        if (!strcmp(a->list[i].name, name)) return a->list[i].value;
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

int32_t mg_rt_attr_int(const mg_rt_attrs_t *a, const char *name, int32_t fallback)
{
    const char *v = mg_rt_attr(a, name);
    int32_t n;
    return v && parse_int(v, &n) ? n : fallback;
}

int32_t mg_rt_attr_range(const mg_rt_attrs_t *a, const char *name, int32_t fallback, int32_t lo, int32_t hi)
{
    int32_t n = mg_rt_attr_int(a, name, fallback);
    return n < lo ? lo : n > hi ? hi : n;
}

uint8_t mg_rt_attr_u8(const mg_rt_attrs_t *a, const char *name, int32_t fallback)
{
    int32_t n = mg_rt_attr_int(a, name, fallback);
    return (uint8_t)(n < 0 ? 0 : n > 255 ? 255 : n);
}

bool mg_rt_attr_bool(const mg_rt_attrs_t *a, const char *name, bool fallback)
{
    const char *v = mg_rt_attr(a, name);
    if (!v) return fallback;
    if (!*v || !strcmp(v, "true") || !strcmp(v, "1") || !strcmp(v, "yes")) return true;
    if (!strcmp(v, "false") || !strcmp(v, "0") || !strcmp(v, "no")) return false;
    return fallback;
}

static int hex_digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

bool mg_rt_parse_color(const char *s, mg_color_t *out)
{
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
        if (n == 3) { *out = MG_RGB(((v >> 8) & 15u) * 17u, ((v >> 4) & 15u) * 17u, (v & 15u) * 17u); return true; }
        return false;
    }
#if MG_RT_COLOR_NAMES
    static const struct { const char *name; mg_color_t color; } names[] = {
        { "black", 0x000000 }, { "white", 0xFFFFFF }, { "red", 0xD32F2F }, { "green", 0x388E3C },
        { "blue", 0x1976D2 }, { "yellow", 0xFBC02D }, { "orange", 0xF57C00 }, { "purple", 0x7B1FA2 },
        { "gray", 0x808080 }, { "grey", 0x808080 }, { "cyan", 0x00ACC1 }, { "magenta", 0xC2185B },
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (!strcmp(s, names[i].name)) { *out = names[i].color; return true; }
#endif
    return false;
}

mg_color_t mg_rt_attr_color(const mg_rt_attrs_t *a, const char *name, mg_color_t fallback)
{
    mg_color_t c;
    return mg_rt_parse_color(mg_rt_attr(a, name), &c) ? c : fallback;
}

/* A position or size: a number, or a percentage of the parent's extent */
static bool dimension(const char *s, int extent, int *out)
{
    int32_t n;
    size_t len = strlen(s);
#if MG_RT_PERCENT
    if (len && s[len - 1] == '%') {
        char tmp[12];
        if (len >= sizeof tmp) return false;
        memcpy(tmp, s, len - 1);
        tmp[len - 1] = 0;
        if (!parse_int(tmp, &n)) return false;
        *out = (int)((int32_t)extent * n / 100);
        return true;
    }
#else
    (void)extent; (void)len;
#endif
    if (!parse_int(s, &n)) return false;
    *out = (int)n;
    return true;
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
typedef struct id_blk { struct id_blk *next; mg_obj_t *obj; char id[1]; } id_blk_t;
typedef struct { blk_t b; const char *name[3]; char text[1]; } handler_blk_t;
typedef struct { blk_t b; mg_style_t style; } style_blk_t;
#if MG_RT_CLASSES
typedef struct rule_blk {
    blk_t b;
    struct rule_blk *next;
    char sel[24];                               /* "tag" or ".class" */
    uint8_t n;
    struct { char key[14]; char val[24]; } decl[MG_RT_RULE_DECLS];
} rule_blk_t;
#define MG_RT_MERGED_MAX (MG_XML_ATTR_MAX + 3 * MG_RT_RULE_DECLS)
static uint8_t merge_rules(const mg_rt_doc_t *doc, const char *tag, const mg_rt_attrs_t *a, mg_xml_attr_t *out);
#endif
#if MG_RT_SCRIPTS
typedef struct script_blk { struct script_blk *next; char type[16]; char source[1]; } script_blk_t;
#endif

typedef struct own_blk { struct own_blk *next; mg_obj_t *obj; } own_blk_t;

struct mg_rt_doc {
    mg_obj_t *root;
    own_blk_t *owned;       /* popups that the document opened, outside its tree */
    blk_t *blocks;          /* styles and handler records */
    id_blk_t *ids;
    struct mg_rt_doc *live_next;                /* the list of loaded documents */
#if MG_RT_CLASSES
    struct rule_blk *rules, *rules_tail;
#endif
#if MG_RT_SCRIPTS
    struct script_blk *scripts, *scripts_tail;
#endif
};

static void *doc_alloc(mg_rt_doc_t *d, size_t size)
{
    blk_t *b = (blk_t *)mg_malloc(size);
    if (!b) return NULL;
    b->next = d->blocks;
    d->blocks = b;
    return b;
}

static mg_rt_doc_t *g_creating;      /* the document whose tag is running `create` */

const void *mg_rt_keep_data(const void *data, size_t size)
{
    if (!g_creating || !data) return NULL;
    blk_t *b = (blk_t *)doc_alloc(g_creating, sizeof *b + size);
    if (!b) return NULL;
    memcpy(b + 1, data, size);
    return b + 1;
}

const char *mg_rt_keep(const char *text)
{
    if (!g_creating || !text) return NULL;
    size_t n = strlen(text) + 1;
    blk_t *b = (blk_t *)doc_alloc(g_creating, sizeof *b + n);
    if (!b) return NULL;
    memcpy(b + 1, text, n);
    return (const char *)(b + 1);
}

bool mg_rt_own(mg_obj_t *obj)
{
    if (!g_creating || !obj) return false;
    own_blk_t *o = (own_blk_t *)mg_malloc(sizeof *o);
    if (!o) return false;
    o->obj = obj;
    o->next = g_creating->owned;
    g_creating->owned = o;
    return true;
}

mg_obj_t *mg_rt_root(const mg_rt_doc_t *doc) { return doc ? doc->root : NULL; }

#if MG_RT_IDS
mg_obj_t *mg_rt_find(const mg_rt_doc_t *doc, const char *id)
{
    if (!doc || !id) return NULL;
    for (const id_blk_t *e = doc->ids; e; e = e->next)
        if (!strcmp(e->id, id)) return mg_obj_valid(e->obj) ? e->obj : NULL;   /* a deleted element has no id */
    return NULL;
}
#endif

static mg_rt_doc_t *g_live;

bool mg_rt_doc_live(const mg_rt_doc_t *doc)
{
    for (const mg_rt_doc_t *d = g_live; d; d = d->live_next)
        if (d == doc) return true;
    return false;
}

const char *mg_rt_id(const mg_obj_t *obj)
{
#if MG_RT_IDS
    for (const mg_rt_doc_t *d = g_live; d; d = d->live_next)
        for (const id_blk_t *e = d->ids; e; e = e->next)
            if (e->obj == obj) return e->id;
#endif
    (void)obj;
    return NULL;
}

mg_obj_t *mg_rt_find_any(const char *id)
{
#if MG_RT_IDS
    for (mg_rt_doc_t *d = g_live; d; d = d->live_next) {
        mg_obj_t *o = mg_rt_find(d, id);
        if (o) return o;
    }
#endif
    (void)id;
    return NULL;
}

void mg_rt_unload(mg_rt_doc_t *doc)
{
    if (!doc) return;
    for (mg_rt_doc_t **p = &g_live; *p; p = &(*p)->live_next)
        if (*p == doc) { *p = doc->live_next; break; }
#if MG_RT_SCRIPTS && MG_RT_TIMERS
    if (!g_live) mg_rt_timer_cancel_all();        /* a timer must not outlive every document */
#endif
#if MG_RT_SCRIPTS
    if (g_engine && g_engine->unload) g_engine->unload(g_engine_user, doc);
    while (doc->scripts) { script_blk_t *n = doc->scripts->next; mg_free(doc->scripts); doc->scripts = n; }
#endif
    while (doc->owned) {                            /* a popup belongs to the page that opened it */
        own_blk_t *n = doc->owned->next;
        if (mg_obj_valid(doc->owned->obj)) mg_obj_delete(doc->owned->obj);
        mg_free(doc->owned);
        doc->owned = n;
    }
    mg_obj_delete(doc->root);
    while (doc->ids) { id_blk_t *n = doc->ids->next; mg_free(doc->ids); doc->ids = n; }
    while (doc->blocks) { blk_t *n = doc->blocks->next; mg_free(doc->blocks); doc->blocks = n; }
    mg_free(doc);
}

/* ------------------------------------------------------------------ handlers */

#if MG_RT_HANDLERS
static mg_rt_handler_t g_dispatch;
static void *g_dispatch_user;
static const mg_rt_handler_entry_t *g_table;
static uint8_t g_table_count;

void mg_rt_set_dispatch(mg_rt_handler_t dispatch, void *user) { g_dispatch = dispatch; g_dispatch_user = user; }

static void table_dispatch(mg_obj_t *obj, mg_event_t ev, const char *name, void *user)
{
    (void)user;
    for (uint8_t i = 0; i < g_table_count; i++)
        if (!strcmp(g_table[i].name, name)) { g_table[i].cb(obj, ev, NULL); return; }
}

void mg_rt_set_handlers(const mg_rt_handler_entry_t *table, uint8_t count)
{
    g_table = table;
    g_table_count = count;
    mg_rt_set_dispatch(table_dispatch, NULL);
}

static void run_handler(mg_obj_t *obj, mg_event_t ev, void *user)
{
    const handler_blk_t *h = (const handler_blk_t *)user;
    if (ev >= 3 || !h->name[ev]) return;
#if MG_RT_PAGES
    /* A name that starts with '@' is built in: `goto="page"` and `back` */
    if (h->name[ev][0] == '@') {
        if (!strncmp(h->name[ev], "@goto:", 6)) mg_rt_navigate(h->name[ev] + 6);
        else if (!strcmp(h->name[ev], "@back")) mg_rt_back();
        return;
    }
#endif
    if (g_dispatch) g_dispatch(obj, ev, h->name[ev], g_dispatch_user);
}

#if MG_RT_WATCH
static mg_rt_watch_t g_watch;

/* Runs the element's handler, and then tells the watcher about a change */
static void trampoline(mg_obj_t *obj, mg_event_t ev, void *user)
{
    run_handler(obj, ev, user);
    if (ev == MG_EV_CHANGED && g_watch) g_watch(obj);
}

void mg_rt_set_watch(mg_rt_watch_t fn) { g_watch = fn; }
void mg_rt_changed(mg_obj_t *obj) { if (g_watch) g_watch(obj); }
#else
#define trampoline run_handler
#endif

static bool attach_handlers(mg_rt_doc_t *doc, mg_obj_t *obj, const mg_rt_attrs_t *a)
{
    /* MG_EV_CLICKED, MG_EV_CHANGED, MG_EV_SUBMIT in order */
    static const char *const attr[3] = { "onclick", "onchange", "onsubmit" };
    const char *v[3];
    size_t total = 0;
    bool any = false;
#if MG_RT_PAGES
    char nav[MG_RT_PAGE_NAME + 6];
#endif
    for (int i = 0; i < 3; i++) {
        v[i] = mg_rt_attr(a, attr[i]);
        if (!v[i] || !*v[i]) v[i] = NULL;
    }
    if (!v[0]) {                                    /* `onchoice` on a dialog is its click */
        v[0] = mg_rt_attr(a, "onchoice");
        if (v[0] && !*v[0]) v[0] = NULL;
    }
#if MG_RT_PAGES
    /* `goto="page"` and `back` are a click handler that needs no script */
    if (!v[0]) {
        const char *page = mg_rt_attr(a, "goto");
        if (page && *page && strlen(page) < MG_RT_PAGE_NAME) {
            memcpy(nav, "@goto:", 6);
            copy_str(nav + 6, page, MG_RT_PAGE_NAME);
            v[0] = nav;
        } else if (mg_rt_attr(a, "back")) {
            v[0] = "@back";
        }
    }
#endif
    for (int i = 0; i < 3; i++)
        if (v[i]) { total += strlen(v[i]) + 1; any = true; }
    if (!any) return true;
    handler_blk_t *h = (handler_blk_t *)doc_alloc(doc, sizeof *h + total);
    if (!h) return false;
    char *p = h->text;
    for (int i = 0; i < 3; i++) {
        h->name[i] = NULL;
        if (v[i]) { h->name[i] = p; p += copy_str(p, v[i], strlen(v[i]) + 1) + 1; }
    }
    mg_obj_set_callback(obj, trampoline, h);
    return true;
}
#endif

/* ------------------------------------------------------------ the load state */

typedef struct { mg_obj_t *obj; const mg_rt_tag_t *tag; uint8_t fixed; } frame_t;

struct mg_rt_load {
#if MG_RT_XML
    mg_xml_t xml;
#endif
    mg_rt_doc_t *doc;
    mg_rt_error_t error;
    frame_t stack[MG_XML_DEPTH_MAX];
    uint8_t depth;
    mg_obj_t *base;             /* where top-level elements go; NULL means the document root */
    bool fragment;              /* true when appending to a loaded document */
    uint16_t text_len;
    char text[MG_RT_TEXT_MAX];
#if MG_RT_SCRIPTS || MG_RT_CLASSES
    bool in_script;
    uint8_t collect;            /* 1 for a script, 2 for a style sheet */
    const char *cur_tag;
    char script_type[16];
    char *script;               /* the source so far */
    size_t script_len, script_cap;
#endif
};

static bool set_error(struct mg_rt_load *L, mg_rt_status_t status, const char *tag)
{
    if (L->error.status == MG_RT_OK) {
        L->error.status = status;
        if (tag) copy_str(L->error.tag, tag, sizeof L->error.tag);
    }
    return false;
}

#if MG_RT_STYLE_ATTRS && MG_CFG_OBJ_STYLE
static bool apply_style(mg_rt_doc_t *doc, mg_obj_t *obj, const mg_rt_attrs_t *a)
{
    static const char *const keys[] = { "bg", "color", "radius", "border", "border-color", "shadow" };
    bool any = false;
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) any = any || mg_rt_attr(a, keys[i]);
    if (!any) return true;

    style_blk_t *s = (style_blk_t *)doc_alloc(doc, sizeof *s);
    if (!s) return false;
    s->style = *mg_obj_style(obj);          /* inherit, then change */
    mg_color_t c;
    if (mg_rt_parse_color(mg_rt_attr(a, "bg"), &c)) {
        /* A style passes down to the children that have none of their own. `accent` is the
         * fill of buttons, sliders, and toggles, so a panel must not set it: a button in a
         * colored panel would get the panel's color for its fill and for its label. A panel
         * draws with its own color. */
#if MG_USE_PANEL
        if (mg_is_panel(obj)) mg_panel_set_color(obj, c);
        else
#endif
            s->style.accent = s->style.accent_hover = c;
    }
#if MG_USE_PANEL && MG_CFG_PANEL_NONE
    else if (mg_is_panel(obj)) {
        /* `bg="none"`: the panel draws no fill, border, or shadow, and still clips and lays out
         * its children. With the core switch off, "none" is not a color and the value is ignored. */
        const char *bg = mg_rt_attr(a, "bg");
        if (bg && !strcmp(bg, "none")) mg_panel_set_box(obj, false);
    }
#endif
    if (mg_rt_parse_color(mg_rt_attr(a, "color"), &c)) {
        s->style.text = c;
#if MG_USE_BUTTON
        if (mg_is_button(obj)) s->style.surface = c;       /* a button draws its label in `surface` */
#endif
    }
    s->style.radius = mg_rt_attr_u8(a, "radius", s->style.radius);
#if MG_CFG_BORDER
    s->style.border = mg_rt_attr_u8(a, "border", s->style.border);
    s->style.border_color = mg_rt_attr_color(a, "border-color", s->style.border ? s->style.text : 0);
#endif
#if MG_CFG_SHADOW
    if (mg_rt_attr(a, "shadow")) {
        s->style.shadow = mg_rt_attr_u8(a, "shadow", 0);
        s->style.shadow_dy = 2;
        s->style.shadow_alpha = 90;
        s->style.shadow_color = 0;
    }
#endif
    mg_obj_set_style(obj, &s->style);
    return true;
}
#endif

/* Position, size, and the properties that every element has */
static bool apply_common(struct mg_rt_load *L, mg_obj_t *obj, mg_obj_t *parent, const mg_rt_attrs_t *a,
                         uint8_t *fixed)
{
    mg_rect_t pr = mg_obj_screen_rect(parent);
    mg_rect_t r = mg_obj_screen_rect(obj);
    int v;
    const char *s;
    int x = obj->rect.x, y = obj->rect.y, w = r.w, h = r.h;
    *fixed = 0;
    if ((s = mg_rt_attr(a, "x")) && dimension(s, pr.w, &v)) x = v;
    if ((s = mg_rt_attr(a, "y")) && dimension(s, pr.h, &v)) y = v;
    if ((s = mg_rt_attr(a, "w")) && dimension(s, pr.w, &v)) { w = v; *fixed |= MG_RT_FIXED_W; }
    if ((s = mg_rt_attr(a, "h")) && dimension(s, pr.h, &v)) { h = v; *fixed |= MG_RT_FIXED_H; }
    mg_obj_set_pos(obj, (int16_t)x, (int16_t)y);
    mg_obj_set_size(obj, (int16_t)w, (int16_t)h);

    if (mg_rt_attr_bool(a, "hidden", false)) mg_obj_set_hidden(obj, true);
    if (mg_rt_attr_bool(a, "disabled", false)) mg_obj_set_enabled(obj, false);
#if MG_CFG_OPACITY
    if ((s = mg_rt_attr(a, "opacity")) && dimension(s, 255, &v)) mg_obj_set_opacity(obj, (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v));
#endif
    if (g_resolve && (s = mg_rt_attr(a, "font"))) {
        const mg_font_t *f = (const mg_font_t *)g_resolve('f', s, g_resolve_user);
        if (f) mg_obj_set_font(obj, f);
    }
#if MG_RT_IDS
    if ((s = mg_rt_attr(a, "id")) && *s) {
        id_blk_t *e = (id_blk_t *)mg_malloc(sizeof *e + strlen(s));
        if (!e) return set_error(L, MG_RT_E_MEMORY, "id");
        e->obj = obj;
        copy_str(e->id, s, strlen(s) + 1);
        e->next = L->doc->ids;
        L->doc->ids = e;
    }
#endif
#if MG_RT_HANDLERS
    if (!attach_handlers(L->doc, obj, a)) return set_error(L, MG_RT_E_MEMORY, "handler");
#endif
#if MG_USE_FLEX
    /* a child of a flex container: grow, margin, and its own alignment */
    if (mg_is_flex(parent) && (mg_rt_attr(a, "grow") || mg_rt_attr(a, "margin") || mg_rt_attr(a, "self"))) {
        static const char *const names[] = { "start", "center", "end", "stretch" };
        uint8_t self = MG_FLEX_SELF_AUTO;
        s = mg_rt_attr(a, "self");
        for (uint8_t i = 0; s && i < 4; i++)
            if (!strcmp(s, names[i])) self = i;
        mg_flex_item(obj, mg_rt_attr_u8(a, "grow", 0), mg_rt_attr_u8(a, "margin", 0), self);
    }
#endif
#if MG_USE_GRID
    /* a child of a grid: its cell, its span, and how it sits in them */
    if (mg_is_grid(parent) && (mg_rt_attr(a, "row") || mg_rt_attr(a, "col"))) {
        static const char *const names[] = { "fill", "center", "left", "right", "top", "bottom",
                                             "top-left", "top-right", "bottom-left", "bottom-right" };
        mg_align_t align = MG_ALIGN_FILL;
        s = mg_rt_attr(a, "cell");
        for (uint8_t i = 0; s && i < 10; i++)
            if (!strcmp(s, names[i])) align = (mg_align_t)i;
        mg_grid_place_span(obj, mg_rt_attr_u8(a, "row", 0), mg_rt_attr_u8(a, "col", 0),
                           (uint8_t)mg_rt_attr_range(a, "row-span", 1, 1, 255), (uint8_t)mg_rt_attr_range(a, "col-span", 1, 1, 255), align);
    }
#endif
#if MG_RT_STYLE_ATTRS && MG_CFG_OBJ_STYLE
#if MG_RT_CLASSES
    mg_xml_attr_t merged[MG_RT_MERGED_MAX];
    mg_rt_attrs_t ma = { merged, merge_rules(L->doc, L->cur_tag, a, merged) };
    if (!apply_style(L->doc, obj, &ma)) return set_error(L, MG_RT_E_MEMORY, "style");
#else
    if (!apply_style(L->doc, obj, a)) return set_error(L, MG_RT_E_MEMORY, "style");
#endif
#endif
    return true;
}

#if MG_RT_SCRIPTS || MG_RT_CLASSES
/* Adds script text to the buffer, which grows by doubling up to the limit */
static bool script_append(struct mg_rt_load *L, const char *text, size_t len)
{
    if (L->script_len + len + 1 > L->script_cap) {
        size_t cap = L->script_cap ? L->script_cap : 256;
        while (cap < L->script_len + len + 1) cap *= 2;
        if (cap > MG_RT_SCRIPT_MAX + 1) cap = MG_RT_SCRIPT_MAX + 1;
        if (L->script_len + len + 1 > cap) return set_error(L, MG_RT_E_MEMORY, "script");
        char *grown = (char *)mg_malloc(cap);
        if (!grown) return set_error(L, MG_RT_E_MEMORY, "script");
        if (L->script_len) memcpy(grown, L->script, L->script_len);
        mg_free(L->script);
        L->script = grown;
        L->script_cap = cap;
    }
    memcpy(L->script + L->script_len, text, len);
    L->script_len += len;
    L->script[L->script_len] = 0;
    return true;
}

#if MG_RT_SCRIPTS
static bool script_finish(struct mg_rt_load *L)
{
    mg_rt_doc_t *doc = L->doc;
    size_t len = L->script_len;
    script_blk_t *s = (script_blk_t *)mg_malloc(sizeof *s + len);
    if (!s) return set_error(L, MG_RT_E_MEMORY, "script");
    s->next = NULL;
    copy_str(s->type, L->script_type, sizeof s->type);
    if (len) memcpy(s->source, L->script, len);
    s->source[len] = 0;
    if (doc->scripts_tail) doc->scripts_tail->next = s; else doc->scripts = s;
    doc->scripts_tail = s;
    mg_free(L->script);
    L->script = NULL;
    L->script_len = L->script_cap = 0;
    L->in_script = false;
    return true;
}
#endif

#if MG_RT_CLASSES
/* Adds one rule for one selector */
static bool add_rule(struct mg_rt_load *L, const char *sel, size_t sel_len, const rule_blk_t *decls)
{
    if (!sel_len || sel_len >= sizeof decls->sel) return true;
    rule_blk_t *r = (rule_blk_t *)doc_alloc(L->doc, sizeof *r);
    if (!r) return set_error(L, MG_RT_E_MEMORY, "style");
    r->n = decls->n;
    memcpy(r->decl, decls->decl, sizeof r->decl);
    memcpy(r->sel, sel, sel_len);
    r->sel[sel_len] = 0;
    r->next = NULL;
    if (L->doc->rules_tail) L->doc->rules_tail->next = r; else L->doc->rules = r;
    L->doc->rules_tail = r;
    return true;
}

static char *trim(char *s, char **end_out)
{
    char *e = s + strlen(s);
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) e--;
    *end_out = e;
    return s;
}

/* Parses the text of a style element: `selector, selector { key: value; ... }`.
 * A rule that it can't read is skipped, like a rule that CSS can't read. */
static bool style_finish(struct mg_rt_load *L)
{
    char *p = L->script;
    bool ok = true;
    while (ok && p && *p) {
        char *open = strchr(p, '{');
        char *close = open ? strchr(open, '}') : NULL;
        if (!close) break;
        *open = 0;
        *close = 0;
        rule_blk_t decls;
        memset(&decls, 0, sizeof decls);
        char *d = open + 1;
        while (*d && decls.n < MG_RT_RULE_DECLS) {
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
        char *s = p;                                /* the selectors, separated by commas */
        for (;;) {
            char *comma = strchr(s, ',');
            if (comma) *comma = 0;
            char *se;
            char *sel = trim(s, &se);
            ok = add_rule(L, sel, (size_t)(se - sel), &decls);
            if (!comma || !ok) break;
            s = comma + 1;
        }
        p = close + 1;
    }
    mg_free(L->script);
    L->script = NULL;
    L->script_len = L->script_cap = 0;
    L->in_script = false;
    L->collect = 0;
    return ok;
}

/* Builds the attributes that an element gets: its own first, then the
 * declarations of the class rules, and last those of the tag rules. The first
 * match wins, so an inline attribute beats a class, and a class beats a tag. */
static uint8_t merge_rules(const mg_rt_doc_t *doc, const char *tag, const mg_rt_attrs_t *a,
                           mg_xml_attr_t *out)
{
    uint8_t n = 0;
    const char *cls = mg_rt_attr(a, "class");
    for (uint8_t i = 0; i < a->count; i++) out[n++] = a->list[i];
    if (!doc->rules) return n;
    for (int pass = 0; pass < 2; pass++) {
        /* rules later in the sheet win, so walk the list and keep a stack */
        const rule_blk_t *hit[8];
        int nh = 0;
        for (const rule_blk_t *r = doc->rules; r; r = r->next) {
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
            if (match) {
                if (nh == 8) { for (int k = 1; k < 8; k++) hit[k - 1] = hit[k]; nh--; }
                hit[nh++] = r;
            }
        }
        for (int h = nh - 1; h >= 0; h--)
            for (uint8_t j = 0; j < hit[h]->n && n < MG_RT_MERGED_MAX; j++) {
                out[n].name = hit[h]->decl[j].key;
                out[n].value = hit[h]->decl[j].val;
                n++;
            }
    }
    return n;
}
#endif
#endif

static bool on_start(void *user, const char *name, const mg_xml_attr_t *attrs, uint8_t count)
{
    struct mg_rt_load *L = (struct mg_rt_load *)user;
    mg_rt_attrs_t a = { attrs, count };
    mg_obj_t *parent = L->depth ? L->stack[L->depth - 1].obj : (L->base ? L->base : L->doc->root);
#if MG_RT_SCRIPTS || MG_RT_CLASSES
    if (L->in_script) return set_error(L, MG_RT_E_TAG, name);       /* no elements inside a script */
    bool is_script = false, is_style = false;
#if MG_RT_SCRIPTS
    is_script = !strcmp(name, "script");
#endif
#if MG_RT_CLASSES
    is_style = !strcmp(name, "style");
#endif
    if ((is_script || is_style) && L->fragment) return set_error(L, MG_RT_E_TAG, name);   /* not in a fragment */
    if (is_script || is_style) {
        const char *type = mg_rt_attr(&a, "type");
        copy_str(L->script_type, type && *type ? type : "micropython", sizeof L->script_type);
        L->in_script = true;
        L->collect = is_style ? 2 : 1;
        L->stack[L->depth].obj = parent;
        L->stack[L->depth].tag = NULL;
        L->stack[L->depth].fixed = 0;
        L->depth++;
        return true;
    }
#endif
    const mg_rt_tag_t *tag = find_tag(name);
    if (!tag) return set_error(L, MG_RT_E_TAG, name);
    g_creating = L->doc;
    mg_obj_t *obj = tag->create(parent, &a);
    g_creating = NULL;
    if (!obj) return set_error(L, MG_RT_E_ATTR, name);
    uint8_t fixed;
#if MG_RT_CLASSES
    L->cur_tag = name;
#endif
    if (!apply_common(L, obj, parent, &a, &fixed)) return false;
    L->stack[L->depth].obj = obj;
    L->stack[L->depth].tag = tag;
    L->stack[L->depth].fixed = fixed;
    L->depth++;
    L->text_len = 0;
    return true;
}

static bool on_text(void *user, const char *text, uint16_t len)
{
    struct mg_rt_load *L = (struct mg_rt_load *)user;
#if MG_RT_SCRIPTS || MG_RT_CLASSES
    if (L->in_script) return script_append(L, text, len);
#endif
    if (!L->depth || !L->stack[L->depth - 1].tag->text) return true;
    for (uint16_t i = 0; i < len; i++) {
        char c = text[i];
        bool space = c == ' ' || c == '\t' || c == '\r' || c == '\n';
        if (space && (!L->text_len || L->text[L->text_len - 1] == ' ')) continue;
        if (L->text_len < MG_RT_TEXT_MAX - 1) L->text[L->text_len++] = space ? ' ' : c;
    }
    return true;
}

static bool on_end(void *user, const char *name)
{
    struct mg_rt_load *L = (struct mg_rt_load *)user;
    (void)name;
    if (!L->depth) return true;
    const frame_t *f = &L->stack[--L->depth];
#if MG_RT_SCRIPTS || MG_RT_CLASSES
    if (!f->tag) {
#if MG_RT_CLASSES
        if (L->collect == 2) return style_finish(L);
#endif
#if MG_RT_SCRIPTS
        return script_finish(L);
#else
        return true;
#endif
    }
#endif
    if (f->tag->text && L->text_len) {
        if (L->text[L->text_len - 1] == ' ') L->text_len--;
        L->text[L->text_len] = 0;
        f->tag->text(f->obj, L->text, f->fixed);
    }
    L->text_len = 0;
    return true;
}

static const mg_xml_handler_t k_handler = { on_start, on_end, on_text };

/* ------------------------------------------------------------------ loading */

mg_rt_load_t *mg_rt_begin(mg_obj_t *parent)
{
    mg_rect_t pr;
    if (!parent) return NULL;
    struct mg_rt_load *L = (struct mg_rt_load *)mg_malloc(sizeof *L);
    if (!L) return NULL;
    memset(L, 0, sizeof *L);
    L->doc = (mg_rt_doc_t *)mg_malloc(sizeof *L->doc);
    if (!L->doc) { mg_free(L); return NULL; }
    memset(L->doc, 0, sizeof *L->doc);
    L->doc->root = mg_obj_new(parent, &mg_plain_class, sizeof(mg_obj_t));
    if (!L->doc->root) { mg_free(L->doc); mg_free(L); return NULL; }
    L->doc->live_next = g_live;
    g_live = L->doc;
    pr = mg_obj_screen_rect(parent);
    mg_obj_set_size(L->doc->root, pr.w, pr.h);
#if MG_RT_XML
    mg_xml_init(&L->xml, &k_handler, L);
#endif
    return L;
}

#if MG_RT_XML
bool mg_rt_feed(mg_rt_load_t *L, const char *data, size_t len)
{
    if (!L || L->error.status) return false;
    if (!mg_xml_feed(&L->xml, data, len)) {
        if (!L->error.status) L->error.status = MG_RT_E_XML;     /* a handler's own error wins */
        L->error.xml = L->xml.error;
        L->error.line = L->xml.line;
        return false;
    }
    return true;
}
#endif

void mg_rt_abort(mg_rt_load_t *L)
{
    if (!L) return;
#if MG_RT_SCRIPTS || MG_RT_CLASSES
    mg_free(L->script);
#endif
    mg_rt_unload(L->doc);
    mg_free(L);
}

mg_rt_doc_t *mg_rt_end(mg_rt_load_t *L, mg_rt_error_t *error)
{
    mg_rt_doc_t *doc = NULL;
    if (!L) return NULL;
#if MG_RT_XML
    /* a parser that got no input, as for a compiled screen, finishes cleanly */
    if (!L->error.status && !mg_xml_finish(&L->xml)) {
        L->error.status = MG_RT_E_XML;
        L->error.xml = L->xml.error;
        L->error.line = L->xml.line;
    }
#endif
#if MG_RT_SCRIPTS || MG_RT_CLASSES
    mg_free(L->script);
    L->script = NULL;
#endif
    if (L->error.status) {
        if (error) *error = L->error;
        mg_rt_unload(L->doc);
        mg_free(L);
        return NULL;
    }
    doc = L->doc;
    mg_obj_invalidate(doc->root);
#if MG_RT_SCRIPTS
    /* Scripts run after the whole tree exists. One that fails doesn't stop the
     * others or the document, but the error says so. */
    if (g_engine && g_engine->run)
        for (script_blk_t *s = doc->scripts; s; s = s->next)
            if (!g_engine->run(g_engine_user, s->type, s->source, doc)) {
                L->error.status = MG_RT_E_SCRIPT;
                copy_str(L->error.tag, "script", sizeof L->error.tag);
            }
    while (doc->scripts) { script_blk_t *n = doc->scripts->next; mg_free(doc->scripts); doc->scripts = n; }
    doc->scripts_tail = NULL;
#endif
    if (error) *error = L->error;
    mg_free(L);
    return doc;
}

#if MG_RT_XML
mg_rt_doc_t *mg_rt_load(mg_obj_t *parent, const char *xml, size_t len, mg_rt_error_t *error)
{
    mg_rt_load_t *L = mg_rt_begin(parent);
    if (!L) {
        if (error) { memset(error, 0, sizeof *error); error->status = MG_RT_E_MEMORY; }
        return NULL;
    }
    mg_rt_feed(L, xml, len);
    return mg_rt_end(L, error);
}

mg_rt_doc_t *mg_rt_load_asset(mg_obj_t *parent, const mg_asset_t *asset, uint32_t size, mg_rt_error_t *error)
{
    char chunk[64];
    mg_rt_load_t *L = mg_rt_begin(parent);
    if (!L || !asset) {
        if (L) mg_rt_abort(L);
        if (error) { memset(error, 0, sizeof *error); error->status = MG_RT_E_MEMORY; }
        return NULL;
    }
    for (uint32_t off = 0; off < size; off += sizeof chunk) {
        uint32_t n = size - off < sizeof chunk ? size - off : (uint32_t)sizeof chunk;
        mg_asset_read(asset, off, chunk, n);
        if (!mg_rt_feed(L, chunk, n)) break;
    }
    return mg_rt_end(L, error);
}
#endif

#if MG_RT_BINARY
/* A compiled screen is what the parser would report, saved as records: 1 byte
 * of kind, 2 of length, and the data. `rt/tools/mg_screen_write.c` makes it. */
#define SCREEN_START 1          /* count, the tag, and `count` pairs of name and value; each string ends with a zero */
#define SCREEN_TEXT  2
#define SCREEN_END   3
#define SCREEN_HEADER 16        /* "MGV1", version, 3 spare bytes, size, CRC of the records */

static uint32_t screen_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* The next string of a record, or NULL if the record ends first */
static const char *screen_string(const char **at, const char *end)
{
    const char *s = *at, *zero = (const char *)memchr(s, 0, (size_t)(end - s));
    if (!zero) return NULL;
    *at = zero + 1;
    return s;
}

/* Gives one record to the handlers that the XML parser calls. Returns false if
 * the record is damaged, or if a handler stops the load. */
static bool screen_record(struct mg_rt_load *L, uint8_t kind, const char *data, uint16_t len)
{
    if (kind == SCREEN_TEXT) return k_handler.text(L, data, len);
    if (kind == SCREEN_END) return L->depth && k_handler.end(L, "");
    if (kind != SCREEN_START || !len) return false;
    mg_xml_attr_t attrs[MG_XML_ATTR_MAX];
    const char *at = data + 1, *end = data + len, *name = screen_string(&at, end);
    uint8_t count = (uint8_t)data[0];
    /* the parser limits these two, so the handlers don't check them */
    if (!name || count > MG_XML_ATTR_MAX || L->depth >= MG_XML_DEPTH_MAX) return false;
    for (uint8_t i = 0; i < count; i++) {
        attrs[i].name = screen_string(&at, end);
        attrs[i].value = attrs[i].name ? screen_string(&at, end) : NULL;
        if (!attrs[i].value) return false;
    }
    return k_handler.start(L, name, attrs, count);
}

mg_rt_doc_t *mg_rt_load_screen(mg_obj_t *parent, const mg_asset_t *asset, uint32_t size, mg_rt_error_t *error)
{
    char data[MG_XML_BUF_MAX + 1];
    uint8_t h[SCREEN_HEADER];
    struct mg_rt_load *L = asset ? mg_rt_begin(parent) : NULL;
    if (!L) {
        if (error) { memset(error, 0, sizeof *error); error->status = MG_RT_E_MEMORY; }
        return NULL;
    }
    bool ok = size >= SCREEN_HEADER;
    if (ok) {
        mg_asset_read(asset, 0, h, SCREEN_HEADER);
        ok = !memcmp(h, "MGV1", 4) && h[4] == 1 && screen_u32(h + 8) == size;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t off = SCREEN_HEADER; ok && off < size;) {
        uint8_t r[3];
        uint16_t len = 0;
        ok = size - off >= sizeof r;
        if (ok) {
            mg_asset_read(asset, off, r, sizeof r);
            len = (uint16_t)(r[1] | (r[2] << 8));
            ok = len <= sizeof data && len <= size - off - sizeof r;
        }
        if (!ok) break;
        if (len) mg_asset_read(asset, off + (uint32_t)sizeof r, data, len);
        for (uint32_t i = 0; i < sizeof r + len; i++) {
            crc ^= i < sizeof r ? r[i] : (uint8_t)data[i - sizeof r];
            for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
        off += (uint32_t)sizeof r + len;
        ok = screen_record(L, r[0], data, len);
    }
    if (L->error.status) return mg_rt_end(L, error);        /* a tag said what is wrong */
    /* check before `mg_rt_end()`, which runs the scripts */
    if (!ok || L->depth || ~crc != screen_u32(h + 12)) {
        mg_rt_abort(L);
        if (error) { memset(error, 0, sizeof *error); error->status = MG_RT_E_READ; }
        return NULL;
    }
    return mg_rt_end(L, error);
}
#endif

const char *mg_rt_error_text(const mg_rt_error_t *e)
{
    switch (e->status) {
    case MG_RT_OK: return "ok";
#if MG_RT_XML
    case MG_RT_E_XML: return mg_xml_error_text(e->xml);
#else
    case MG_RT_E_XML: return "bad XML";
#endif
    case MG_RT_E_TAG: return "unknown element";
    case MG_RT_E_MEMORY: return "out of memory";
    case MG_RT_E_ATTR: return "an attribute is missing or not usable";
    case MG_RT_E_READ: return "storage failed";
    case MG_RT_E_SCRIPT: return "a script failed";
    }
    return "unknown error";
}

/* ------------------------------------------------------- changing a document */

/* Returns the loaded document that holds `o`, or NULL */
static mg_rt_doc_t *owner_of(const mg_obj_t *o)
{
    for (; o; o = o->parent)
        for (mg_rt_doc_t *d = g_live; d; d = d->live_next)
            if (d->root == o) return d;
    return NULL;
}

#if MG_RT_IDS
/* Forgets the ids of an element and of everything under it */
static void purge_ids(mg_rt_doc_t *doc, const mg_obj_t *o)
{
    for (const mg_obj_t *c = o->child; c; c = c->next) purge_ids(doc, c);
    for (id_blk_t **p = &doc->ids; *p;) {
        if ((*p)->obj == o) { id_blk_t *dead = *p; *p = dead->next; mg_free(dead); }
        else p = &(*p)->next;
    }
}
#endif

#if MG_RT_XML
static mg_obj_t *last_child(const mg_obj_t *o)
{
    mg_obj_t *c = o->child;
    while (c && c->next) c = c->next;
    return c;
}

bool mg_rt_append(const char *parent_id, const char *xml, size_t len, mg_rt_error_t *error)
{
    mg_obj_t *parent = NULL;
    if (parent_id && *parent_id) parent = mg_rt_find_any(parent_id);
    else if (g_live) parent = g_live->root;
    return mg_rt_append_to(parent, xml, len, error);
}

bool mg_rt_append_to(mg_obj_t *parent, const char *xml, size_t len, mg_rt_error_t *error)
{
    mg_rt_error_t scratch;
    if (!error) error = &scratch;
    memset(error, 0, sizeof *error);
    mg_rt_doc_t *doc = owner_of(parent);
    if (!doc) { error->status = MG_RT_E_ATTR; copy_str(error->tag, "parent", sizeof error->tag); return false; }

    struct mg_rt_load *L = (struct mg_rt_load *)mg_malloc(sizeof *L);
    if (!L) { error->status = MG_RT_E_MEMORY; return false; }
    memset(L, 0, sizeof *L);
    L->doc = doc;
    L->base = parent;
    L->fragment = true;
    mg_xml_init(&L->xml, &k_handler, L);
    mg_obj_t *before = last_child(parent);

    bool ok = mg_xml_feed(&L->xml, xml, len) && mg_xml_finish(&L->xml);
    if (!ok && !L->error.status) {
        L->error.status = MG_RT_E_XML;
        L->error.xml = L->xml.error;
        L->error.line = L->xml.line;
    }
    if (L->error.status) {
        /* Take back what the fragment added, so that a failure changes nothing */
        mg_obj_t *c = before ? before->next : parent->child;
        while (c) {
            mg_obj_t *next = c->next;
#if MG_RT_IDS
            purge_ids(doc, c);
#endif
            mg_obj_delete(c);
            c = next;
        }
        ok = false;
    } else {
        mg_obj_invalidate(parent);
    }
    *error = L->error;
#if MG_RT_SCRIPTS || MG_RT_CLASSES
    mg_free(L->script);
#endif
    mg_free(L);
    return ok;
}
#endif

bool mg_rt_remove_obj(mg_obj_t *o)
{
    mg_rt_doc_t *doc = owner_of(o);
    if (!o || !doc || doc->root == o) return false;         /* a document's root goes with unload */
#if MG_RT_IDS
    purge_ids(doc, o);
#endif
    mg_obj_delete(o);
    return true;
}

bool mg_rt_remove(const char *id)
{
    return mg_rt_remove_obj((id && *id) ? mg_rt_find_any(id) : NULL);
}

#if MG_RT_HANDLERS
#if MG_RT_WATCH
bool mg_rt_watch(mg_obj_t *obj)
{
    mg_rt_doc_t *doc = owner_of(obj);
    handler_blk_t *h;
    if (!doc) return false;
    if (obj->cb == trampoline) return true;                 /* it has handlers already */
    if (obj->cb) return false;                              /* the firmware's own callback */
    h = (handler_blk_t *)doc_alloc(doc, sizeof *h);
    if (!h) return false;
    h->name[0] = h->name[1] = h->name[2] = NULL;
    mg_obj_set_callback(obj, trampoline, h);
    return true;
}
#endif

bool mg_rt_on(mg_obj_t *obj, mg_event_t ev, const char *function)
{
    mg_rt_doc_t *doc = owner_of(obj);
    const handler_blk_t *old = (obj && obj->cb == trampoline) ? (const handler_blk_t *)obj->user : NULL;
    size_t total;
    handler_blk_t *h;
    char *p;
    if (!doc || ev > MG_EV_SUBMIT || !function || !*function) return false;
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
    mg_obj_set_callback(obj, trampoline, h);
    return true;
}
#endif

void mg_rt_tick(uint32_t ms)
{
#if MG_RT_SCRIPTS && MG_RT_TIMERS
    mg_rt_timers_run(ms);
#endif
#if MG_RT_PAGES
    mg_rt_poll();
#endif
#if MG_RT_SCRIPTS
    if (g_engine && g_engine->tick) g_engine->tick(g_engine_user, ms);
#endif
    (void)ms;
}

#if MG_RT_IDS
void mg_rt_each_id(const mg_rt_doc_t *doc, void (*fn)(const char *id, mg_obj_t *obj, void *user), void *user)
{
    for (const id_blk_t *e = doc->ids; e; e = e->next) fn(e->id, e->obj, user);
}
#endif
