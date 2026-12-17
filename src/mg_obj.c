/* Object tree, drawing order, input routing and focus */
#include "mg_internal.h"

static void screen_draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r);
static const mg_class_t screen_class = { .draw = screen_draw };
const mg_class_t mg_plain_class = { 0 };

static mg_obj_t g_screen = { .cls = &screen_class };

/* Style presets. The mono preset uses two colors, and draws filled areas as
 * outlines where a fill would hide the content. */
#define STYLE_LIGHT { .background = MG_RGB(242, 244, 247), .surface = MG_RGB(255, 255, 255),      \
                      .control = MG_RGB(203, 208, 216), .accent = MG_RGB(45, 115, 235),           \
                      .accent_hover = MG_RGB(82, 141, 242), .text = MG_RGB(30, 36, 46),           \
                      .disabled = MG_RGB(214, 218, 224), .radius = 4 }
#define STYLE_DARK  { .background = MG_RGB(24, 26, 32), .surface = MG_RGB(38, 41, 50),            \
                      .control = MG_RGB(72, 77, 90), .accent = MG_RGB(66, 133, 244),              \
                      .accent_hover = MG_RGB(102, 159, 248), .text = MG_RGB(232, 235, 240),       \
                      .disabled = MG_RGB(70, 74, 84), .radius = 4 }
#define STYLE_MONO  { .background = MG_RGB(255, 255, 255), .surface = MG_RGB(255, 255, 255),      \
                      .control = MG_RGB(0, 0, 0), .accent = MG_RGB(0, 0, 0),                      \
                      .accent_hover = MG_RGB(0, 0, 0), .text = MG_RGB(0, 0, 0),                   \
                      .disabled = MG_RGB(0, 0, 0), .outline = true }

/* The mUI presets use the three colors of the mgui icon: cream, blue, and
 * magenta, with the blue and the magenta adjusted so that text on them is
 * readable. Blue and magenta have the same brightness, so a grayscale build
 * uses a gray for the hover color that stands apart from the accent. */
#if MG_CFG_FORMAT == MG_FMT_GRAY4 || MG_CFG_FORMAT == MG_FMT_GRAY8
#define MUI_HOVER_LIGHT MG_RGB(36, 36, 36)
#define MUI_HOVER_DARK  MG_RGB(215, 215, 215)
#else
#define MUI_HOVER_LIGHT MG_RGB(180, 36, 107)
#define MUI_HOVER_DARK  MG_RGB(240, 107, 171)
#endif
#define STYLE_MUI_LIGHT { .background = MG_RGB(253, 246, 227), .surface = MG_RGB(244, 236, 214),  \
                      .control = MG_RGB(217, 207, 180), .accent = MG_RGB(26, 109, 168),           \
                      .accent_hover = MUI_HOVER_LIGHT, .text = MG_RGB(28, 43, 51),                \
                      .disabled = MG_RGB(178, 171, 150), .radius = 6 }
#define STYLE_MUI_DARK  { .background = MG_RGB(14, 27, 34), .surface = MG_RGB(19, 35, 44),        \
                      .control = MG_RGB(43, 66, 78), .accent = MG_RGB(74, 168, 232),              \
                      .accent_hover = MUI_HOVER_DARK, .text = MG_RGB(242, 234, 211),              \
                      .disabled = MG_RGB(64, 86, 96), .radius = 6 }
#define STYLE_MONO_DARK   { .background = MG_RGB(0, 0, 0), .surface = MG_RGB(0, 0, 0),              \
                      .control = MG_RGB(255, 255, 255), .accent = MG_RGB(255, 255, 255),          \
                      .accent_hover = MG_RGB(255, 255, 255), .text = MG_RGB(255, 255, 255),       \
                      .disabled = MG_RGB(255, 255, 255), .outline = true }

#if MG_CFG_FORMAT == MG_FMT_MONO1
static mg_style_t g_style = STYLE_MONO;
#else
static mg_style_t g_style = STYLE_LIGHT;
#endif

static mg_obj_t *g_popup, *g_focus, *g_press, *g_hover;
static bool g_layout_dirty, g_down, g_editing;
static int16_t g_x, g_y, g_press_x, g_press_y;

