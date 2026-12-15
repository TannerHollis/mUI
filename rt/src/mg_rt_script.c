/* Services for script engines that don't belong to one language: timers,
 * functions that scripts call in C, and a log. */
#include <string.h>

#include "mgui/mg_rt.h"

#if MG_RT_SCRIPTS

/* ---------------------------------------------------------------------- log */

static mg_rt_log_t g_log;

void mg_rt_set_log(mg_rt_log_t log) { g_log = log; }

void mg_rt_log(const char *text)
{
    if (g_log && text) g_log(text);
}

/* ------------------------------------------------------------------- natives */

static const mg_rt_native_t *const *g_natives;
static size_t g_native_count;

void mg_rt_set_natives(const mg_rt_native_t *const *natives, size_t count)
{
    g_natives = natives;
    g_native_count = count;
}

bool mg_rt_call_native_index(size_t index, const char *arg, int32_t *result)
{
    if (index >= g_native_count) return false;
    int32_t r = g_natives[index]->fn(arg);
    if (result) *result = r;
    return true;
}

bool mg_rt_call_native(const char *name, const char *arg, int32_t *result)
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

#if MG_RT_TIMERS

typedef struct {
    uint32_t left, period;
    uint16_t id;
    bool repeat;
    char handler[MG_RT_TIMER_NAME];
} timer_t_;

static timer_t_ g_timer[MG_RT_TIMER_MAX];
static uint16_t g_next_id;

int mg_rt_timer_start(uint32_t ms, bool repeat, const char *handler)
{
    size_t n = handler ? strlen(handler) : 0;
    if (!n || n >= MG_RT_TIMER_NAME) return 0;
    for (int i = 0; i < MG_RT_TIMER_MAX; i++)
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

bool mg_rt_timer_cancel(int id)
{
    for (int i = 0; i < MG_RT_TIMER_MAX; i++)
        if (id && g_timer[i].id == id) { g_timer[i].id = 0; return true; }
    return false;
}

void mg_rt_timer_cancel_all(void) { memset(g_timer, 0, sizeof g_timer); }

void mg_rt_timers_run(uint32_t ms)
{
    for (int i = 0; i < MG_RT_TIMER_MAX; i++) {
        timer_t_ *t = &g_timer[i];
        if (!t->id) continue;
        if (ms < t->left) { t->left -= ms; continue; }
        char name[MG_RT_TIMER_NAME];
        memcpy(name, t->handler, sizeof name);
        if (t->repeat) t->left = t->period; else t->id = 0;
        /* The handler can start and cancel timers, so nothing here uses `t` afterward */
        mg_rt_call_function(name);
    }
}

#endif /* MG_RT_TIMERS */

#endif /* MG_RT_SCRIPTS */
