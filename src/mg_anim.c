/* The animator: easing curves, a small pool of running animations, and
 * helpers that animate the properties of an object. */
#include "mg_internal.h"

#if MG_CFG_ANIM

/* ----------------------------------------------------------------- easing */

/* All the curves work on a progress p from 0 to 1024, and return a value from
 * 0 to about 1024. */
#if MG_CFG_EASING_EXTRA
static int32_t bounce_out(int32_t x)
{
    if (x < 372) return (int32_t)((7744 * x * x) >> 20);
    if (x < 745) { x -= 558; return (int32_t)((7744 * x * x) >> 20) + 768; }
    if (x < 931) { x -= 838; return (int32_t)((7744 * x * x) >> 20) + 960; }
    x -= 977;
    return (int32_t)((7744 * x * x) >> 20) + 1008;
}
#endif

static int32_t curve(mg_ease_t ease, int32_t p)
{
    switch (ease) {
    case MG_EASE_IN: return p * p / 1024;
    case MG_EASE_OUT: return 1024 - (1024 - p) * (1024 - p) / 1024;
    case MG_EASE_IN_OUT:
        return p < 512 ? 2 * p * p / 1024 : 1024 - 2 * (1024 - p) * (1024 - p) / 1024;
#if MG_CFG_EASING_EXTRA
    case MG_EASE_OVERSHOOT: {
        int32_t u = p - 1024, sq = u * u / 1024, cube = u * sq / 1024;
        return 1024 + 2767 * cube / 1024 + 1743 * sq / 1024;
    }
    case MG_EASE_BOUNCE: return bounce_out(p);
#endif
    default: return p;
    }
}

int32_t mg_ease(mg_ease_t ease, int32_t from, int32_t to, uint32_t t, uint32_t d)
{
    if (d == 0 || t >= d) return to;
    int32_t p = (int32_t)((uint64_t)t * 1024u / d);
    return from + (int32_t)(((int64_t)(to - from) * curve(ease, p)) >> 10);
}

/* --------------------------------------------------------------------- pool */

typedef struct {
    mg_anim_t a;
    uint32_t t;                 /* time into the current play */
    uint32_t wait;              /* delay left */
    int16_t plays_left;         /* extra plays left */
    bool used, back;            /* back: a yoyo is on its way back */
} slot_t;

static slot_t g_pool[MG_CFG_ANIM_MAX];

bool mg_anim_start(const mg_anim_t *a)
{
    slot_t *free_slot = NULL;
    if (!a || !a->set) return false;
    for (int i = 0; i < MG_CFG_ANIM_MAX; i++) {
        slot_t *s = &g_pool[i];
        if (s->used && s->a.target == a->target && s->a.set == a->set) { free_slot = s; break; }
        if (!s->used && !free_slot) free_slot = s;
    }
    if (!free_slot) return false;
    memset(free_slot, 0, sizeof *free_slot);
    free_slot->a = *a;
    free_slot->wait = a->delay_ms;
    free_slot->plays_left = a->repeat;
    free_slot->used = true;
    if (!a->delay_ms) a->set(a->target, a->from);
    return true;
}

void mg_anim_cancel(void *target)
{
    for (int i = 0; i < MG_CFG_ANIM_MAX; i++)
        if (g_pool[i].used && g_pool[i].a.target == target) g_pool[i].used = false;
}

bool mg_anim_running(const void *target)
{
    for (int i = 0; i < MG_CFG_ANIM_MAX; i++)
        if (g_pool[i].used && g_pool[i].a.target == target) return true;
    return false;
}

void mg_anim_reset(void)
{
    memset(g_pool, 0, sizeof g_pool);
}

/* Callbacks may start, cancel, or replace animations, so each step copies what
 * it needs and looks at the slot again afterwards. */
void mg_anim_tick(uint32_t ms)
{
    for (int i = 0; i < MG_CFG_ANIM_MAX; i++) {
        slot_t *s = &g_pool[i];
        if (!s->used) continue;
        if (s->wait) {
            if (ms < s->wait) { s->wait -= ms; continue; }
            uint32_t extra = ms - s->wait;
            s->wait = 0;
            s->a.set(s->a.target, s->a.from);
            if (!g_pool[i].used || !extra) continue;
            s->t = extra;
        } else {
            s->t += ms;
        }
        mg_anim_t a = s->a;
        int32_t from = s->back ? a.to : a.from, to = s->back ? a.from : a.to;
        if (s->t < a.duration_ms) {
            a.set(a.target, mg_ease(a.ease, from, to, s->t, a.duration_ms));
            continue;
        }
        a.set(a.target, to);
        s = &g_pool[i];
        if (!s->used || s->a.set != a.set || s->a.target != a.target) continue;
        s->t = 0;
        if (a.yoyo && !s->back) { s->back = true; continue; }
        s->back = false;
        if (s->plays_left != 0) {
            if (s->plays_left > 0) s->plays_left--;
            continue;
        }
        s->used = false;
        if (a.done) a.done(a.target, a.user);
    }
}

/* --------------------------------------------------------------- properties */

static void set_x(void *o, int32_t v) { mg_obj_set_pos((mg_obj_t *)o, (int16_t)v, ((mg_obj_t *)o)->rect.y); }
static void set_y(void *o, int32_t v) { mg_obj_set_pos((mg_obj_t *)o, ((mg_obj_t *)o)->rect.x, (int16_t)v); }
static void set_w(void *o, int32_t v) { mg_obj_set_size((mg_obj_t *)o, (int16_t)v, ((mg_obj_t *)o)->rect.h); }
static void set_h(void *o, int32_t v) { mg_obj_set_size((mg_obj_t *)o, ((mg_obj_t *)o)->rect.w, (int16_t)v); }
#if MG_CFG_OPACITY
static void set_opacity(void *o, int32_t v) { mg_obj_set_opacity((mg_obj_t *)o, (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v)); }
#endif

bool mg_obj_animate(mg_obj_t *o, mg_prop_t prop, int32_t to, uint16_t duration_ms, mg_ease_t ease)
{
    mg_anim_t a;
    if (!o || (o->flags & MG_F_DEAD)) return false;
    memset(&a, 0, sizeof a);
    a.target = o;
    a.to = to;
    a.duration_ms = duration_ms;
    a.ease = ease;
    switch (prop) {
    case MG_PROP_X: a.set = set_x; a.from = o->rect.x; break;
    case MG_PROP_Y: a.set = set_y; a.from = o->rect.y; break;
    case MG_PROP_WIDTH: a.set = set_w; a.from = o->rect.w; break;
    case MG_PROP_HEIGHT: a.set = set_h; a.from = o->rect.h; break;
#if MG_CFG_OPACITY
    case MG_PROP_OPACITY: a.set = set_opacity; a.from = 255 - o->fade; break;
#endif
    default: return false;
    }
    if (a.from == to) return true;      /* nothing to do */
    return mg_anim_start(&a);
}

#else
typedef int mg_unused_t;
#endif