#if MG_CFG_LONG_PRESS || MG_CFG_SWIPE
static mg_obj_t *g_gtarget;         /* the object under the finger, which may not take input */
#endif
#if MG_CFG_LONG_PRESS
static bool g_lp_armed, g_long;     /* waiting for a long press, and one has happened */
static uint32_t g_lp_ms;
#endif
#if MG_CFG_SWIPE
static uint32_t g_press_t;          /* the clock when the press started */
static mg_gesture_t g_gesture;
#endif
#if MG_CFG_MULTITOUCH
static bool g_down2;
static int16_t g_x2, g_y2;
static uint16_t g_pinch_d0;
static mg_pinch_t g_pinch;
static mg_obj_t *g_pinch_target;
#endif

/* Deleted objects stay linked, marked MG_F_DEAD, while an event handler runs,
 * because the handler's callers may still hold pointers to them. They are
 * freed once the outermost handler returns. */
static uint8_t g_depth;
static bool g_dead_pending, g_sweeping;
static void sweep(void);

static void enter(void) { g_depth++; }

static void leave(void)
{
    if (--g_depth == 0 && g_dead_pending && !g_sweeping) sweep();
}

static mg_obj_t *live(mg_obj_t *o) { return o && !(o->flags & MG_F_DEAD) ? o : NULL; }

static void screen_draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    (void)o;
    mg_draw_fill(c, r, g_style.background);
}

mg_style_t *mg_style(void) { return &g_style; }

static void apply_style(const mg_style_t *preset)
{
    const mg_font_t *font = g_style.font;
    g_style = *preset;
    g_style.font = font;
    mg_invalidate_all();
}

void mg_style_light(void) { static const mg_style_t s = STYLE_LIGHT; apply_style(&s); }
void mg_style_dark(void) { static const mg_style_t s = STYLE_DARK; apply_style(&s); }
void mg_style_mono(void) { static const mg_style_t s = STYLE_MONO; apply_style(&s); }
#if MG_CFG_FORMAT == MG_FMT_MONO1       /* two colors: black on white, and white on black */
void mg_style_mui_light(void) { mg_style_mono(); }
void mg_style_mui_dark(void) { static const mg_style_t s = STYLE_MONO_DARK; apply_style(&s); }
#else
void mg_style_mui_light(void) { static const mg_style_t s = STYLE_MUI_LIGHT; apply_style(&s); }
void mg_style_mui_dark(void) { static const mg_style_t s = STYLE_MUI_DARK; apply_style(&s); }
#endif
mg_obj_t *mg_screen(void) { return &g_screen; }
mg_obj_t *mg_focused(void) { return g_focus; }
void mg_request_layout(void) { g_layout_dirty = true; }

/* ---------------------------------------------------------------- helpers */

