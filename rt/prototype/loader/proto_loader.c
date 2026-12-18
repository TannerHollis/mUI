/* The study prototype of a smaller screen loader. See proto_loader.h and
 * docs/LOADER_STUDY.md.
 *
 * Both formats start with a 16-byte head: "MUV2", the format, 3 bytes of
 * needs, the size, and 4 reserved bytes.
 *
 * Format 1, records: one record per element.
 *   u16 length, u8 tag, u8 up (parents to close first), u16 flags,
 *   i16 x, y, w, h, the tag's arguments, then the parts that the flags name,
 *   in this order: style, id, handlers, touch, opacity, font, place.
 * Format 2, operations: u8 code, u8 length, and the data. An element is NEW,
 * its parts, its children, and END.
 *
 * Studio checks everything, so the device checks only the head, the tag
 * number, and memory. */
#include <string.h>

#include "proto_loader.h"

typedef struct blk { struct blk *next; } blk_t;
typedef struct id_blk { struct id_blk *next; mui_obj_t *obj; char id[1]; } id_blk_t;
typedef struct { blk_t b; const char *name[3]; char text[1]; } hand_blk_t;
typedef struct { blk_t b; mui_style_t style; } style_blk_t;

struct proto_doc { mui_obj_t *root; blk_t *blocks; id_blk_t *ids; };

/* the flags of format 1; FLAGS of format 2 uses the first two */
#define F_HIDDEN   0x0001
#define F_DISABLED 0x0002
#define F_STYLE    0x0004
#define F_ID       0x0008
#define F_HANDLERS 0x0010
#define F_TOUCH    0x0020
#define F_OPACITY  0x0040
#define F_FONT     0x0080
#define F_RECT_SHIFT 8          /* bits 8 to 11: which of x, y, w, h to apply */
#define F_PLACE    0x1000

/* the fields of a style, in this order */
#define S_ACCENT   0x01         /* accent and accent_hover */
#define S_PANEL    0x02         /* the panel's own color */
#define S_TEXT     0x04
#define S_SURFACE  0x08
#define S_RADIUS   0x10
#define S_BORDER   0x20         /* width, then color */
#define S_SHADOW   0x40

enum { OP_NEW = 1, OP_RECT, OP_FLAGS, OP_STYLE, OP_ID, OP_HANDLERS, OP_END, OP_TOUCH, OP_OPACITY, OP_FONT, OP_PLACE };

static const proto_tag_t *const *g_tags;
static uint8_t g_ntags;
static const proto_handler_t *g_table;
static uint8_t g_ntable;
static proto_resolve_t g_resolve;

void proto_register(const proto_tag_t *const *tags, uint8_t count) { g_tags = tags; g_ntags = count; }
void proto_set_handlers(const proto_handler_t *table, uint8_t count) { g_table = table; g_ntable = count; }
void proto_set_resolver(proto_resolve_t resolve) { g_resolve = resolve; }

static void *doc_alloc(proto_doc_t *d, size_t size)
{
    blk_t *b = (blk_t *)mui_malloc(size);
    if (!b) return NULL;
    b->next = d->blocks;
    d->blocks = b;
    return b;
}

static void run_handler(mui_obj_t *obj, mui_event_t ev, void *user)
{
    const hand_blk_t *h = (const hand_blk_t *)user;
    if (ev >= 3 || !h->name[ev]) return;
    for (uint8_t i = 0; i < g_ntable; i++)
        if (!strcmp(g_table[i].name, h->name[ev])) { g_table[i].cb(obj, ev, NULL); return; }
}

static int16_t rd16(const uint8_t *p) { return (int16_t)(p[0] | (p[1] << 8)); }

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* The parts of an element. Each returns the byte after what it read, or NULL
 * when memory runs out. */

