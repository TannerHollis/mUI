/* SPDX-License-Identifier: Apache-2.0 */
/* Object tree, drawing order, input routing and focus */
#include "mui_internal.h"

static void screen_draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r);
static const mui_class_t screen_class = { .draw = screen_draw };
const mui_class_t mui_plain_class = { 0 };

static mui_obj_t g_screen = { .cls = &screen_class };

/* Style presets. The mono preset uses two colors, and draws filled areas as
 * outlines where a fill would hide the content. */
#define STYLE_LIGHT { .background = MUI_RGB(242, 244, 247), .surface = MUI_RGB(255, 255, 255),    \
                      .control = MUI_RGB(203, 208, 216), .accent = MUI_RGB(45, 115, 235),         \
                      .accent_hover = MUI_RGB(82, 141, 242), .text = MUI_RGB(30, 36, 46),         \
                      .disabled = MUI_RGB(214, 218, 224), .radius = 4 }
#define STYLE_DARK  { .background = MUI_RGB(24, 26, 32), .surface = MUI_RGB(38, 41, 50),          \
                      .control = MUI_RGB(72, 77, 90), .accent = MUI_RGB(66, 133, 244),            \
                      .accent_hover = MUI_RGB(102, 159, 248), .text = MUI_RGB(232, 235, 240),     \
                      .disabled = MUI_RGB(70, 74, 84), .radius = 4 }
#define STYLE_MONO  { .background = MUI_RGB(255, 255, 255), .surface = MUI_RGB(255, 255, 255),    \
                      .control = MUI_RGB(0, 0, 0), .accent = MUI_RGB(0, 0, 0),                    \
                      .accent_hover = MUI_RGB(0, 0, 0), .text = MUI_RGB(0, 0, 0),                 \
                      .disabled = MUI_RGB(0, 0, 0), .outline = true }

/* The mUI presets use the three colors of the mUI icon: cream, blue, and
 * magenta, with the blue and the magenta adjusted so that text on them is
 * readable. Blue and magenta have the same brightness, so a grayscale build
 * uses a gray for the hover color that stands apart from the accent. */
#if MUI_FORMAT == MUI_FMT_GRAY4 || MUI_FORMAT == MUI_FMT_GRAY8
#define MUI_HOVER_LIGHT MUI_RGB(36, 36, 36)
#define MUI_HOVER_DARK  MUI_RGB(215, 215, 215)
#else
#define MUI_HOVER_LIGHT MUI_RGB(180, 36, 107)
#define MUI_HOVER_DARK  MUI_RGB(240, 107, 171)
#endif
#define STYLE_MUI_LIGHT { .background = MUI_RGB(253, 246, 227), .surface = MUI_RGB(244, 236, 214), \
                      .control = MUI_RGB(217, 207, 180), .accent = MUI_RGB(26, 109, 168),          \
                      .accent_hover = MUI_HOVER_LIGHT, .text = MUI_RGB(28, 43, 51),                \
                      .disabled = MUI_RGB(178, 171, 150), .radius = 6 }
#define STYLE_MUI_DARK  { .background = MUI_RGB(14, 27, 34), .surface = MUI_RGB(19, 35, 44),      \
                      .control = MUI_RGB(43, 66, 78), .accent = MUI_RGB(74, 168, 232),            \
                      .accent_hover = MUI_HOVER_DARK, .text = MUI_RGB(242, 234, 211),             \
                      .disabled = MUI_RGB(64, 86, 96), .radius = 6 }
#define STYLE_MONO_DARK   { .background = MUI_RGB(0, 0, 0), .surface = MUI_RGB(0, 0, 0),            \
                      .control = MUI_RGB(255, 255, 255), .accent = MUI_RGB(255, 255, 255),        \
                      .accent_hover = MUI_RGB(255, 255, 255), .text = MUI_RGB(255, 255, 255),     \
                      .disabled = MUI_RGB(255, 255, 255), .outline = true }

#if MUI_FORMAT == MUI_FMT_MONO1
static mui_style_t g_style = STYLE_MONO;
#else
static mui_style_t g_style = STYLE_LIGHT;
#endif

/* Long presses, swipes, and taps start at the object under the finger. */
#define GTARGET (MUI_USE_GESTURES || MUI_USE_TOUCH_EXTRAS)

/* The state of the tree and of its input, in one structure for the reason in mui_asset.c. The
 * small members come first, where one Cortex-M0 instruction reaches them. */