char *mg_strdup(const char *s)
{
    if (!s) s = "";
    size_t n = strlen(s) + 1;
    char *p = (char *)mg_malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

bool mg_is_disabled(const mg_obj_t *o)
{
    for (; o; o = o->parent)
        if (o->flags & MG_F_DISABLED) return true;
    return false;
}

mg_color_t mg_widget_color(const mg_obj_t *o, mg_color_t normal)
{
    const mg_style_t *s = mg_obj_style(o);
    if (mg_is_disabled(o)) return s->disabled;
    if (normal != s->accent) return normal;
#if MG_CFG_STATE_ANIM
    /* A pressed widget is a darker accent, so every widget shares one pressed look. */
    if (o->flags & MG_F_PRESSED) return mg_color_mix(s->accent, MG_RGB(0, 0, 0), 56);
    return o->blend ? mg_color_mix(normal, s->accent_hover, o->blend) : normal;
#else
    return (o->flags & (MG_F_HOVERED | MG_F_FOCUSED | MG_F_PRESSED)) ? s->accent_hover : normal;
#endif
}

int16_t mg_row_height(void) { return (int16_t)(mg_font_height(g_style.font) + 6); }

void mg_draw_text_in(mg_canvas_t *c, mg_rect_t r, const mg_font_t *font, const char *text,
                     mg_color_t color, int align)
{
    if (!font) font = g_style.font;
    mg_rect_t saved = c->clip, clip = r;
    if (!text || !mg_rect_intersect(&clip, saved)) return;
    int x = r.x;
    if (align) {
        int spare = r.w - mg_text_width(font, text);
        x += align == 1 ? spare / 2 : spare;
    }
    c->clip = clip;
    mg_draw_text(c, (int16_t)x, (int16_t)(r.y + (r.h - mg_font_height(font)) / 2), font, text, color);
    c->clip = saved;
}

/* ------------------------------------------------------------------- tree */

mg_obj_t *mg_obj_new(mg_obj_t *parent, const mg_class_t *cls, size_t size)
{
    if (!live(parent) || size < sizeof(mg_obj_t)) return NULL;
    mg_obj_t *o = (mg_obj_t *)mg_malloc(size);
    if (!o) return NULL;
    o->cls = cls ? cls : &mg_plain_class;
    o->parent = parent;
    mg_obj_t **link = &parent->child;
    while (*link) link = &(*link)->next;
    *link = o;
    g_layout_dirty = true;
    return o;
}

bool mg_obj_is(const mg_obj_t *o, const mg_class_t *cls)
{
    return o && o->cls == cls && !(o->flags & MG_F_DEAD);
}

mg_rect_t mg_obj_screen_rect(const mg_obj_t *o)
{
    mg_rect_t r = o->rect;
    for (const mg_obj_t *p = o->parent; p; p = p->parent) {
        r.x = (int16_t)(r.x + p->rect.x);
        r.y = (int16_t)(r.y + p->rect.y);
    }
    return r;
}

const mg_style_t *mg_obj_style(const mg_obj_t *o)
{
#if MG_CFG_OBJ_STYLE
    for (; o; o = o->parent)
        if (o->style) return o->style;
#else
    (void)o;
#endif
    return &g_style;
}

#if MG_CFG_OBJ_STYLE
void mg_obj_set_style(mg_obj_t *o, const mg_style_t *style)
{
    if (!live(o)) return;
    mg_obj_invalidate(o);       /* the old style's shadow */
    o->style = style;
    mg_obj_invalidate(o);
}
#endif

#if MG_CFG_OPACITY
void mg_obj_set_opacity(mg_obj_t *o, uint8_t opacity)
{
    if (!live(o)) return;
    o->fade = (uint8_t)(255u - opacity);
    mg_obj_invalidate(o);
}
uint8_t mg_obj_opacity(const mg_obj_t *o) { return o && !(o->flags & MG_F_DEAD) ? (uint8_t)(255u - o->fade) : 255; }
#endif

/* How far an object's shadow reaches beyond its rectangle */
static int bleed(const mg_obj_t *o)
{
#if MG_CFG_SHADOW && MG_CFG_OBJ_STYLE
    const mg_style_t *s = mg_obj_style(o);
    if (o->style && s->shadow) {
        int dx = s->shadow_dx < 0 ? -s->shadow_dx : s->shadow_dx;
        int dy = s->shadow_dy < 0 ? -s->shadow_dy : s->shadow_dy;
        return s->shadow + (dx > dy ? dx : dy);
    }
#else
    (void)o;
#endif
    return 0;
}

void mg_obj_invalidate(mg_obj_t *o)
{
    if (!o) return;
    mg_rect_t r = mg_obj_screen_rect(o);
    int b = bleed(o);
    if (b) r = mg_rect(r.x - b, r.y - b, r.w + 2 * b, r.h + 2 * b);
    for (const mg_obj_t *p = o; p; p = p->parent) {
        if (p->flags & MG_F_GONE) return;
        if (p != o && !mg_rect_intersect(&r, mg_obj_screen_rect(p))) return;
    }
    mg_invalidate(r);
}

static void set_rect(mg_obj_t *o, mg_rect_t r)
{
    if (!o || !memcmp(&o->rect, &r, sizeof r)) return;
    mg_obj_invalidate(o);
    o->rect = r;
    mg_obj_invalidate(o);
    g_layout_dirty = true;
}

void mg_obj_set_pos(mg_obj_t *o, int16_t x, int16_t y)
{
    if (o) set_rect(o, mg_rect(x, y, o->rect.w, o->rect.h));
}

void mg_obj_set_size(mg_obj_t *o, int16_t w, int16_t h)
{
    if (!o) return;
    o->flags = (uint8_t)(o->flags & ~MG_F_FILL);
    set_rect(o, mg_rect(o->rect.x, o->rect.y, w, h));
}

#if MG_CFG_STATE_ANIM
#define MG_F_STATE (MG_F_HOVERED | MG_F_FOCUSED | MG_F_PRESSED)

static void set_blend(void *o, int32_t v)
{
    ((mg_obj_t *)o)->blend = (uint8_t)v;
    mg_obj_invalidate((mg_obj_t *)o);
}

/* Fades the hover color in or out. Without any call to mg_tick(), nothing could
 * ever finish a fade, so the color changes at once. */
static void fade_state(mg_obj_t *o)
{
    mg_anim_t a;
    int32_t want = (o->flags & MG_F_STATE) ? 255 : 0;
    memset(&a, 0, sizeof a);
    a.target = o;
    a.set = set_blend;
    a.from = o->blend;
    a.to = want;
    a.duration_ms = MG_CFG_STATE_ANIM_MS;
    a.ease = MG_EASE_OUT;
    if (mg_ticks() == 0 || !mg_anim_start(&a)) set_blend(o, want);
}
#endif

static void set_flag(mg_obj_t *o, uint8_t flag, bool on)
{
    if (!o || !!(o->flags & flag) == on) return;
    mg_obj_invalidate(o);
    o->flags = (uint8_t)(on ? o->flags | flag : o->flags & ~flag);
    mg_obj_invalidate(o);
#if MG_CFG_STATE_ANIM
    if (flag & MG_F_STATE) fade_state(o);
#endif
}

void mg_obj_set_font(mg_obj_t *o, const mg_font_t *font)
{
    if (!o || (o->flags & MG_F_DEAD) || !o->cls->font_offset) return;
    *(const mg_font_t **)((uint8_t *)o + o->cls->font_offset) = font;
    mg_obj_invalidate(o);
}

void mg_obj_set_hidden(mg_obj_t *o, bool hidden) { set_flag(o, MG_F_HIDDEN, hidden); }
void mg_obj_set_enabled(mg_obj_t *o, bool enabled) { set_flag(o, MG_F_DISABLED, !enabled); }

void mg_obj_set_callback(mg_obj_t *o, mg_event_cb_t cb, void *user)
{
    if (!o) return;
    o->cb = cb;
    o->user = user;
}

#if MG_CFG_LONG_PRESS || MG_CFG_SWIPE || MG_CFG_MULTITOUCH
/* Sends a gesture event to the nearest object, from o up, that has a callback */
static void emit_up(mg_obj_t *o, mg_event_t ev)
{
    for (; o; o = o->parent)
        if (o->cb && live(o)) { mg_emit(o, ev); return; }
}
#endif

void mg_emit(mg_obj_t *o, mg_event_t ev)
{
    if (!live(o) || !o->cb) return;
    enter();
    o->cb(o, ev, o->user);
    leave();
}

static void forget_in(mg_obj_t *o, const mg_obj_t *dead)
{
    if (o->cls->forget) o->cls->forget(o, dead);
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) forget_in(ch, dead);
}