/* `all`: format 1 stores the four values always, and the mask says which apply */
static void put_rect(mui_obj_t *o, unsigned mask, const uint8_t *p, bool all)
{
    mui_rect_t r = mui_obj_screen_rect(o);
    int16_t v[4] = { o->rect.x, o->rect.y, r.w, r.h };
    for (unsigned i = 0; i < 4; i++)
        if (all || (mask >> i) & 1u) {
            if ((mask >> i) & 1u) v[i] = rd16(p);
            p += 2;
        }
    mui_obj_set_pos(o, v[0], v[1]);
    mui_obj_set_size(o, v[2], v[3]);
}

static void put_flags(mui_obj_t *o, unsigned flags)
{
    if (flags & F_HIDDEN) mui_obj_set_hidden(o, true);
    if (flags & F_DISABLED) mui_obj_set_enabled(o, false);
}

#if MUI_CFG_OBJ_STYLE
static const uint8_t *put_style(proto_doc_t *d, mui_obj_t *o, const uint8_t *p)
{
    style_blk_t *s = (style_blk_t *)doc_alloc(d, sizeof *s);
    unsigned m = *p++;
    if (!s) return NULL;
    s->style = *mui_obj_style(o);                   /* inherit, then change */
    if (m & S_ACCENT) { s->style.accent = s->style.accent_hover = rd32(p); p += 4; }
#if MUI_USE_PANEL
    if (m & S_PANEL) { mui_panel_set_color(o, rd32(p)); p += 4; }
#endif
    if (m & S_TEXT) { s->style.text = rd32(p); p += 4; }
    if (m & S_SURFACE) { s->style.surface = rd32(p); p += 4; }
    if (m & S_RADIUS) s->style.radius = *p++;
#if MUI_CFG_BORDER
    if (m & S_BORDER) { s->style.border = *p++; s->style.border_color = rd32(p); p += 4; }
#endif
#if MUI_CFG_SHADOW
    if (m & S_SHADOW) { s->style.shadow = *p++; s->style.shadow_dy = 2; s->style.shadow_alpha = 90; s->style.shadow_color = 0; }
#endif
    mui_obj_set_style(o, &s->style);
    return p;
}
#endif

static const uint8_t *put_id(proto_doc_t *d, mui_obj_t *o, const uint8_t *p)
{
    size_t n = strlen((const char *)p) + 1;
    id_blk_t *e = (id_blk_t *)mui_malloc(sizeof *e + n);
    if (!e) return NULL;
    e->obj = o;
    memcpy(e->id, p, n);
    e->next = d->ids;
    d->ids = e;
    return p + n;
}

/* three names, in the order click, change, submit; an empty one is no handler */
static const uint8_t *put_handlers(proto_doc_t *d, mui_obj_t *o, const uint8_t *p)
{
    const uint8_t *q = p;
    for (int i = 0; i < 3; i++) q += strlen((const char *)q) + 1;
    hand_blk_t *h = (hand_blk_t *)doc_alloc(d, sizeof *h + (size_t)(q - p));
    if (!h) return NULL;
    memcpy(h->text, p, (size_t)(q - p));
    const char *t = h->text;
    for (int i = 0; i < 3; i++) { h->name[i] = *t ? t : NULL; t += strlen(t) + 1; }
    mui_obj_set_callback(o, run_handler, h);
    return q;
}

static const uint8_t *put_font(mui_obj_t *o, const uint8_t *p)
{
    const mui_font_t *f = g_resolve ? (const mui_font_t *)g_resolve('f', (const char *)p) : NULL;
    if (f) mui_obj_set_font(o, f);
    return p + strlen((const char *)p) + 1;
}

typedef struct {
    proto_doc_t *doc;
    mui_obj_t *stack[PROTO_DEPTH + 1];
    uint8_t tag[PROTO_DEPTH + 1];
    uint8_t depth;
} load_t;

/* A child's place in its parent, such as a flex item or a grid cell. The
 * parent's tag reads it, so only the containers that you register are linked. */
static const uint8_t *put_place(load_t *L, mui_obj_t *o, const uint8_t *p)
{
    const proto_tag_t *t = g_tags[L->tag[L->depth - 2]];
    return t->place ? t->place(o, p) : NULL;
}

