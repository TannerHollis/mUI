/* The memory of the library and the runtime: the screens' elements and records,
 * template copies, image rows, the storage buffer, and the display's band. It
 * comes from one place, chosen with `MUI_RT_MEM` when you build, and only that
 * mode's code compiles. Every allocation passes the two functions that
 * `mui_set_allocator()` gets here: they count what is in use, and a failure
 * counts in `mui_rt_mem_failures`, which a load checks.
 *
 * `MUI_RT_MEM_STATIC` and `MUI_RT_MEM_POOL` share the pool code: a list of
 * blocks in address order, each with a header word that holds its size and, in
 * bit 0, whether it is in use. An allocation takes the first free block that
 * fits, and joins the free blocks after it on the way, so freed memory merges
 * again. In STATIC the block is an array of this file; in POOL the firmware
 * gives it.
 *
 * `MUI_RT_MEM_HEAP` asks the firmware's functions, such as `mui_rt_malloc()`.
 * Each block starts with a header word that holds the size asked for, so that a
 * free can count it. */
#include <string.h>

#include "mui/mui_rt.h"

#if MUI_RT_MEM == MUI_RT_MEM_HEAP
#include <stdlib.h>
#endif

#define ALIGN (sizeof(void *) > 4u ? 8u : 4u)      /* a block's header, and the alignment of what it holds */
#define USED ((size_t)1u)

extern uint16_t mui_rt_mem_failures;                /* in mui_rt.c: a load checks it */

static size_t *head(uint8_t *p) { return (size_t *)(void *)p; }

#if MUI_RT_MEM == MUI_RT_MEM_STATIC || MUI_RT_MEM == MUI_RT_MEM_POOL

static struct {
    uint8_t *base;
    size_t size, used, peak;
} g_mem;

static void *pool_alloc(size_t n, void *ctx)
{
    (void)ctx;
    const size_t need = ALIGN + ((n + ALIGN - 1u) & ~(size_t)(ALIGN - 1u));
    uint8_t *end = g_mem.base + g_mem.size;
    for (uint8_t *p = g_mem.base; p < end; p += *head(p) & ~USED) {
        if (*head(p) & USED) continue;
        while (p + *head(p) < end && !(*head(p + *head(p)) & USED)) *head(p) += *head(p + *head(p));
        const size_t have = *head(p);
        if (have < need) continue;
        if (have - need >= 2u * ALIGN) {                /* split: the rest stays free */
            *head(p + need) = have - need;
            *head(p) = need;
        }
        g_mem.used += *head(p);
        if (g_mem.used > g_mem.peak) g_mem.peak = g_mem.used;
        *head(p) |= USED;
        return p + ALIGN;
    }
    mui_rt_mem_failures++;
    return NULL;
}

static void pool_free(void *ptr, void *ctx)
{
    (void)ctx;
    uint8_t *p = (uint8_t *)ptr - ALIGN;
    if (!(*head(p) & USED)) return;
    *head(p) &= ~USED;
    g_mem.used -= *head(p);
}

/* Makes the block at `memory` the pool, aligned and in whole words */
static bool use_block(void *memory, size_t size)
{
    uint8_t *base = (uint8_t *)memory;
    const size_t skip = (ALIGN - (size_t)((uintptr_t)base & (ALIGN - 1u))) & (ALIGN - 1u);
    if (!memory || size < skip + 2u * ALIGN) return false;
    g_mem.base = base + skip;
    g_mem.size = (size - skip) & ~(size_t)(ALIGN - 1u);
    g_mem.used = g_mem.peak = 0;
    *head(g_mem.base) = g_mem.size;                     /* one free block */
    mui_set_allocator(pool_alloc, pool_free, NULL);
    return true;
}

#if MUI_RT_MEM == MUI_RT_MEM_STATIC
/* The arena. The size tools report it apart from the other RAM, by its name. */
static uint64_t g_mui_arena[(MUI_RT_MEM_SIZE + 7u) / 8u];

void mui_rt_set_arena(void)
{
    use_block(g_mui_arena, sizeof g_mui_arena);
}
#else
bool mui_rt_set_pool(void *memory, size_t size)
{
    return use_block(memory, size);
}
#endif

#else /* MUI_RT_MEM_HEAP */

static struct {
    size_t used, peak;
    void *(*alloc)(size_t, void *);
    void (*release)(void *, void *);
    void *ctx;
} g_mem;

static void *heap_alloc(size_t n, void *ctx)
{
    (void)ctx;
    uint8_t *p = n <= (size_t)-1 - ALIGN ? (uint8_t *)g_mem.alloc(ALIGN + n, g_mem.ctx) : NULL;
    if (!p) {
        mui_rt_mem_failures++;
        return NULL;
    }
    *head(p) = n;
    g_mem.used += n;
    if (g_mem.used > g_mem.peak) g_mem.peak = g_mem.used;
    return p + ALIGN;
}

static void heap_free(void *ptr, void *ctx)
{
    (void)ctx;
    uint8_t *p = (uint8_t *)ptr - ALIGN;
    g_mem.used -= *head(p);
    if (g_mem.release) g_mem.release(p, g_mem.ctx);
}

/* Apart from `mui_rt_set_heap()`, so that a firmware with its own functions links no `malloc()` */
void *mui_rt_malloc(size_t n, void *ctx) { (void)ctx; return malloc(n); }
void mui_rt_free(void *p, void *ctx) { (void)ctx; free(p); }

void mui_rt_set_heap(void *(*alloc)(size_t, void *), void (*release)(void *, void *), void *ctx)
{
    g_mem.used = g_mem.peak = 0;
    g_mem.alloc = alloc;
    g_mem.release = release;
    g_mem.ctx = ctx;
    mui_set_allocator(heap_alloc, heap_free, NULL);
}

#endif

void mui_rt_mem_usage(size_t *used, size_t *peak)
{
    if (used) *used = g_mem.used;
    if (peak) *peak = g_mem.peak;
}
