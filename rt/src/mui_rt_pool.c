/* The pool: one block of memory that the firmware gives, which every
 * allocation of the library comes from. It is a list of blocks in address order,
 * each with a header word that holds its size and, in bit 0, whether it is in
 * use. An allocation takes the first free block that fits, and joins the free
 * blocks after it on the way, so freed memory merges again. It is in a file of
 * its own, so a firmware that uses its own allocator doesn't link it. */
#include <string.h>

#include "mui/mui_rt.h"

#define ALIGN (sizeof(void *) > 4u ? 8u : 4u)      /* a block's header, and the alignment of what it holds */
#define USED ((size_t)1u)

static struct {
    uint8_t *base;
    size_t size, used, peak;
} g_pool;

extern uint16_t mui_rt_pool_failures;                /* in mui_rt.c: a load checks it */

static size_t *head(uint8_t *p) { return (size_t *)(void *)p; }

static void *pool_alloc(size_t n, void *ctx)
{
    (void)ctx;
    const size_t need = ALIGN + ((n + ALIGN - 1u) & ~(size_t)(ALIGN - 1u));
    uint8_t *end = g_pool.base + g_pool.size;
    for (uint8_t *p = g_pool.base; p < end; p += *head(p) & ~USED) {
        if (*head(p) & USED) continue;
        while (p + *head(p) < end && !(*head(p + *head(p)) & USED)) *head(p) += *head(p + *head(p));
        const size_t have = *head(p);
        if (have < need) continue;
        if (have - need >= 2u * ALIGN) {                /* split: the rest stays free */
            *head(p + need) = have - need;
            *head(p) = need;
        }
        g_pool.used += *head(p);
        if (g_pool.used > g_pool.peak) g_pool.peak = g_pool.used;
        *head(p) |= USED;
        return p + ALIGN;
    }
    mui_rt_pool_failures++;
    return NULL;
}

static void pool_free(void *ptr, void *ctx)
{
    (void)ctx;
    uint8_t *p = (uint8_t *)ptr - ALIGN;
    if (!(*head(p) & USED)) return;
    *head(p) &= ~USED;
    g_pool.used -= *head(p);
}

bool mui_rt_set_pool(void *memory, size_t size)
{
    uint8_t *base = (uint8_t *)memory;
    const size_t skip = (ALIGN - (size_t)((uintptr_t)base & (ALIGN - 1u))) & (ALIGN - 1u);
    if (!memory || size < skip + 2u * ALIGN) return false;
    g_pool.base = base + skip;
    g_pool.size = (size - skip) & ~(size_t)(ALIGN - 1u);
    g_pool.used = g_pool.peak = 0;
    *head(g_pool.base) = g_pool.size;                   /* one free block */
    mui_set_allocator(pool_alloc, pool_free, NULL);
    return true;
}

void mui_rt_pool_usage(size_t *used, size_t *peak)
{
    if (used) *used = g_pool.used;
    if (peak) *peak = g_pool.peak;
}