/* Marks o and its children as deleted and drops every reference to them. */
static void mark_dead(mg_obj_t *o)
{
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) mark_dead(ch);
#if MG_CFG_ANIM
    mg_anim_cancel(o);
#endif
    o->flags = (uint8_t)((o->flags | MG_F_DEAD) & ~(MG_F_PRESSED | MG_F_HOVERED | MG_F_FOCUSED));
    if (o == g_popup) g_popup = NULL;
    if (o == g_focus) { g_focus = NULL; g_editing = false; }
    if (o == g_press) g_press = NULL;
    if (o == g_hover) g_hover = NULL;
#if MG_CFG_LONG_PRESS || MG_CFG_SWIPE
    if (o == g_gtarget) g_gtarget = NULL;
#endif
#if MG_CFG_MULTITOUCH
    if (o == g_pinch_target) g_pinch_target = NULL;
#endif
    forget_in(&g_screen, o);
}

static void free_tree(mg_obj_t *o)
{
    while (o->child) {
        mg_obj_t *ch = o->child;
        o->child = ch->next;
        free_tree(ch);
    }
#if MG_CFG_ANIM
    mg_anim_cancel(o);
#endif
    if (o->cls->destroy) o->cls->destroy(o);
    mg_free(o);
}

static void sweep_children(mg_obj_t *parent)
{
    mg_obj_t **link = &parent->child;
    while (*link) {
        mg_obj_t *ch = *link;
        if (ch->flags & MG_F_DEAD) {
            *link = ch->next;
            free_tree(ch);
        } else {
            sweep_children(ch);
            link = &ch->next;
        }
    }
}

