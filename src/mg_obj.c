/* Object tree, drawing order, input routing and focus */
#include "mg_internal.h"

static void screen_draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r);
static const mg_class_t screen_class = { .draw = screen_draw };
const mg_class_t mg_plain_class = { 0 };

static mg_obj_t g_screen = { .cls = &screen_class };
static mg_style_t g_style = {
    MG_RGB(240, 240, 240), MG_RGB(255, 255, 255), MG_RGB(180, 180, 180), MG_RGB(91, 155, 213),
    MG_RGB(96, 163, 223), MG_RGB(80, 80, 80), MG_RGB(205, 205, 205), 3, NULL
};

static mg_obj_t *g_popup, *g_focus, *g_press, *g_hover;
static bool g_layout_dirty, g_down, g_editing;
static int16_t g_x, g_y, g_press_x, g_press_y;

static void screen_draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    (void)o;
    mg_draw_fill(c, r, g_style.background);
}

mg_style_t *mg_style(void) { return &g_style; }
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
    if (mg_is_disabled(o)) return g_style.disabled;
    if (o->flags & (MG_F_HOVERED | MG_F_FOCUSED | MG_F_PRESSED)) {
        if (normal == g_style.accent) return g_style.accent_hover;
    }
    return normal;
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
    if (!parent || size < sizeof(mg_obj_t)) return NULL;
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

mg_rect_t mg_obj_screen_rect(const mg_obj_t *o)
{
    mg_rect_t r = o->rect;
    for (const mg_obj_t *p = o->parent; p; p = p->parent) {
        r.x = (int16_t)(r.x + p->rect.x);
        r.y = (int16_t)(r.y + p->rect.y);
    }
    return r;
}

void mg_obj_invalidate(mg_obj_t *o)
{
    if (!o) return;
    mg_rect_t r = mg_obj_screen_rect(o);
    for (const mg_obj_t *p = o; p; p = p->parent) {
        if (p->flags & MG_F_HIDDEN) return;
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
    if (o) set_rect(o, mg_rect(o->rect.x, o->rect.y, w, h));
}

static void set_flag(mg_obj_t *o, uint8_t flag, bool on)
{
    if (!o || !!(o->flags & flag) == on) return;
    mg_obj_invalidate(o);
    o->flags = (uint8_t)(on ? o->flags | flag : o->flags & ~flag);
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

void mg_emit(mg_obj_t *o, mg_event_t ev)
{
    if (o && o->cb) o->cb(o, ev, o->user);
}

static void forget_in(mg_obj_t *o, const mg_obj_t *dead)
{
    if (o->cls->forget) o->cls->forget(o, dead);
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) forget_in(ch, dead);
}

void mg_obj_delete(mg_obj_t *o)
{
    if (!o) return;
    while (o->child) mg_obj_delete(o->child);
    if (o == &g_screen) return;

    mg_obj_invalidate(o);
    if (o == g_popup) g_popup = NULL;
    if (o == g_focus) { g_focus = NULL; g_editing = false; }
    if (o == g_press) g_press = NULL;
    if (o == g_hover) g_hover = NULL;
    mg_obj_t **link = &o->parent->child;
    while (*link != o) link = &(*link)->next;
    *link = o->next;
    forget_in(&g_screen, o);
    if (o->cls->destroy) o->cls->destroy(o);
    mg_free(o);
    g_layout_dirty = true;
}

/* ----------------------------------------------------------- layout, draw */

static void layout(mg_obj_t *o)
{
    if (o->cls->layout) o->cls->layout(o);
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) layout(ch);
}

void mg_tree_layout(void)
{
    if (!g_layout_dirty) return;
    layout(&g_screen);
    g_layout_dirty = false;
}

static void draw(mg_obj_t *o, mg_canvas_t *c, int ox, int oy)
{
    if (o->flags & MG_F_HIDDEN) return;
    mg_rect_t r = mg_rect(ox + o->rect.x, oy + o->rect.y, o->rect.w, o->rect.h);
    mg_rect_t saved = c->clip, clip = r;
    if (!mg_rect_intersect(&clip, saved)) return;
    c->clip = clip;
    if (o->cls->draw) o->cls->draw(o, c, r);
    for (mg_obj_t *ch = o->child; ch; ch = ch->next)
        if (!(ch->flags & MG_F_OVERLAY)) draw(ch, c, r.x, r.y);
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
    if (o->cls->tick) o->cls->tick(o, ms);
    for (mg_obj_t *ch = o->child; ch; ch = ch->next) tick(ch, ms);
}