/* Creates an element under the current parent, and makes it the current element */
static const uint8_t *make(load_t *L, uint8_t tag, const uint8_t *p)
{
    mui_obj_t *o = NULL;
    if (tag >= g_ntags || !g_tags[tag]) return NULL;     /* a tag that the firmware leaves out */
    p = g_tags[tag]->create(L->stack[L->depth - 1], p, &o);
    if (!o) return NULL;
    L->tag[L->depth] = tag;
    L->stack[L->depth++] = o;
    return p;
}

proto_doc_t *proto_load(mui_obj_t *parent, const mui_asset_t *asset, uint32_t size)
{
    uint8_t b[PROTO_BUF];
    load_t L;
    proto_doc_t *d = (proto_doc_t *)mui_malloc(sizeof *d);
    if (!d) return NULL;
    memset(d, 0, sizeof *d);
    d->root = mui_obj_new(parent, &mui_plain_class, sizeof(mui_obj_t));
    L.doc = d;
    L.stack[0] = d->root;
    L.depth = 1;
    mui_asset_read(asset, 0, b, 16);
    bool ok = d->root && !memcmp(b, "MUV2", 4) && b[4] == PROTO_FORMAT && rd32(b + 8) == size;
    if (ok) {
        mui_rect_t pr = mui_obj_screen_rect(parent);
        mui_obj_set_size(d->root, pr.w, pr.h);
    }
    for (uint32_t off = 16; ok && off < size;) {
#if PROTO_FORMAT == 1
        mui_asset_read(asset, off, b, 2);
        uint16_t len = (uint16_t)rd16(b);
        mui_asset_read(asset, off + 2, b, len - 2u);
        off += len;
        L.depth = (uint8_t)(L.depth - b[1]);
        unsigned flags = (unsigned)(b[2] | (b[3] << 8));
        const uint8_t *p = make(&L, b[0], b + 12);     /* the tag's arguments follow the fixed head */
        if (!p) { ok = false; break; }
        mui_obj_t *o = L.stack[L.depth - 1];
        put_rect(o, flags >> F_RECT_SHIFT, b + 4, true);
        put_flags(o, flags);
#if MUI_CFG_OBJ_STYLE
        if (p && (flags & F_STYLE)) p = put_style(d, o, p);
#endif
        if (p && (flags & F_ID)) p = put_id(d, o, p);
        if (p && (flags & F_HANDLERS)) p = put_handlers(d, o, p);
#if MUI_CFG_TOUCH_THROUGH
        if (p && (flags & F_TOUCH)) mui_obj_set_touch(o, (mui_touch_t)*p++);
#endif
#if MUI_CFG_OPACITY
        if (p && (flags & F_OPACITY)) mui_obj_set_opacity(o, *p++);
#endif
        if (p && (flags & F_FONT)) p = put_font(o, p);
        if (p && (flags & F_PLACE)) p = put_place(&L, o, p);
        ok = p != NULL;
#else
        mui_asset_read(asset, off, b, 2);
        uint8_t op = b[0], len = b[1];
        mui_asset_read(asset, off + 2, b, len);
        off += 2u + len;
        mui_obj_t *o = L.stack[L.depth - 1];
        const uint8_t *p = b;
        switch (op) {
        case OP_NEW: p = make(&L, p[0], p + 1); break;
        case OP_RECT: put_rect(o, *p, p + 1, false); break;
        case OP_FLAGS: put_flags(o, *p); break;
#if MUI_CFG_OBJ_STYLE
        case OP_STYLE: p = put_style(d, o, p); break;
#endif
        case OP_ID: p = put_id(d, o, p); break;
        case OP_HANDLERS: p = put_handlers(d, o, p); break;
        case OP_END: L.depth--; break;
#if MUI_CFG_TOUCH_THROUGH
        case OP_TOUCH: mui_obj_set_touch(o, (mui_touch_t)*p); break;
#endif
#if MUI_CFG_OPACITY
        case OP_OPACITY: mui_obj_set_opacity(o, *p); break;
#endif
        case OP_FONT: put_font(o, p); break;
        case OP_PLACE: p = put_place(&L, o, p); break;
        default: p = NULL;
        }
        ok = p != NULL;
#endif
    }
    if (!ok) { proto_unload(d); return NULL; }
    mui_obj_invalidate(d->root);
    return d;
}