/* A destroy hook can delete more objects, so repeat until none are left. */
static void sweep(void)
{
    g_sweeping = true;
    while (g_dead_pending) {
        g_dead_pending = false;
        sweep_children(&g_screen);
    }
    g_sweeping = false;
}

bool mg_obj_valid(const mg_obj_t *o)
{
    const mg_obj_t *p = &g_screen;
    if (!o) return false;
    while (p) {                                     /* a walk with no recursion */
        if (p == o) return !(p->flags & MG_F_DEAD);
        if (p->child && !(p->flags & MG_F_DEAD)) { p = p->child; continue; }
        while (p && !p->next) p = p->parent;
        if (p) p = p->next;
    }
    return false;
}

void mg_obj_delete(mg_obj_t *o)
{
    if (!o || (o->flags & MG_F_DEAD)) return;
    if (o == &g_screen) {
        enter();                /* keep the children linked during the walk */
        for (mg_obj_t *ch = o->child; ch; ch = ch->next) mg_obj_delete(ch);
        leave();
        return;
    }
    mg_obj_invalidate(o);
    mark_dead(o);
    g_dead_pending = true;
    g_layout_dirty = true;
    if (g_depth == 0 && !g_sweeping) sweep();
}

/* ----------------------------------------------------------- layout, draw */

static void layout(mg_obj_t *o)
{
    if (o->flags & MG_F_DEAD) return;
    if (o->cls->layout) o->cls->layout(o);
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) {
        if (ch->flags & MG_F_FILL) set_rect(ch, mg_rect(0, 0, o->rect.w, o->rect.h));
        layout(ch);
    }
}

void mg_tree_layout(void)
{
    if (!g_layout_dirty) return;
    layout(&g_screen);
    g_layout_dirty = false;
}

static void draw(mg_obj_t *o, mg_canvas_t *c, int ox, int oy)
{
    if (o->flags & MG_F_GONE) return;
    mg_rect_t r = mg_rect(ox + o->rect.x, oy + o->rect.y, o->rect.w, o->rect.h);
    mg_rect_t saved = c->clip, clip = r, inner = r;
    int b = bleed(o);
    if (b) clip = mg_rect(r.x - b, r.y - b, r.w + 2 * b, r.h + 2 * b);     /* the shadow */
    if (!mg_rect_intersect(&clip, saved)) return;
#if MG_CFG_OPACITY
    uint8_t outer_alpha = 255;
    if (o->fade) {                  /* children inherit the object's opacity */
        outer_alpha = mg_set_draw_alpha(255);
        mg_set_draw_alpha((uint8_t)((uint32_t)outer_alpha * (255u - o->fade) / 255u));
    }
#endif
    c->clip = clip;
    if (o->cls->draw) o->cls->draw(o, c, r);
    if (b && !mg_rect_intersect(&inner, saved)) inner = mg_rect(0, 0, 0, 0);
    if (b) c->clip = inner;
    for (mg_obj_t *ch = o->child; ch; ch = ch->next)
        if (!(ch->flags & MG_F_OVERLAY)) draw(ch, c, r.x, r.y);
#if MG_CFG_FOCUS_OUTLINE
    if ((o->flags & MG_F_FOCUSED) && o->cls->focus && r.w > 4 && r.h > 4) {
        mg_draw_frame(c, r, g_style.text);
        if (o == g_focus && g_editing)      /* an encoder is adjusting it */
            mg_draw_frame(c, mg_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2), g_style.text);
    }
#endif
#if MG_CFG_OPACITY
    if (o->fade) mg_set_draw_alpha(outer_alpha);
#endif
    c->clip = saved;
}

void mg_tree_draw(mg_canvas_t *c)
{
    draw(&g_screen, c, 0, 0);
    for (mg_obj_t *ch = g_screen.child; ch; ch = ch->next)
        if (ch->flags & MG_F_OVERLAY) draw(ch, c, 0, 0);
}

