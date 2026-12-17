/* Flick scrolling. A widget feeds this module its drag distances, and asks it
 * how far to move on each tick after the finger lifts. Speeds are in pixels per
 * second, kept with 8 fractional bits so that slow speeds still decay. */
#include "mui_internal.h"

#if MUI_CFG_KINETIC

#define MAX_SPEED 4000          /* pixels per second */
#define MIN_FLING 60            /* slower flicks don't start a fling */
#define STALE_MS 120            /* a finger that rested this long doesn't fling */

void mui_kin_press(mui_kinetic_t *k)
{
    memset(k, 0, sizeof *k);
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
    if (mui_ticks() - k->t_last > STALE_MS || (speed < MIN_FLING && speed > -MIN_FLING)) {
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

#else
typedef int mui_unused_t;
#endif