void mg_tick(uint32_t ms) { tick(&g_screen, ms); }

/* ------------------------------------------------------------------ focus */

void mg_focus(mg_obj_t *o)
{
    if (o == g_focus) return;
    set_flag(g_focus, MG_F_FOCUSED, false);
    g_focus = o;
    g_editing = false;
    set_flag(o, MG_F_FOCUSED, true);
}

void mg_popup_set(mg_obj_t *o)
{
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
    if (o->flags & (MG_F_HIDDEN | MG_F_DISABLED)) return;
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
    if (o->flags & MG_F_HIDDEN) return NULL;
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

void mg_input_pointer(int16_t x, int16_t y, bool pressed)
{
    mg_input_t in = { MG_IN_PRESS, x, y, (int16_t)(x - g_x), (int16_t)(y - g_y), 0, false };
    bool moved = x != g_x || y != g_y;
    mg_tree_layout();
    g_x = x;
    g_y = y;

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
        g_press = bubble(target, &in);
        if (g_press) {
            set_flag(g_press, MG_F_PRESSED, true);
            if (g_press->cls->focus) mg_focus(g_press);
        }
    } else if (pressed && moved && g_press) {
        in.type = MG_IN_DRAG;
        in.travel = mg_clamp16((x > g_press_x ? x - g_press_x : g_press_x - x) +
                               (y > g_press_y ? y - g_press_y : g_press_y - y), 0, 32767);
        mg_obj_t *taker = bubble(g_press, &in);
        if (taker && taker != g_press) {    /* e.g. a scroll view takes over */
            set_flag(g_press, MG_F_PRESSED, false);
            g_press = taker;
        }
    } else if (!pressed && g_down) {
        g_down = false;
        mg_obj_t *o = g_press;
        g_press = NULL;
        if (o) {
            in.type = MG_IN_RELEASE;
            in.inside = mg_rect_has(mg_obj_screen_rect(o), x, y);
            set_flag(o, MG_F_PRESSED, false);
            if (!mg_is_disabled(o) && o->cls->input) o->cls->input(o, &in);
        }
    } else if (!pressed && moved) {
        mg_obj_t *h = pick(x, y);
        if (h != g_hover) {
            if (g_hover && g_hover->cls->focus) set_flag(g_hover, MG_F_HOVERED, false);
            g_hover = h;
            if (h && h->cls->focus) set_flag(h, MG_F_HOVERED, true);
        }
    }
}

bool mg_hovering(const mg_obj_t *target)
{
    for (const mg_obj_t *o = g_hover; o; o = o->parent)
        if (o == target) return true;
    return false;
}

void mg_input_wheel(int16_t x, int16_t y, int16_t delta)
{
    mg_input_t in = { MG_IN_WHEEL, x, y, 0, delta, 0, false };
    mg_tree_layout();
    mg_obj_t *target = pick(x, y);
    if (target) bubble(target, &in);
}

void mg_input_key(uint32_t key)
{
    mg_input_t in = { MG_IN_KEY, 0, 0, 0, 0, key, false };
    mg_tree_layout();
    if (key == MG_KEY_ESC && g_popup) { mg_popup_set(NULL); return; }
    if (g_focus && key != MG_KEY_NEXT && key != MG_KEY_PREV && bubble(g_focus, &in)) return;
    if (key == MG_KEY_NEXT || key == MG_KEY_DOWN || key == MG_KEY_RIGHT) focus_step(1);
    else if (key == MG_KEY_PREV || key == MG_KEY_UP || key == MG_KEY_LEFT) focus_step(-1);
}

void mg_input_encoder(int16_t steps, bool button_clicked)
{
    if (button_clicked) {
        if (g_focus && g_focus->cls->focus == MG_FOCUS_ADJUST) g_editing = !g_editing;
        else mg_input_key(MG_KEY_ENTER);
    }
    for (; steps > 0; steps--) mg_input_key(g_editing ? MG_KEY_RIGHT : MG_KEY_NEXT);
    for (; steps < 0; steps++) mg_input_key(g_editing ? MG_KEY_LEFT : MG_KEY_PREV);
}