static void tick(mg_obj_t *o, uint32_t ms)
{
    if (o->flags & MG_F_DEAD) return;
    if (o->cls->tick) o->cls->tick(o, ms);
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) tick(ch, ms);
}

void mg_tick(uint32_t ms)
{
    enter();
    mg_time_add(ms);
#if MG_CFG_ANIM
    mg_anim_tick(ms);
#endif
#if MG_CFG_LONG_PRESS
    if (g_lp_armed && g_gtarget) {
        g_lp_ms += ms;
        if (g_lp_ms >= MG_CFG_LONG_PRESS_MS) {
            g_lp_armed = false;
            g_long = true;
            emit_up(g_gtarget, MG_EV_LONG_PRESS);
        }
    }
#endif
    tick(&g_screen, ms);
    leave();
}

/* ------------------------------------------------------------------ focus */

void mg_focus(mg_obj_t *o)
{
    if (o == g_focus || (o && (o->flags & MG_F_DEAD))) return;
    set_flag(g_focus, MG_F_FOCUSED, false);
    g_focus = o;
    g_editing = false;
    set_flag(o, MG_F_FOCUSED, true);
}

void mg_popup_set(mg_obj_t *o)
{
    if (o && (o->flags & MG_F_DEAD)) return;
    if (g_popup && g_popup != o) mg_obj_set_hidden(g_popup, true);
    g_popup = o;
    if (o) {
        o->flags |= MG_F_OVERLAY;
        mg_obj_set_hidden(o, false);
        mg_obj_invalidate(o);
    }
}

/* Depth-first walk over focusable objects, remembering neighbours of focus */
typedef struct { mg_obj_t *first, *last, *prev, *next; bool seen; } walk_t;

static void walk(mg_obj_t *o, walk_t *w)
{
    if (o->flags & (MG_F_GONE | MG_F_DISABLED)) return;
    if (o->cls->focus) {
        if (!w->first) w->first = o;
        if (o == g_focus) { w->seen = true; w->prev = w->last; }
        else if (w->seen && !w->next) w->next = o;
        w->last = o;
    }
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) walk(ch, w);
}

static void focus_step(int dir)
{
    walk_t w = { NULL, NULL, NULL, NULL, false };
    walk(g_popup ? g_popup : &g_screen, &w);
    mg_obj_t *to = dir > 0 ? (w.seen && w.next ? w.next : w.first)
                           : (w.seen && w.prev ? w.prev : w.last);
    mg_focus(to);
}

/* ------------------------------------------------------------------ input */

static mg_obj_t *hit(mg_obj_t *o, int ox, int oy, int x, int y)
{
    if (o->flags & MG_F_GONE) return NULL;
    mg_rect_t r = mg_rect(ox + o->rect.x, oy + o->rect.y, o->rect.w, o->rect.h);
    if (!mg_rect_has(r, x, y)) return NULL;
    mg_obj_t *found = o;
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) {
        if (ch->flags & MG_F_OVERLAY) continue;
        mg_obj_t *h = hit(ch, r.x, r.y, x, y);
        if (h) found = h;       /* later siblings are on top */
    }
    return found;
}

/* Offer an input to o, then to its ancestors; returns whoever took it */
static mg_obj_t *bubble(mg_obj_t *o, const mg_input_t *in)
{
    if (mg_is_disabled(o)) return NULL;
    for (; o; o = o->parent)
        if (o->cls->input && o->cls->input(o, in)) return o;
    return NULL;
}

static mg_obj_t *pick(int x, int y)
{
    if (g_popup) return hit(g_popup, 0, 0, x, y);
    return hit(&g_screen, 0, 0, x, y);
}

#if MG_CFG_MULTITOUCH
static uint16_t isqrt(uint32_t v)
{
    uint32_t r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (uint16_t)(r > 65535u ? 65535u : r);
}

/* Updates the pinch from the two points */
static void pinch_measure(void)
{
    int32_t dx = g_x2 - g_x, dy = g_y2 - g_y;
    uint32_t scale;
    g_pinch.distance = isqrt((uint32_t)(dx * dx + dy * dy));
    g_pinch.cx = (int16_t)((g_x + g_x2) / 2);
    g_pinch.cy = (int16_t)((g_y + g_y2) / 2);
    scale = g_pinch_d0 ? (uint32_t)g_pinch.distance * 256u / g_pinch_d0 : 256u;
    g_pinch.scale = (uint16_t)(scale > 65535u ? 65535u : scale);
}