static struct ui_state {
    /* Deleted objects stay linked, marked MUI_F_DEAD, while an event handler runs, because the
     * handler's callers may still hold pointers to them. They are freed once the outermost
     * handler returns. */
    uint8_t depth;                      /* how many handlers are running */
    bool dead_pending, sweeping;
    bool layout_dirty, down, editing;
#if MUI_USE_TOUCH_EXTRAS
    bool stopped;
#endif
#if MUI_USE_GESTURES
    bool lp_armed, was_long;            /* waiting for a long press, and one has happened */
    mui_gesture_t gesture;
#endif
#if MUI_USE_MULTITOUCH
    bool down2;
#endif
    int16_t x, y, press_x, press_y;
    mui_obj_t *popup, *focus, *press, *hover;
#if MUI_USE_TOUCH_EXTRAS
    mui_obj_t *source;                  /* where the event that is running started */
#endif
#if GTARGET
    mui_obj_t *gtarget;                 /* the object under the finger, which may not take input */
#endif
#if MUI_USE_GESTURES
    uint32_t lp_ms;
    uint32_t press_t;                   /* the clock when the press started */
#endif
#if MUI_USE_MULTITOUCH
    int16_t x2, y2;
    uint16_t pinch_d0;
    mui_pinch_t pinch;
    mui_obj_t *pinch_target;
#endif
} g_ui;

static void sweep(void);

static void enter(void) { g_ui.depth++; }

static void leave(void)
{
    if (--g_ui.depth == 0 && g_ui.dead_pending && !g_ui.sweeping) sweep();
}

static mui_obj_t *live(mui_obj_t *o) { return o && !(o->flags & MUI_F_DEAD) ? o : NULL; }

static void screen_draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    (void)o;
    mui_draw_fill(c, r, g_style.background);
}

mui_style_t *mui_style(void) { return &g_style; }

/* What the presets set, which are the first members of `mui_style_t`. The other members become 0,
 * so the presets don't store them. */
typedef struct {
    mui_color_t background, surface, control, accent, accent_hover, text, disabled;
    uint8_t radius;
    bool outline;
} preset_t;

/* Compiles only if both structures have these members in the same places */
#define SAME_PLACE(member) (offsetof(preset_t, member) == offsetof(mui_style_t, member))
typedef char preset_matches_style[SAME_PLACE(background) && SAME_PLACE(surface) && SAME_PLACE(control) &&
                                  SAME_PLACE(accent) && SAME_PLACE(accent_hover) && SAME_PLACE(text) &&
                                  SAME_PLACE(disabled) && SAME_PLACE(radius) && SAME_PLACE(outline) &&
                                  offsetof(mui_style_t, font) >= sizeof(preset_t) ? 1 : -1];

static void apply_style(const preset_t *preset)
{
    const mui_font_t *font = g_style.font;
    memset(&g_style, 0, sizeof g_style);
    memcpy(&g_style, preset, sizeof *preset);
    g_style.font = font;
    mui_invalidate_all();
}

void mui_style_light(void) { static const preset_t s = STYLE_LIGHT; apply_style(&s); }
void mui_style_dark(void) { static const preset_t s = STYLE_DARK; apply_style(&s); }
void mui_style_mono(void) { static const preset_t s = STYLE_MONO; apply_style(&s); }
#if MUI_FORMAT == MUI_FMT_MONO1     /* two colors: black on white, and white on black */
void mui_style_mui_light(void) { mui_style_mono(); }
void mui_style_mui_dark(void) { static const preset_t s = STYLE_MONO_DARK; apply_style(&s); }
#else
void mui_style_mui_light(void) { static const preset_t s = STYLE_MUI_LIGHT; apply_style(&s); }
void mui_style_mui_dark(void) { static const preset_t s = STYLE_MUI_DARK; apply_style(&s); }
#endif
mui_obj_t *mui_screen(void) { return &g_screen; }
mui_obj_t *mui_focused(void) { return g_ui.focus; }
void mui_request_layout(void) { g_ui.layout_dirty = true; }

/* ---------------------------------------------------------------- helpers */

