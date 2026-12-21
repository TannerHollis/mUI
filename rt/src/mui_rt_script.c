/* SPDX-License-Identifier: Apache-2.0 */
/* Services for script engines that don't belong to one language: timers,
 * functions that scripts call in C, and a log. */
#include <string.h>

#include "mui_rt_internal.h"

/* ---------------------------------------------------------------------- log */

static mui_rt_log_t g_log;

void mui_rt_set_log(mui_rt_log_t log) { g_log = log; }

void mui_rt_log(const char *text)
{
    if (g_log && text) g_log(text);
}

/* The runtime builds its few short texts itself, so that the firmware needs no `printf()` */
char *mui_rt_add_text(char *to, const char *text, size_t max)
{
    while (max-- && *text) *to++ = *text++;
    *to = 0;
    return to;
}

void mui_rt_log_about(const char *about, const char *what, const char *detail)
{
    char text[128], *p = mui_rt_add_text(text, about, 31);
    if (what) p = mui_rt_add_text(mui_rt_add_text(p, ": ", 2), what, 63);
    if (detail && *detail) mui_rt_add_text(mui_rt_add_text(p, ": ", 2), detail, 24);
    mui_rt_log(text);
}

#if MUI_USE_SCRIPTS

/* ------------------------------------------------------------------- natives */

static const mui_rt_native_t *const *g_natives;
static size_t g_native_count;

void mui_rt_set_natives(const mui_rt_native_t *const *natives, size_t count)
{
    g_natives = natives;
    g_native_count = count;
}

bool mui_rt_call_native(const char *name, const char *arg, int32_t *result)
{
    for (size_t i = 0; i < g_native_count; i++)
        if (!strcmp(g_natives[i]->name, name)) {
            int32_t r = g_natives[i]->fn(arg);
            if (result) *result = r;
            return true;
        }
    return false;
}

/* -------------------------------------------------------------------- timers */

#if MUI_USE_TIMERS

typedef struct {
    uint32_t left, period;
    uint16_t id;
    bool repeat;
    char handler[MUI_MAX_TIMER_NAME];
} timer_t_;

static timer_t_ g_timer[MUI_MAX_TIMERS];
static uint16_t g_next_id;

int mui_rt_timer_start(uint32_t ms, bool repeat, const char *handler)
{
    size_t n = handler ? strlen(handler) : 0;
    if (!n || n >= MUI_MAX_TIMER_NAME) return 0;
    for (int i = 0; i < MUI_MAX_TIMERS; i++)
        if (!g_timer[i].id) {
            if (++g_next_id == 0) g_next_id = 1;
            g_timer[i].id = g_next_id;
            g_timer[i].left = g_timer[i].period = ms ? ms : 1;
            g_timer[i].repeat = repeat;
            memcpy(g_timer[i].handler, handler, n + 1);
            return g_timer[i].id;
        }
    return 0;
}

bool mui_rt_timer_cancel(int id)
{
    for (int i = 0; i < MUI_MAX_TIMERS; i++)
        if (id && g_timer[i].id == id) { g_timer[i].id = 0; return true; }
    return false;
}

void mui_rt_timer_cancel_all(void) { memset(g_timer, 0, sizeof g_timer); }

void mui_rt_timers_run(uint32_t ms)
{
    for (int i = 0; i < MUI_MAX_TIMERS; i++) {
        timer_t_ *t = &g_timer[i];
        if (!t->id) continue;
        if (ms < t->left) { t->left -= ms; continue; }
        char name[MUI_MAX_TIMER_NAME];
        memcpy(name, t->handler, sizeof name);
        if (t->repeat) t->left = t->period; else t->id = 0;
        /* The handler can start and cancel timers, so nothing here uses `t` afterward */
        mui_rt_call_function(name);
    }
}

#endif /* MUI_USE_TIMERS */

#endif /* MUI_USE_SCRIPTS */