static void pinch_update(void)
{
    pinch_measure();
    emit_up(g_pinch_target, MG_EV_PINCH);
}

static void pinch_end(void)
{
    if (!g_pinch.active) return;
    g_pinch.active = false;
    emit_up(g_pinch_target, MG_EV_PINCH_END);
}

const mg_pinch_t *mg_pinch(void) { return &g_pinch; }
#endif

#if MG_CFG_SWIPE
const mg_gesture_t *mg_gesture(void) { return &g_gesture; }

/* Sends MG_EV_SWIPE to o if the press that ended a moment ago was a quick move */
static void swipe_check(mg_obj_t *o, int x, int y)
{
    int dx = x - g_press_x, dy = y - g_press_y;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, major = ax >= ay ? ax : ay;
    uint32_t dt = mg_ticks() - g_press_t, speed;
    if (major < MG_CFG_SWIPE_MIN) return;
    speed = dt ? (uint32_t)major * 1000u / dt : 65535u;
    if (speed > 65535u) speed = 65535u;
    if (speed < MG_CFG_SWIPE_SPEED) return;
    g_gesture.dx = (int16_t)dx;
    g_gesture.dy = (int16_t)dy;
    g_gesture.speed = (uint16_t)speed;
    g_gesture.dir = ax >= ay ? (dx < 0 ? MG_SWIPE_LEFT : MG_SWIPE_RIGHT) : (dy < 0 ? MG_SWIPE_UP : MG_SWIPE_DOWN);
    emit_up(o, MG_EV_SWIPE);
}
#endif

static void pointer(int16_t x, int16_t y, bool pressed)
{
    mg_input_t in = { .type = MG_IN_PRESS, .x = x, .y = y,
                      .dx = (int16_t)(x - g_x), .dy = (int16_t)(y - g_y) };
    bool moved = x != g_x || y != g_y;
    mg_tree_layout();
    g_x = x;
    g_y = y;
#if MG_CFG_MULTITOUCH
    if (g_pinch.active && g_down && pressed && moved) pinch_update();
#endif

    if (pressed && !g_down) {
        g_down = true;
        g_press_x = x;
        g_press_y = y;
        mg_obj_t *target = pick(x, y);
        if (!target) {          /* press outside a popup only closes it */
            mg_popup_set(NULL);
            return;
        }
        g_hover = target;
#if MG_CFG_LONG_PRESS || MG_CFG_SWIPE
        g_gtarget = target;
#endif
        g_press = live(bubble(target, &in));    /* the handler may have deleted it */
#if MG_CFG_LONG_PRESS
        g_lp_ms = 0;
        g_lp_armed = g_gtarget != NULL;
        g_long = false;
#endif
#if MG_CFG_SWIPE
        g_press_t = mg_ticks();
#endif
        if (g_press) {
            set_flag(g_press, MG_F_PRESSED, true);
            if (g_press->cls->focus) mg_focus(g_press);
        }
    } else if (pressed && moved && g_press) {
        in.type = MG_IN_DRAG;
        in.travel = mg_clamp16((x > g_press_x ? x - g_press_x : g_press_x - x) +
                               (y > g_press_y ? y - g_press_y : g_press_y - y), 0, 32767);
#if MG_CFG_LONG_PRESS
        if (in.travel > MG_CFG_TOUCH_SLOP) g_lp_armed = false;
#endif
        mg_obj_t *taker = live(bubble(g_press, &in));
        if (g_press && taker && taker != g_press) {     /* e.g. a scroll view takes over */
            set_flag(g_press, MG_F_PRESSED, false);
            g_press = taker;
        }
    } else if (!pressed && g_down) {
        g_down = false;
        mg_obj_t *o = g_press;
        g_press = NULL;
#if MG_CFG_LONG_PRESS || MG_CFG_SWIPE
#if MG_CFG_SWIPE
        mg_obj_t *gt = g_gtarget;
#endif
        g_gtarget = NULL;
#endif
#if MG_CFG_MULTITOUCH
        pinch_end();
#endif
#if MG_CFG_LONG_PRESS
        bool was_long = g_long;         /* a long press ends without a click */
        g_lp_armed = g_long = false;
#else
        bool was_long = false;
#endif
        if (o) {
            in.type = MG_IN_RELEASE;
            in.inside = !was_long && mg_rect_has(mg_obj_screen_rect(o), x, y);
            set_flag(o, MG_F_PRESSED, false);
            if (!mg_is_disabled(o) && o->cls->input) o->cls->input(o, &in);
        }
#if MG_CFG_SWIPE
        if (!was_long) swipe_check(gt, x, y);
#endif
    } else if (!pressed && moved) {
        mg_obj_t *h = pick(x, y);
        if (h != g_hover) {
            if (g_hover && g_hover->cls->focus) set_flag(g_hover, MG_F_HOVERED, false);
            g_hover = h;
            if (h && h->cls->focus) set_flag(h, MG_F_HOVERED, true);
        }
    }
}