void proto_unload(proto_doc_t *d)
{
    if (!d) return;
    mui_obj_delete(d->root);
    while (d->ids) { id_blk_t *n = d->ids->next; mui_free(d->ids); d->ids = n; }
    while (d->blocks) { blk_t *n = d->blocks->next; mui_free(d->blocks); d->blocks = n; }
    mui_free(d);
}

mui_obj_t *proto_find(const proto_doc_t *d, const char *id)
{
    for (const id_blk_t *e = d->ids; e; e = e->next)
        if (!strcmp(e->id, id)) return mui_obj_valid(e->obj) ? e->obj : NULL;
    return NULL;
}

/* ---------------------------------------------------------------- the tags */

/* a widget sizes itself to its text; RECT then sets the sizes that the screen fixes */
static void fit(mui_obj_t *o, int extra_w, int extra_h, const char *text)
{
    const mui_font_t *font = mui_obj_style(o)->font;
    mui_obj_set_size(o, (int16_t)(mui_text_width(font, text) + extra_w), (int16_t)(mui_font_height(font) + extra_h));
}

/* the theme's number, or 255 for none */
static const uint8_t *create_mui(mui_obj_t *parent, const uint8_t *args, mui_obj_t **out)
{
#if MUI_RT_THEME
    static void (*const themes[])(void) = { mui_style_light, mui_style_dark, mui_style_mono, mui_style_mui_light, mui_style_mui_dark };
    if (*args < 5) themes[*args]();
#endif
    mui_obj_t *o = mui_obj_new(parent, &mui_plain_class, sizeof(mui_obj_t));
    if (o) { mui_rect_t pr = mui_obj_screen_rect(parent); mui_obj_set_size(o, pr.w, pr.h); }
    *out = o;
    return args + 1;
}
const proto_tag_t proto_tag_mui = { create_mui, NULL };

static const uint8_t *create_panel(mui_obj_t *parent, const uint8_t *args, mui_obj_t **out)
{
    *out = mui_panel_create(parent);
#if MUI_CFG_PANEL_NONE
    if (*out && *args) mui_panel_set_box(*out, false);     /* bg="none" */
#endif
    return args + 1;
}
const proto_tag_t proto_tag_panel = { create_panel, NULL };

/* the text, the alignment, and the wrap */
static const uint8_t *create_label(mui_obj_t *parent, const uint8_t *args, mui_obj_t **out)
{
    const char *text = (const char *)args;
    args += strlen(text) + 1;
    mui_obj_t *o = mui_label_create(parent, text);
    if (o) {
        mui_label_set_align(o, (mui_text_align_t)args[0]);
        mui_label_set_wrap(o, (mui_wrap_t)args[1]);
        fit(o, 0, 0, text);
    }
    *out = o;
    return args + 2;
}
const proto_tag_t proto_tag_label = { create_label, NULL };

static const uint8_t *create_button(mui_obj_t *parent, const uint8_t *args, mui_obj_t **out)
{
    const char *text = (const char *)args;
    mui_obj_t *o = mui_button_create(parent, text);
    if (o) fit(o, 16, 8, text);
    *out = o;
    return args + strlen(text) + 1;
}
const proto_tag_t proto_tag_button = { create_button, NULL };

#if MUI_USE_FLEX
/* a flex item: grow, margin, and its own alignment */
static const uint8_t *place_flex(mui_obj_t *o, const uint8_t *p)
{
    mui_flex_item(o, p[0], p[1], p[2]);
    return p + 3;
}
static const uint8_t *create_row(mui_obj_t *parent, const uint8_t *args, mui_obj_t **out)
{
    *out = mui_flex_create(parent, MUI_FLEX_ROW);
    return args;
}
const proto_tag_t proto_tag_row = { create_row, place_flex };
#endif
