/* SPDX-License-Identifier: Apache-2.0 */
/* System services: memory allocation, the clock, and error reporting. */
#include "mui_internal.h"

static void *(*g_alloc)(size_t, uint8_t, void *);
static void (*g_release)(void *, uint8_t, void *);
static void *g_alloc_ctx;

static uint32_t (*g_clock)(void);
static mui_error_cb_t g_handler;
static void *g_handler_user;

void mui_set_allocator(void *(*alloc)(size_t, uint8_t, void *), void (*release)(void *, uint8_t, void *), void *ctx)
{
    g_alloc = alloc;
    g_release = release;
    g_alloc_ctx = ctx;
}

static uint16_t g_failures;
uint16_t mui_mem_failures(void) { return g_failures; }

void *mui_malloc_as(uint8_t kind, size_t n)
{
    void *p = g_alloc ? g_alloc(n, kind, g_alloc_ctx) : NULL;
    if (p) memset(p, 0, n);
    else {
        if (kind == MUI_MEM_SCREEN) g_failures++;
        mui_report(MUI_ERR_NO_MEMORY);
    }
    return p;
}

void mui_free_as(uint8_t kind, void *p)
{
    if (p && g_release) g_release(p, kind, g_alloc_ctx);
}

/* Moves the start of a buffer up to a multiple of 8. Returns NULL for no buffer,
 * and for one with less than 8 bytes left. */
void *mui_align(void *buf, uint32_t *size)
{
    const uint32_t skip = (uint32_t)(0u - (uintptr_t)buf) & 7u;
    if (!buf || *size < skip + 8u) return NULL;
    *size -= skip;
    return (uint8_t *)buf + skip;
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

#if MUI_USE_PAGES
void (*mui_rt_hook)(uint32_t ms, bool end);
#endif

/* Shared by every file, so that the firmware holds one copy of each */
int16_t mui_clamp16(int v, int lo, int hi) { return (int16_t)(v < lo ? lo : v > hi ? hi : v); }
bool mui_rect_intersect(mui_rect_t *r, mui_rect_t with) { return mui_rect_cut(r, with); }

bool mui_rect_has(mui_rect_t r, int x, int y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}
