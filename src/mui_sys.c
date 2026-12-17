/* System services: memory allocation, the clock, and error reporting. */
#include "mui_internal.h"

#if MUI_CFG_STDLIB_ALLOC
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
static mui_error_cb_t g_handler;
static void *g_handler_user;

void mui_set_allocator(void *(*alloc)(size_t, void *), void (*release)(void *, void *), void *ctx)
{
    g_alloc = alloc;
    g_release = release;
    g_alloc_ctx = ctx;
}

void *mui_malloc(size_t n)
{
#if MUI_CFG_SCAN
    void *p = mui_scan_drawing() ? mui_scan_alloc(n) : g_alloc ? g_alloc(n, g_alloc_ctx) : NULL;
#else
    void *p = g_alloc ? g_alloc(n, g_alloc_ctx) : NULL;
#endif
    if (p) memset(p, 0, n);
    else mui_report(MUI_ERR_NO_MEMORY);
    return p;
}

void mui_free(void *p)
{
#if MUI_CFG_SCAN
    if (p && mui_scan_drawing()) { mui_scan_free(p); return; }
#endif
    if (p && g_release) g_release(p, g_alloc_ctx);
}

void mui_set_clock(uint32_t (*now_ms)(void)) { g_clock = now_ms; }
bool mui_has_clock(void) { return g_clock != NULL; }
uint32_t mui_now(void) { return g_clock ? g_clock() : 0u; }

void mui_set_error_handler(mui_error_cb_t handler, void *user)
{
    g_handler = handler;
    g_handler_user = user;
}

void mui_report(mui_error_t error)
{
    if (g_handler) g_handler(error, g_handler_user);
}

/* Returns true if more than `timeout_ms` passed since `start`. A timeout of 0
 * never expires. The subtraction stays correct when the counter wraps. */
bool mui_timed_out(uint32_t start, uint32_t timeout_ms)
{
    return timeout_ms != 0 && (uint32_t)(mui_now() - start) >= timeout_ms;
}

/* The time that mui_tick() has been given, for features that need a clock even
 * when the port has none */
static uint32_t g_ticks;
uint32_t mui_ticks(void) { return g_ticks; }
void mui_time_add(uint32_t ms) { g_ticks += ms; }