void mg_input_pointer(int16_t x, int16_t y, bool pressed)
{
    enter();
    pointer(x, y, pressed);
    leave();
}

#if MG_CFG_MULTITOUCH
void mg_input_pointer2(int16_t x, int16_t y, bool pressed)
{
    enter();
    mg_tree_layout();
    if (pressed && !g_down2) {
        if (g_down) {
            g_down2 = true;
            g_x2 = x;
            g_y2 = y;
            if (g_press) { set_flag(g_press, MG_F_PRESSED, false); g_press = NULL; }   /* no click, no drag */
#if MG_CFG_LONG_PRESS
            g_lp_armed = false;
#endif
#if MG_CFG_LONG_PRESS || MG_CFG_SWIPE
            g_gtarget = NULL;            /* a pinch is no long press and no swipe */
#endif
            g_pinch_d0 = 1;
            pinch_measure();
            g_pinch_d0 = g_pinch.distance ? g_pinch.distance : 1;
            g_pinch.scale = 256;
            g_pinch.active = true;
            g_pinch_target = live(pick(g_pinch.cx, g_pinch.cy));
        }
    } else if (pressed && g_down2) {
        if (x != g_x2 || y != g_y2) {
            g_x2 = x;
            g_y2 = y;
            if (g_pinch.active) pinch_update();
        }
    } else if (!pressed && g_down2) {
        g_down2 = false;
        pinch_end();
    }
    leave();
}
#endif

bool mg_hovering(const mg_obj_t *target)
{
    for (const mg_obj_t *o = g_hover; o; o = o->parent)
        if (o == target) return true;
    return false;
}

void mg_input_wheel(int16_t x, int16_t y, int16_t delta)
{
    mg_input_t in = { .type = MG_IN_WHEEL, .x = x, .y = y, .dy = delta };
    enter();
    mg_tree_layout();
    mg_obj_t *target = pick(x, y);
    if (target) bubble(target, &in);
    leave();
}

void mg_input_key(uint32_t key)
{
    mg_input_t in = { .type = MG_IN_KEY, .key = key };
    enter();
    mg_tree_layout();
    if (key == MG_KEY_ESC && g_popup) mg_popup_set(NULL);
    else if (g_focus && key != MG_KEY_NEXT && key != MG_KEY_PREV && bubble(g_focus, &in)) { /* handled */ }
    else if (key == MG_KEY_NEXT || key == MG_KEY_DOWN || key == MG_KEY_RIGHT) focus_step(1);
    else if (key == MG_KEY_PREV || key == MG_KEY_UP || key == MG_KEY_LEFT) focus_step(-1);
    leave();
}

void mg_input_encoder(int16_t steps, bool button_clicked)
{
    if (button_clicked) {
        if (g_focus && g_focus->cls->focus == MG_FOCUS_ADJUST) {
            g_editing = !g_editing;
            mg_obj_invalidate(g_focus);     /* the outline changes */
        }
        else mg_input_key(MG_KEY_ENTER);
    }
    for (; steps > 0; steps--) mg_input_key(g_editing ? MG_KEY_RIGHT : MG_KEY_NEXT);
    for (; steps < 0; steps++) mg_input_key(g_editing ? MG_KEY_LEFT : MG_KEY_PREV);
}
