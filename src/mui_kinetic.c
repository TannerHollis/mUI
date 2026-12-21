/* SPDX-License-Identifier: Apache-2.0 */
/* Flick scrolling. A widget feeds this module its drag distances, and asks it
 * how far to move on each tick after the finger lifts. Speeds are in pixels per
 * second, kept with 8 fractional bits so that slow speeds still decay. */
#include "mui_internal.h"

#if MUI_CFG_KINETIC

#define MAX_SPEED 4000          /* pixels per second */
#define MIN_FLING 60            /* slower flicks don't start a fling */
#define STALE_MS 120            /* a finger that rested this long doesn't fling */
#define BRAKED 150              /* past an end, a slower fling turns back */

void mui_kin_press(mui_kinetic_t *k)
{
    bool over = k->over;
    memset(k, 0, sizeof *k);
    k->over = over;
    k->t_last = mui_ticks();
}

void mui_kin_drag(mui_kinetic_t *k, int dy)
{
    uint32_t now = mui_ticks(), dt = now - k->t_last;
    k->acc = (int16_t)(k->acc + dy);
    if (dt == 0) return;                /* the clock hasn't moved: sum the distance */
    int32_t inst = (int32_t)k->acc * 1000 / (int32_t)(dt > 1000 ? 1000 : dt);
    k->v = dt > STALE_MS ? inst * 256 : (k->v + inst * 256) / 2;
    k->acc = 0;
    k->t_last = now;
}

bool mui_kin_release(mui_kinetic_t *k)
{
    int32_t speed = k->v / 256;
    if (k->over || mui_ticks() - k->t_last > STALE_MS || (speed < MIN_FLING && speed > -MIN_FLING)) {
        k->v = 0;
        return false;
    }
    if (speed > MAX_SPEED) k->v = MAX_SPEED * 256;
    if (speed < -MAX_SPEED) k->v = -MAX_SPEED * 256;
    k->flinging = true;
    k->rem = 0;
    return true;
}

int mui_kin_step(mui_kinetic_t *k, uint32_t ms)
{
    if (!k->flinging) return 0;
    if (ms > 100) ms = 100;
    k->rem += k->v * (int32_t)ms / 1000;                /* pixels * 256 */
    int px = k->rem / 256;
    k->rem -= px * 256;
    k->v -= k->v * (int32_t)ms / MUI_CFG_KINETIC_DECAY_MS;
    if (k->v < MIN_FLING * 128 / 2 && k->v > -MIN_FLING * 128 / 2) mui_kin_stop(k);
    return px;
}

void mui_kin_stop(mui_kinetic_t *k)
{
    k->flinging = false;
    k->v = 0;
    k->rem = 0;
}

int16_t mui_kin_pull(mui_kinetic_t *k, int pos, int max, int page, int dy)
{
    int next = pos - dy;
    mui_kin_drag(k, dy);
    if (k->flinging) mui_kin_stop(k);       /* the drag started on a child */
    if (max < 0) max = 0;
#if MUI_CFG_BOUNCE
    /* Past an end, the content follows at half the speed. Without a clock it
     * could never spring back, so it stops at the end. */
    if (max && mui_ticks() && (next < 0 || next > max)) {
        k->rem += dy;
        int half = k->rem / 2;
        k->rem -= half * 2;
        next = mui_clamp16(pos - half, -page / 3, max + page / 3);
        k->over = next < 0 || next > max;
        return (int16_t)next;
    }
    k->over = false;
#else
    (void)page;
#endif
    return mui_clamp16(next, 0, max);
}

int16_t mui_kin_tick(mui_kinetic_t *k, int pos, int max, int page, uint32_t ms, bool held)
{
    int d = mui_kin_step(k, ms);
    if (held) return (int16_t)pos;
    if (max < 0) max = 0;
#if MUI_CFG_BOUNCE
    if (ms > 100) ms = 100;
    if (k->flinging && max) {
        int next = pos - d;
        k->over = next < 0 || next > max;
        if (k->over) {                      /* brake hard, and then spring back */
            k->v -= k->v / 64 * (int32_t)(ms > 32 ? 64 : ms * 2);
            if (k->v < BRAKED * 256 && k->v > -BRAKED * 256) mui_kin_stop(k);
        }
        return mui_clamp16(next, -page / 3, max + page / 3);
    }
    int past = pos < 0 ? pos : pos > max ? pos - max : 0;
    if (past) {
        int back = past * (int)ms / MUI_CFG_BOUNCE_MS;
        if (!back) back = past < 0 ? -1 : 1;
        if (back < 0 ? back < past : back > past) back = past;
        k->over = back != past;
        return (int16_t)(pos - back);
    }
    k->over = false;
#else
    (void)page;
#endif
    if (!d) return (int16_t)pos;
    int16_t next = mui_clamp16(pos - d, 0, max);
    if (next == pos) mui_kin_stop(k);       /* it hit an end */
    return next;
}

#else
typedef int mui_unused_t;
#endif