char *mui_strdup(const char *s)
{
    if (!s) s = "";
    size_t n = strlen(s) + 1;
    char *p = (char *)mui_malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

bool mui_is_disabled(const mui_obj_t *o)
{
    for (; o; o = o->parent)
        if (o->flags & MUI_F_DISABLED) return true;
    return false;
}

mui_color_t mui_widget_color(const mui_obj_t *o, mui_color_t normal)
{
    const mui_style_t *s = mui_obj_style(o);
    if (mui_is_disabled(o)) return s->disabled;
    if (normal != s->accent) return normal;
#if MUI_USE_ANIM
    /* A pressed widget is a darker accent, so every widget shares one pressed look. */
    if (o->flags & MUI_F_PRESSED) return mui_color_mix(s->accent, MUI_RGB(0, 0, 0), 56);
    return o->blend ? mui_color_mix(normal, s->accent_hover, o->blend) : normal;
#else
    return (o->flags & (MUI_F_HOVERED | MUI_F_FOCUSED | MUI_F_PRESSED)) ? s->accent_hover : normal;
#endif
}

int16_t mui_row_height(void) { return (int16_t)(mui_font_height(g_style.font) + 6); }

void mui_draw_text_in(mui_canvas_t *c, mui_rect_t r, const mui_font_t *font, const char *text,
                      mui_color_t color, int align)
{
    if (!font) font = g_style.font;
    mui_rect_t saved = c->clip, clip = r;
    if (!text || !mui_rect_intersect(&clip, saved)) return;
    int x = r.x;
    if (align) {
        int spare = r.w - mui_text_width(font, text);
        x += align == 1 ? spare / 2 : spare;
    }
    c->clip = clip;
    mui_draw_text(c, (int16_t)x, (int16_t)(r.y + (r.h - mui_font_height(font)) / 2), font, text, color);
    c->clip = saved;
}

/* ------------------------------------------------------------------- tree */

mui_obj_t *mui_obj_new(mui_obj_t *parent, const mui_class_t *cls, size_t size)
{
    if (!live(parent) || size < sizeof(mui_obj_t)) return NULL;
    mui_obj_t *o = (mui_obj_t *)mui_malloc(size);
    if (!o) return NULL;
    o->cls = cls ? cls : &mui_plain_class;
    o->parent = parent;
    mui_obj_t **link = &parent->child;
    while (*link) link = &(*link)->next;
    *link = o;
    g_ui.layout_dirty = true;
    return o;
}

bool mui_obj_is(const mui_obj_t *o, const mui_class_t *cls)
{
    return o && o->cls == cls && !(o->flags & MUI_F_DEAD);
}

mui_rect_t mui_obj_screen_rect(const mui_obj_t *o)
{
    mui_rect_t r = o->rect;
    for (const mui_obj_t *p = o->parent; p; p = p->parent) {
        r.x = (int16_t)(r.x + p->rect.x);
        r.y = (int16_t)(r.y + p->rect.y);
    }
    return r;
}

const mui_style_t *mui_obj_style(const mui_obj_t *o)
{
#if MUI_USE_STYLES
    for (; o; o = o->parent)
        if (o->style) return o->style;
#else
    (void)o;
#endif
    return &g_style;
}

#if MUI_USE_STYLES
void mui_obj_set_style(mui_obj_t *o, const mui_style_t *style)
{
    if (!live(o)) return;
    mui_obj_invalidate(o);      /* the old style's shadow */
    o->style = style;
    mui_obj_invalidate(o);
}
#endif

#if MUI_USE_OPACITY
void mui_obj_set_opacity(mui_obj_t *o, uint8_t opacity)
{
    if (!live(o)) return;
    o->fade = (uint8_t)(255u - opacity);
    mui_obj_invalidate(o);
}
uint8_t mui_obj_opacity(const mui_obj_t *o) { return o && !(o->flags & MUI_F_DEAD) ? (uint8_t)(255u - o->fade) : 255; }
#endif

/* How far an object's shadow reaches beyond its rectangle */
static int bleed(const mui_obj_t *o)
{
#if MUI_USE_SHADOW && MUI_USE_STYLES
    const mui_style_t *s = mui_obj_style(o);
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

void mui_obj_invalidate(mui_obj_t *o)
{
    if (!o) return;
    mui_rect_t r = mui_obj_screen_rect(o);
    int b = bleed(o);
    if (b) r = mui_rect(r.x - b, r.y - b, r.w + 2 * b, r.h + 2 * b);
    for (const mui_obj_t *p = o; p; p = p->parent) {
        if (p->flags & MUI_F_GONE) return;
        if (p != o && !mui_rect_intersect(&r, mui_obj_screen_rect(p))) return;
    }
    mui_invalidate(r);
}

static void set_rect(mui_obj_t *o, mui_rect_t r)
{
    if (!o || !memcmp(&o->rect, &r, sizeof r)) return;
    mui_obj_invalidate(o);
    o->rect = r;
    mui_obj_invalidate(o);
    g_ui.layout_dirty = true;
}

void mui_obj_set_pos(mui_obj_t *o, int16_t x, int16_t y)
{
    if (o) set_rect(o, mui_rect(x, y, o->rect.w, o->rect.h));
}

void mui_obj_set_size(mui_obj_t *o, int16_t w, int16_t h)
{
    if (!o) return;
    o->flags = (uint8_t)(o->flags & ~MUI_F_FILL);
    set_rect(o, mui_rect(o->rect.x, o->rect.y, w, h));
}

#if MUI_USE_ANIM
#define MUI_F_STATE (MUI_F_HOVERED | MUI_F_FOCUSED | MUI_F_PRESSED)

static void set_blend(void *o, int32_t v)
{
    ((mui_obj_t *)o)->blend = (uint8_t)v;
    mui_obj_invalidate((mui_obj_t *)o);
}

/* Fades the hover color in or out. Without any call to mui_tick(), nothing could
 * ever finish a fade, so the color changes at once. */
static void fade_state(mui_obj_t *o)
{
    mui_anim_t a;
    int32_t want = (o->flags & MUI_F_STATE) ? 255 : 0;
    memset(&a, 0, sizeof a);
    a.target = o;
    a.set = set_blend;
    a.from = o->blend;
    a.to = want;
    a.duration_ms = MUI_FADE_MS;
    a.ease = MUI_EASE_OUT;
    if (mui_ticks() == 0 || !mui_anim_start(&a)) set_blend(o, want);
}
#endif

static void set_flag(mui_obj_t *o, uint8_t flag, bool on)
{
    if (!o || !!(o->flags & flag) == on) return;
    mui_obj_invalidate(o);
    o->flags = (uint8_t)(on ? o->flags | flag : o->flags & ~flag);
    mui_obj_invalidate(o);
#if MUI_USE_ANIM
    if (flag & MUI_F_STATE) fade_state(o);
#endif
}

void mui_obj_set_font(mui_obj_t *o, const mui_font_t *font)
{
    if (!o || (o->flags & MUI_F_DEAD) || !o->cls->font_offset) return;
    *(const mui_font_t **)((uint8_t *)o + o->cls->font_offset) = font;
    mui_obj_invalidate(o);
}

void mui_obj_set_hidden(mui_obj_t *o, bool hidden) { set_flag(o, MUI_F_HIDDEN, hidden); }
void mui_obj_set_enabled(mui_obj_t *o, bool enabled) { set_flag(o, MUI_F_DISABLED, !enabled); }

void mui_obj_set_callback(mui_obj_t *o, mui_event_cb_t cb, void *user)
{
    if (!o) return;
    o->cb = cb;
    o->user = user;
}

#if MUI_USE_TOUCH_EXTRAS
void mui_obj_set_touch(mui_obj_t *o, mui_touch_t touch)
{
    if (o) o->touch = (uint8_t)((o->touch & MUI_TOUCH_EMPTY) | (uint8_t)touch);
}
#endif

#if MUI_USE_TOUCH_EXTRAS
/* Calls the callbacks from o up. A click visits every one until a callback stops
 * it, and any other event visits the nearest one. A callback may delete any of
 * the objects, but their memory stays until the last leave(). */
static void emit_up(mui_obj_t *o, mui_event_t ev)
{
    mui_obj_t *const source = g_ui.source;
    const bool stopped = g_ui.stopped;
    enter();
    g_ui.source = o;
    g_ui.stopped = false;
    for (mui_obj_t *p = o; p && !g_ui.stopped; p = p->parent) {
        if (ev == MUI_EV_CLICKED && p != o && p->cls->closed) break;
        if (!p->cb || !live(p)) continue;
        p->cb(p, ev, p->user);
        if (ev != MUI_EV_CLICKED) break;
    }
    g_ui.source = source;
    g_ui.stopped = stopped;
    leave();
}

void mui_emit(mui_obj_t *o, mui_event_t ev)
{
    if (live(o) && (o->cb || ev == MUI_EV_CLICKED)) emit_up(o, ev);
}

mui_obj_t *mui_event_source(void) { return live(g_ui.source); }
void mui_event_stop(void) { g_ui.stopped = true; }
#else
void mui_emit(mui_obj_t *o, mui_event_t ev)
{
    if (!live(o) || !o->cb) return;
    enter();
    o->cb(o, ev, o->user);
    leave();
}

#if MUI_USE_GESTURES || MUI_USE_MULTITOUCH
/* Sends a gesture event to the nearest object, from o up, that has a callback */
static void emit_up(mui_obj_t *o, mui_event_t ev)
{
    for (; o; o = o->parent)
        if (o->cb && live(o)) { mui_emit(o, ev); return; }
}
#endif
#endif

static void forget_in(mui_obj_t *o, const mui_obj_t *dead)
{
    if (o->cls->forget) o->cls->forget(o, dead);
    for (mui_obj_t *ch = o->child; ch; ch = ch->next) forget_in(ch, dead);
}

/* Marks o and its children as deleted and drops every reference to them. */
static void mark_dead(mui_obj_t *o)
{
    for (mui_obj_t *ch = o->child; ch; ch = ch->next) mark_dead(ch);
#if MUI_USE_ANIM
    mui_anim_cancel(o);
#endif
    o->flags = (uint8_t)((o->flags | MUI_F_DEAD) & ~(MUI_F_PRESSED | MUI_F_HOVERED | MUI_F_FOCUSED));
    if (o == g_ui.popup) g_ui.popup = NULL;
    if (o == g_ui.focus) { g_ui.focus = NULL; g_ui.editing = false; }
    if (o == g_ui.press) g_ui.press = NULL;
    if (o == g_ui.hover) g_ui.hover = NULL;
#if GTARGET
    if (o == g_ui.gtarget) g_ui.gtarget = NULL;
#endif
#if MUI_USE_MULTITOUCH
    if (o == g_ui.pinch_target) g_ui.pinch_target = NULL;
#endif
    forget_in(&g_screen, o);
}

static void free_tree(mui_obj_t *o)
{
    while (o->child) {
        mui_obj_t *ch = o->child;
        o->child = ch->next;
        free_tree(ch);
    }
#if MUI_USE_ANIM
    mui_anim_cancel(o);
#endif
    if (o->cls->destroy) o->cls->destroy(o);
    mui_free(o);
}

static void sweep_children(mui_obj_t *parent)
{
    mui_obj_t **link = &parent->child;
    while (*link) {
        mui_obj_t *ch = *link;
        if (ch->flags & MUI_F_DEAD) {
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
    g_ui.sweeping = true;
    while (g_ui.dead_pending) {
        g_ui.dead_pending = false;
        sweep_children(&g_screen);
    }
    g_ui.sweeping = false;
}

bool mui_obj_valid(const mui_obj_t *o)
{
    const mui_obj_t *p = &g_screen;
    if (!o) return false;
    while (p) {                                     /* a walk with no recursion */
        if (p == o) return !(p->flags & MUI_F_DEAD);
        if (p->child && !(p->flags & MUI_F_DEAD)) { p = p->child; continue; }
        while (p && !p->next) p = p->parent;
        if (p) p = p->next;
    }
    return false;
}

void mui_obj_delete(mui_obj_t *o)
{
    if (!o || (o->flags & MUI_F_DEAD)) return;
    if (o == &g_screen) {
        enter();                /* keep the children linked during the walk */
        for (mui_obj_t *ch = o->child; ch; ch = ch->next) mui_obj_delete(ch);
        leave();
        return;
    }
    mui_obj_invalidate(o);
    mark_dead(o);
    g_ui.dead_pending = true;
    g_ui.layout_dirty = true;
    if (g_ui.depth == 0 && !g_ui.sweeping) sweep();
}

/* ----------------------------------------------------------- layout, draw */

static void layout(mui_obj_t *o)
{
    if (o->flags & MUI_F_DEAD) return;
    if (o->cls->layout) o->cls->layout(o);
    for (mui_obj_t *ch = o->child; ch; ch = ch->next) {
        if (ch->flags & MUI_F_FILL) set_rect(ch, mui_rect(0, 0, o->rect.w, o->rect.h));
        layout(ch);
    }
}

void mui_tree_layout(void)
{
    if (!g_ui.layout_dirty) return;
    layout(&g_screen);
    g_ui.layout_dirty = false;
}

static void draw(mui_obj_t *o, mui_canvas_t *c, int ox, int oy)
{
    if (o->flags & MUI_F_GONE) return;
    mui_rect_t r = mui_rect(ox + o->rect.x, oy + o->rect.y, o->rect.w, o->rect.h);
    mui_rect_t saved = c->clip, clip = r, inner = r;
    int b = bleed(o);
    if (b) clip = mui_rect(r.x - b, r.y - b, r.w + 2 * b, r.h + 2 * b);    /* the shadow */
    if (!mui_rect_intersect(&clip, saved)) return;
#if MUI_USE_OPACITY
    uint8_t outer_alpha = 255;
    if (o->fade) {                  /* children inherit the object's opacity */
        outer_alpha = mui_set_draw_alpha(255);
        mui_set_draw_alpha((uint8_t)((uint32_t)outer_alpha * (255u - o->fade) / 255u));
    }
#endif
    c->clip = clip;
    if (o->cls->draw) o->cls->draw(o, c, r);
    if (b && !mui_rect_intersect(&inner, saved)) inner = mui_rect(0, 0, 0, 0);
    if (b) c->clip = inner;
    for (mui_obj_t *ch = o->child; ch; ch = ch->next)
        if (!(ch->flags & MUI_F_OVERLAY)) draw(ch, c, r.x, r.y);
    if ((o->flags & MUI_F_FOCUSED) && o->cls->focus && r.w > 4 && r.h > 4) {
        mui_draw_frame(c, r, g_style.text);
        if (o == g_ui.focus && g_ui.editing)      /* an encoder is adjusting it */
            mui_draw_frame(c, mui_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2), g_style.text);
    }
#if MUI_USE_OPACITY
    if (o->fade) mui_set_draw_alpha(outer_alpha);
#endif
    c->clip = saved;
}

void mui_tree_draw(mui_canvas_t *c)
{
    draw(&g_screen, c, 0, 0);
    for (mui_obj_t *ch = g_screen.child; ch; ch = ch->next)
        if (ch->flags & MUI_F_OVERLAY) draw(ch, c, 0, 0);
}

static void tick(mui_obj_t *o, uint32_t ms)
{
    if (o->flags & MUI_F_DEAD) return;
    if (o->cls->tick) o->cls->tick(o, ms);
    for (mui_obj_t *ch = o->child; ch; ch = ch->next) tick(ch, ms);
}

void mui_tick(uint32_t ms)
{
    enter();
    mui_time_add(ms);
#if MUI_USE_ANIM
    mui_anim_tick(ms);
#endif
#if MUI_USE_GESTURES
    if (g_ui.lp_armed && g_ui.gtarget) {
        g_ui.lp_ms += ms;
        if (g_ui.lp_ms >= MUI_LONG_PRESS_MS) {
            g_ui.lp_armed = false;
            g_ui.was_long = true;
            emit_up(g_ui.gtarget, MUI_EV_LONG_PRESS);
        }
    }
#endif
    tick(&g_screen, ms);
    leave();
#if MUI_USE_PAGES
    if (mui_rt_hook) mui_rt_hook(ms, false);        /* after `leave()`, so that a page change frees the old page first */
#endif
}

/* ------------------------------------------------------------------ focus */

void mui_focus(mui_obj_t *o)
{
    if (o == g_ui.focus || (o && (o->flags & MUI_F_DEAD))) return;
    set_flag(g_ui.focus, MUI_F_FOCUSED, false);
    g_ui.focus = o;
    g_ui.editing = false;
    set_flag(o, MUI_F_FOCUSED, true);
}

void mui_popup_set(mui_obj_t *o)
{
    if (o && (o->flags & MUI_F_DEAD)) return;
    if (g_ui.popup && g_ui.popup != o) mui_obj_set_hidden(g_ui.popup, true);
    g_ui.popup = o;
    if (o) {
        o->flags |= MUI_F_OVERLAY;
        mui_obj_set_hidden(o, false);
        mui_obj_invalidate(o);
    }
}

/* Depth-first walk over focusable objects, remembering neighbours of focus */
typedef struct { mui_obj_t *first, *last, *prev, *next; bool seen; } walk_t;

static void walk(mui_obj_t *o, walk_t *w)
{
    if (o->flags & (MUI_F_GONE | MUI_F_DISABLED)) return;
    if (o->cls->focus) {
        if (!w->first) w->first = o;
        if (o == g_ui.focus) { w->seen = true; w->prev = w->last; }
        else if (w->seen && !w->next) w->next = o;
        w->last = o;
    }
    for (mui_obj_t *ch = o->child; ch; ch = ch->next) walk(ch, w);
}

static void focus_step(int dir)
{
    walk_t w = { NULL, NULL, NULL, NULL, false };
    walk(g_ui.popup ? g_ui.popup : &g_screen, &w);
    mui_obj_t *to = dir > 0 ? (w.seen && w.next ? w.next : w.first)
                            : (w.seen && w.prev ? w.prev : w.last);
    mui_focus(to);
}

/* ------------------------------------------------------------------ input */

#if MUI_USE_TOUCH_EXTRAS
static bool blocks(const mui_obj_t *o)
{
    if (o->touch & MUI_TOUCH_BLOCK) return true;
    return o->cb || o->cls->input || !(o->cls->through || (o->touch & MUI_TOUCH_EMPTY));
}

/* Finds the object for a touch. `solid` becomes true if the object, or one that
 * it is in, keeps the touch from what is under it. If nothing under an object
 * does, the touch belongs to the object after all. */
static mui_obj_t *hit(mui_obj_t *o, int ox, int oy, int x, int y, bool *solid)
{
    if (o->flags & MUI_F_GONE) return NULL;
    mui_rect_t r = mui_rect(ox + o->rect.x, oy + o->rect.y, o->rect.w, o->rect.h);
    if (!mui_rect_has(r, x, y)) return NULL;
    mui_obj_t *found = NULL;
    for (mui_obj_t *ch = o->child; ch; ch = ch->next) {
        if (ch->flags & MUI_F_OVERLAY) continue;
        bool s = false;
        mui_obj_t *h = hit(ch, r.x, r.y, x, y, &s);
        if (h && (s || !*solid)) found = h;     /* later siblings are on top */
        if (s) *solid = true;
    }
    if (*solid || (o->touch & MUI_TOUCH_PASS)) return found;
    *solid = blocks(o);
    return found ? found : o;
}
#else
static mui_obj_t *hit(mui_obj_t *o, int ox, int oy, int x, int y)
{
    if (o->flags & MUI_F_GONE) return NULL;
    mui_rect_t r = mui_rect(ox + o->rect.x, oy + o->rect.y, o->rect.w, o->rect.h);
    if (!mui_rect_has(r, x, y)) return NULL;
    mui_obj_t *found = o;
    for (mui_obj_t *ch = o->child; ch; ch = ch->next) {
        if (ch->flags & MUI_F_OVERLAY) continue;
        mui_obj_t *h = hit(ch, r.x, r.y, x, y);
        if (h) found = h;       /* later siblings are on top */
    }
    return found;
}
#endif

/* Offer an input to o, then to its ancestors; returns whoever took it */
static mui_obj_t *bubble(mui_obj_t *o, const mui_input_t *in)
{
    if (mui_is_disabled(o)) return NULL;
    for (; o; o = o->parent)
        if (o->cls->input && o->cls->input(o, in)) return o;
    return NULL;
}

static mui_obj_t *pick(int x, int y)
{
    mui_obj_t *top = g_ui.popup ? g_ui.popup : &g_screen;
#if MUI_USE_TOUCH_EXTRAS
    bool solid = false;
    return hit(top, 0, 0, x, y, &solid);
#else
    return hit(top, 0, 0, x, y);
#endif
}

#if MUI_USE_MULTITOUCH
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
    int32_t dx = g_ui.x2 - g_ui.x, dy = g_ui.y2 - g_ui.y;
    uint32_t scale;
    g_ui.pinch.distance = isqrt((uint32_t)(dx * dx + dy * dy));
    g_ui.pinch.cx = (int16_t)((g_ui.x + g_ui.x2) / 2);
    g_ui.pinch.cy = (int16_t)((g_ui.y + g_ui.y2) / 2);
    scale = g_ui.pinch_d0 ? (uint32_t)g_ui.pinch.distance * 256u / g_ui.pinch_d0 : 256u;
    g_ui.pinch.scale = (uint16_t)(scale > 65535u ? 65535u : scale);
}

static void pinch_update(void)
{
    pinch_measure();
    emit_up(g_ui.pinch_target, MUI_EV_PINCH);
}

static void pinch_end(void)
{
    if (!g_ui.pinch.active) return;
    g_ui.pinch.active = false;
    emit_up(g_ui.pinch_target, MUI_EV_PINCH_END);
}

const mui_pinch_t *mui_pinch(void) { return &g_ui.pinch; }
#endif

#if MUI_USE_GESTURES
const mui_gesture_t *mui_gesture(void) { return &g_ui.gesture; }

/* Sends MUI_EV_SWIPE to o if the press that ended a moment ago was a quick move */
static void swipe_check(mui_obj_t *o, int x, int y)
{
    int dx = x - g_ui.press_x, dy = y - g_ui.press_y;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, major = ax >= ay ? ax : ay;
    uint32_t dt = mui_ticks() - g_ui.press_t, speed;
    if (major < MUI_SWIPE_MIN) return;
    speed = dt ? (uint32_t)major * 1000u / dt : 65535u;
    if (speed > 65535u) speed = 65535u;
    if (speed < MUI_SWIPE_SPEED) return;
    g_ui.gesture.dx = (int16_t)dx;
    g_ui.gesture.dy = (int16_t)dy;
    g_ui.gesture.speed = (uint16_t)speed;
    g_ui.gesture.dir = ax >= ay ? (dx < 0 ? MUI_SWIPE_LEFT : MUI_SWIPE_RIGHT) : (dy < 0 ? MUI_SWIPE_UP : MUI_SWIPE_DOWN);
    emit_up(o, MUI_EV_SWIPE);
}
#endif

static void pointer(int16_t x, int16_t y, bool pressed)
{
    mui_input_t in = { .type = MUI_IN_PRESS, .x = x, .y = y,
                       .dx = (int16_t)(x - g_ui.x), .dy = (int16_t)(y - g_ui.y) };
    bool moved = x != g_ui.x || y != g_ui.y;
    mui_tree_layout();
    g_ui.x = x;
    g_ui.y = y;
#if MUI_USE_MULTITOUCH
    if (g_ui.pinch.active && g_ui.down && pressed && moved) pinch_update();
#endif

    if (pressed && !g_ui.down) {
        g_ui.down = true;
        g_ui.press_x = x;
        g_ui.press_y = y;
        mui_obj_t *target = pick(x, y);
        if (!target) {          /* press outside a popup only closes it */
            mui_popup_set(NULL);
            return;
        }
        g_ui.hover = target;
#if GTARGET
        g_ui.gtarget = target;
#endif
        g_ui.press = live(bubble(target, &in));    /* the handler may have deleted it */
#if MUI_USE_GESTURES
        g_ui.lp_ms = 0;
        g_ui.lp_armed = g_ui.gtarget != NULL;
        g_ui.was_long = false;
#endif
#if MUI_USE_GESTURES
        g_ui.press_t = mui_ticks();
#endif
        if (g_ui.press) {
            set_flag(g_ui.press, MUI_F_PRESSED, true);
            if (g_ui.press->cls->focus) mui_focus(g_ui.press);
        }
    } else if (pressed && moved && g_ui.press) {
        in.type = MUI_IN_DRAG;
        in.travel = mui_clamp16((x > g_ui.press_x ? x - g_ui.press_x : g_ui.press_x - x) +
                                (y > g_ui.press_y ? y - g_ui.press_y : g_ui.press_y - y), 0, 32767);
#if MUI_USE_GESTURES
        if (in.travel > MUI_TOUCH_SLOP) g_ui.lp_armed = false;
#endif
        mui_obj_t *taker = live(bubble(g_ui.press, &in));
        if (g_ui.press && taker && taker != g_ui.press) {     /* e.g. a scroll view takes over */
            set_flag(g_ui.press, MUI_F_PRESSED, false);
            g_ui.press = taker;
        }
#if MUI_USE_TOUCH_EXTRAS
        /* The look follows the finger. A slider keeps the press, so it keeps the look. */
        else if (g_ui.press && g_ui.press->cls->focus == MUI_FOCUS_CLICK)
            set_flag(g_ui.press, MUI_F_PRESSED, mui_rect_has(mui_obj_screen_rect(g_ui.press), x, y));
#endif
    } else if (!pressed && g_ui.down) {
        g_ui.down = false;
        mui_obj_t *o = g_ui.press;
        g_ui.press = NULL;
#if GTARGET
#if MUI_USE_GESTURES || MUI_USE_TOUCH_EXTRAS
        mui_obj_t *gt = g_ui.gtarget;
#endif
        g_ui.gtarget = NULL;
#endif
#if MUI_USE_MULTITOUCH
        pinch_end();
#endif
#if MUI_USE_GESTURES
        bool was_long = g_ui.was_long;         /* a long press ends without a click */
        g_ui.lp_armed = g_ui.was_long = false;
#else
        bool was_long = false;
#endif
#if MUI_USE_TOUCH_EXTRAS
        bool taken = was_long || !gt || mui_is_disabled(gt);
#endif
        if (o) {
            in.type = MUI_IN_RELEASE;
            in.inside = !was_long && mui_rect_has(mui_obj_screen_rect(o), x, y);
            set_flag(o, MUI_F_PRESSED, false);
            bool used = !mui_is_disabled(o) && o->cls->input && o->cls->input(o, &in);
#if MUI_USE_TOUCH_EXTRAS
            taken = taken || used || o->cls->focus == MUI_FOCUS_CLICK;
#else
            (void)used;
#endif
        }
#if MUI_USE_TOUCH_EXTRAS
        /* Nothing used the press, so a tap is a click on what is under the finger. */
        int tx = x - g_ui.press_x, ty = y - g_ui.press_y;
        if (!taken && (tx < 0 ? -tx : tx) + (ty < 0 ? -ty : ty) <= MUI_TOUCH_SLOP && !gt->cls->closed)
            emit_up(gt, MUI_EV_CLICKED);
#endif
#if MUI_USE_GESTURES
        if (!was_long) swipe_check(gt, x, y);
#endif
    } else if (!pressed && moved) {
        mui_obj_t *h = pick(x, y);
        if (h != g_ui.hover) {
            if (g_ui.hover && g_ui.hover->cls->focus) set_flag(g_ui.hover, MUI_F_HOVERED, false);
            g_ui.hover = h;
            if (h && h->cls->focus) set_flag(h, MUI_F_HOVERED, true);
        }
    }
}

void mui_input_pointer(int16_t x, int16_t y, bool pressed)
{
    enter();
    pointer(x, y, pressed);
    leave();
}

#if MUI_USE_MULTITOUCH
void mui_input_pointer2(int16_t x, int16_t y, bool pressed)
{
    enter();
    mui_tree_layout();
    if (pressed && !g_ui.down2) {
        if (g_ui.down) {
            g_ui.down2 = true;
            g_ui.x2 = x;
            g_ui.y2 = y;
            if (g_ui.press) { set_flag(g_ui.press, MUI_F_PRESSED, false); g_ui.press = NULL; }  /* no click, no drag */
#if MUI_USE_GESTURES
            g_ui.lp_armed = false;
#endif
#if GTARGET
            g_ui.gtarget = NULL;            /* a pinch is no long press and no swipe */
#endif
            g_ui.pinch_d0 = 1;
            pinch_measure();
            g_ui.pinch_d0 = g_ui.pinch.distance ? g_ui.pinch.distance : 1;
            g_ui.pinch.scale = 256;
            g_ui.pinch.active = true;
            g_ui.pinch_target = live(pick(g_ui.pinch.cx, g_ui.pinch.cy));
        }
    } else if (pressed && g_ui.down2) {
        if (x != g_ui.x2 || y != g_ui.y2) {
            g_ui.x2 = x;
            g_ui.y2 = y;
            if (g_ui.pinch.active) pinch_update();
        }
    } else if (!pressed && g_ui.down2) {
        g_ui.down2 = false;
        pinch_end();
    }
    leave();
}
#endif

bool mui_is_held(const mui_obj_t *o) { return o == g_ui.press; }

bool mui_hovering(const mui_obj_t *target)
{
    for (const mui_obj_t *o = g_ui.hover; o; o = o->parent)
        if (o == target) return true;
    return false;
}

void mui_input_wheel(int16_t x, int16_t y, int16_t delta)
{
    mui_input_t in = { .type = MUI_IN_WHEEL, .x = x, .y = y, .dy = delta };
    enter();
    mui_tree_layout();
    mui_obj_t *target = pick(x, y);
    if (target) bubble(target, &in);
    leave();
}

void mui_input_key(uint32_t key)
{
    mui_input_t in = { .type = MUI_IN_KEY, .key = key };
    enter();
    mui_tree_layout();
    if (key == MUI_KEY_ESC && g_ui.popup) mui_popup_set(NULL);
    else if (g_ui.focus && key != MUI_KEY_NEXT && key != MUI_KEY_PREV && bubble(g_ui.focus, &in)) { /* handled */ }
    else if (key == MUI_KEY_NEXT || key == MUI_KEY_DOWN || key == MUI_KEY_RIGHT) focus_step(1);
    else if (key == MUI_KEY_PREV || key == MUI_KEY_UP || key == MUI_KEY_LEFT) focus_step(-1);
    leave();
}

void mui_input_encoder(int16_t steps, bool button_clicked)
{
    if (button_clicked) {
        if (g_ui.focus && g_ui.focus->cls->focus == MUI_FOCUS_ADJUST) {
            g_ui.editing = !g_ui.editing;
            mui_obj_invalidate(g_ui.focus);    /* the outline changes */
        }
        else mui_input_key(MUI_KEY_ENTER);
    }
    for (; steps > 0; steps--) mui_input_key(g_ui.editing ? MUI_KEY_RIGHT : MUI_KEY_NEXT);
    for (; steps < 0; steps++) mui_input_key(g_ui.editing ? MUI_KEY_LEFT : MUI_KEY_PREV);
}
