/* System services: memory allocation, the clock, and error reporting. */
#include "mg_internal.h"

#if MG_CFG_STDLIB_ALLOC
#include <stdlib.h>
static void *std_alloc(size_t n, void *ctx) { (void)ctx; return malloc(n); }
static void std_free(void *p, void *ctx) { (void)ctx; free(p); }
static void *(*g_alloc)(size_t, void *) = std_alloc;
static void (*g_release)(void *, void *) = std_free;
#else
static void *(*g_alloc)(size_t, void *);
static void (*g_release)(void *, void *);
#endif
static void *g_alloc_ctx;

static uint32_t (*g_clock)(void);
static mg_error_cb_t g_handler;
static void *g_handler_user;

void mg_set_allocator(void *(*alloc)(size_t, void *), void (*release)(void *, void *), void *ctx)
{
    g_alloc = alloc;
    g_release = release;
    g_alloc_ctx = ctx;
}

void *mg_malloc(size_t n)
{
    void *p = g_alloc ? g_alloc(n, g_alloc_ctx) : NULL;
    if (p) memset(p, 0, n);
    else mg_report(MG_ERR_NO_MEMORY);
    return p;
}

void mg_free(void *p)
{
    if (p && g_release) g_release(p, g_alloc_ctx);
}

void mg_set_clock(uint32_t (*now_ms)(void)) { g_clock = now_ms; }
bool mg_has_clock(void) { return g_clock != NULL; }
uint32_t mg_now(void) { return g_clock ? g_clock() : 0u; }

void mg_set_error_handler(mg_error_cb_t handler, void *user)
{
    g_handler = handler;
    g_handler_user = user;
}

void mg_report(mg_error_t error)
{
    if (g_handler) g_handler(error, g_handler_user);
}

/* Returns true if more than `timeout_ms` passed since `start`. A timeout of 0
 * never expires. The subtraction stays correct when the counter wraps. */
bool mg_timed_out(uint32_t start, uint32_t timeout_ms)
{
    return timeout_ms != 0 && (uint32_t)(mg_now() - start) >= timeout_ms;
}

/* The time that mg_tick() has been given, for features that need a clock even
 * when the port has none */
static uint32_t g_ticks;
uint32_t mg_ticks(void) { return g_ticks; }
void mg_time_add(uint32_t ms) { g_ticks += ms; }
